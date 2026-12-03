// MySqlDocumentos (RF-08 a RF-11, RF-13, RF-19). Mismas reglas y mensajes que MockDocumentos.
//
// Archivos (RNF-11, RNF-12): cada carga se copia byte por byte a la carpeta de documentos,
//   <carpeta>/<matrícula>/<residencia>_<formato>_v<versión><extensión>
// se comprueba que la copia tenga la misma huella SHA-256 que el original, se marca como solo
// lectura y en la base se guarda la ruta relativa a la carpeta. El archivo nunca se modifica.
#include <cctype>
#include <filesystem>
#include <optional>

#include "comun/sha256.h"
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;
namespace fs = std::filesystem;

namespace {

const char* estadoABase(EstadoDoc e) {
    switch (e) {
        case EstadoDoc::Pendiente:
            return "pendiente";
        case EstadoDoc::Entregado:
            return "entregado";
        case EstadoDoc::EnRevision:
            return "en_revision";
        case EstadoDoc::ConCorrecciones:
            return "con_correcciones";
        case EstadoDoc::Completado:
            return "completado";
    }
    return "pendiente";
}

EstadoDoc estadoDeBase(const std::string& s) {
    if (s == "entregado") return EstadoDoc::Entregado;
    if (s == "en_revision") return EstadoDoc::EnRevision;
    if (s == "con_correcciones") return EstadoDoc::ConCorrecciones;
    if (s == "completado") return EstadoDoc::Completado;
    return EstadoDoc::Pendiente;
}

}  // namespace

const char* const kColumnasEntrega =
    "e.id, e.residencia_id, e.tipo_documento_id, e.version, e.nombre_archivo, e.sha256, "
    "e.estado, DATE_FORMAT(e.fecha_entrega, '%Y-%m-%d %H:%i:%s') AS fecha_entrega, e.subido_por, "
    "e.tamano_bytes";

EntregaDocumento leerEntrega(sql::ResultSet& rs) {
    EntregaDocumento e;
    e.id = rs.getInt64("id");
    e.residenciaId = rs.getInt64("residencia_id");
    e.tipoDocumentoId = rs.getInt64("tipo_documento_id");
    e.version = static_cast<int>(rs.getUInt("version"));
    e.nombreArchivo = texto(rs, "nombre_archivo");
    e.sha256 = texto(rs, "sha256");
    e.estado = estadoDeBase(texto(rs, "estado"));
    e.fechaEntrega = texto(rs, "fecha_entrega");
    e.subidoPor = rs.getInt64("subido_por");
    e.tamanoBytes = rs.getInt64("tamano_bytes");
    return e;
}

TipoDocumento leerTipo(sql::ResultSet& rs) {
    return {rs.getInt64("id"),  texto(rs, "clave"),      texto(rs, "nombre"),
            texto(rs, "etapa"), texto(rs, "url_openkm"), rs.getBoolean("obligatorio")};
}

namespace {

bool existe(Conexion& c, const char* consulta, int64_t id) {
    auto ps = c.preparar(consulta);
    ps->setInt64(1, id);
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    return rs->next();
}

// Solo letras, números, guion y guion bajo: el nombre en disco no depende del archivo original.
std::string seguroParaRuta(const std::string& s) {
    std::string r;
    for (unsigned char c : s) r += (std::isalnum(c) || c == '-' || c == '_') ? char(c) : '_';
    return r.empty() ? "_" : r;
}

// Extensión en minúsculas, solo si es corta y alfanumérica (".pdf", ".docx").
std::string extensionSegura(const fs::path& p) {
    std::string ext = rutaAUtf8(p.extension());
    if (ext.size() < 2 || ext.size() > 8) return "";
    for (size_t i = 1; i < ext.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(ext[i]);
        if (!std::isalnum(c)) return "";
        ext[i] = static_cast<char>(std::tolower(c));
    }
    return ext;
}

Result<EntregaDocumento> errorArchivo(const char* mensaje) {
    return Result<EntregaDocumento>::error(codigo::kArchivo, mensaje);
}

// Borra un archivo ya copiado si algo falló después (se quita el solo lectura antes).
void descartar(const fs::path& p) {
    std::error_code ec;
    fs::permissions(p, fs::perms::owner_write, fs::perm_options::add, ec);
    fs::remove(p, ec);
}

}  // namespace

Result<std::vector<TipoDocumento>> MySqlDocumentos::tipos(const Sesion& s) {
    using R = Result<std::vector<TipoDocumento>>;
    if (s.usuarioId == 0) return sinPermiso<std::vector<TipoDocumento>>();
    return protegido<std::vector<TipoDocumento>>([&]() -> R {
        auto ps = c_->preparar(
            "SELECT id, clave, nombre, etapa, url_openkm, obligatorio FROM tipo_documento "
            "ORDER BY orden, id");
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<TipoDocumento> r;
        while (rs->next()) r.push_back(leerTipo(*rs));
        return R::exito(std::move(r));
    });
}

Result<EntregaDocumento> MySqlDocumentos::subir(const Sesion& s, int64_t residenciaId,
                                                int64_t tipoDocumentoId,
                                                const std::string& rutaArchivoOrigen) {
    if (!permitido(s.rol, Accion::SubirDocumentos)) return sinPermiso<EntregaDocumento>();
    const std::string& carpetaTexto = c_->config().carpetaDocumentos;
    if (carpetaTexto.empty()) {
        return errorArchivo("No está configurada la carpeta de documentos (config.ini).");
    }

    return protegido<EntregaDocumento>([&]() -> Result<EntregaDocumento> {
        auto res = c_->preparar("SELECT matricula FROM residencia WHERE id = ?");
        res->setInt64(1, residenciaId);
        std::unique_ptr<sql::ResultSet> rr(res->executeQuery());
        if (!rr->next()) return noEncontrado<EntregaDocumento>("No se encontró la residencia.");
        const std::string matricula = texto(*rr, "matricula");
        rr.reset();

        auto tipo = c_->preparar("SELECT clave FROM tipo_documento WHERE id = ?");
        tipo->setInt64(1, tipoDocumentoId);
        std::unique_ptr<sql::ResultSet> rt(tipo->executeQuery());
        if (!rt->next()) return noEncontrado<EntregaDocumento>("No se encontró el formato.");
        const std::string clave = texto(*rt, "clave");
        rt.reset();

        std::error_code ec;
        const fs::path origen = rutaDesdeUtf8(rutaArchivoOrigen);
        if (rutaArchivoOrigen.empty() || !fs::is_regular_file(origen, ec)) {
            return errorArchivo("No se encontró el archivo seleccionado.");
        }
        const auto huella = sha256Archivo(rutaArchivoOrigen);
        const auto tamano = fs::file_size(origen, ec);
        if (!huella || ec) return errorArchivo("No se pudo leer el archivo seleccionado.");

        Transaccion tx(*c_);
        // Bloquea las versiones de este formato mientras se calcula la siguiente.
        auto ultima = c_->preparar(
            "SELECT version, estado FROM entrega_documento WHERE residencia_id = ? AND "
            "tipo_documento_id = ? ORDER BY version DESC LIMIT 1 FOR UPDATE");
        ultima->setInt64(1, residenciaId);
        ultima->setInt64(2, tipoDocumentoId);
        std::unique_ptr<sql::ResultSet> ru(ultima->executeQuery());
        int version = 1;
        if (ru->next()) {
            if (estadoDeBase(texto(*ru, "estado")) == EstadoDoc::Completado) {
                return datosInvalidos<EntregaDocumento>(
                    "Este formato ya está completado; no hace falta subir otra versión.");
            }
            version = static_cast<int>(ru->getUInt("version")) + 1;
        }
        ru.reset();

        // Copia a la carpeta de documentos y comprueba que llegó idéntica.
        const fs::path relativa = fs::path(seguroParaRuta(matricula)) /
                                  (std::to_string(residenciaId) + "_" + seguroParaRuta(clave) +
                                   "_v" + std::to_string(version) + extensionSegura(origen));
        const fs::path destino = rutaDesdeUtf8(carpetaTexto) / relativa;
        fs::create_directories(destino.parent_path(), ec);
        if (ec) return errorArchivo("No se pudo crear la carpeta de documentos.");
        if (fs::exists(destino, ec)) {
            return errorArchivo(
                "Ya existe un archivo con esa versión en la carpeta de documentos.");
        }
        if (!fs::copy_file(origen, destino, ec) || ec) {
            descartar(destino);
            return errorArchivo("No se pudo copiar el archivo a la carpeta de documentos.");
        }
        if (sha256Archivo(rutaAUtf8(destino)) != huella) {
            descartar(destino);
            return errorArchivo(
                "La copia del archivo no coincide con el original. Intenta de nuevo.");
        }
        fs::permissions(destino,
                        fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write,
                        fs::perm_options::remove, ec);

        EntregaDocumento e;
        e.residenciaId = residenciaId;
        e.tipoDocumentoId = tipoDocumentoId;
        e.version = version;
        e.nombreArchivo = rutaAUtf8(origen.filename());
        e.sha256 = *huella;
        e.estado = EstadoDoc::Entregado;
        e.fechaEntrega = ahora();
        e.subidoPor = s.usuarioId;
        e.tamanoBytes = static_cast<int64_t>(tamano);
        try {
            auto ps = c_->preparar(
                "INSERT INTO entrega_documento (residencia_id, tipo_documento_id, version, "
                "nombre_archivo, ruta_archivo, sha256, tamano_bytes, estado, fecha_entrega, "
                "subido_por) VALUES (?, ?, ?, ?, ?, ?, ?, 'entregado', ?, ?)");
            ps->setInt64(1, residenciaId);
            ps->setInt64(2, tipoDocumentoId);
            ps->setUInt(3, static_cast<unsigned int>(version));
            ps->setString(4, e.nombreArchivo);
            ps->setString(5, rutaAUtf8(relativa.generic_u8string()));
            ps->setString(6, e.sha256);
            ps->setInt64(7, static_cast<int64_t>(tamano));
            ps->setString(8, e.fechaEntrega);
            ps->setInt64(9, s.usuarioId);
            ps->executeUpdate();
            e.id = c_->ultimoId();

            auto h = c_->preparar(
                "INSERT INTO entrega_historial (entrega_id, estado_anterior, estado_nuevo, "
                "observaciones, usuario_id, fecha) VALUES (?, 'pendiente', 'entregado', ?, ?, ?)");
            h->setInt64(1, e.id);
            h->setString(2, "Carga de la versión " + std::to_string(version));
            h->setInt64(3, s.usuarioId);
            h->setString(4, e.fechaEntrega);
            h->executeUpdate();
            tx.confirmar();
        } catch (...) {
            descartar(destino);  // sin registro en la base, el archivo no debe quedarse
            throw;
        }
        return Result<EntregaDocumento>::exito(e);
    });
}

Result<std::vector<EntregaDocumento>> MySqlDocumentos::entregas(const Sesion& s,
                                                                int64_t residenciaId) {
    using R = Result<std::vector<EntregaDocumento>>;
    if (!permitido(s.rol, Accion::VerDocumentos))
        return sinPermiso<std::vector<EntregaDocumento>>();
    return protegido<std::vector<EntregaDocumento>>([&]() -> R {
        if (!existe(*c_, "SELECT 1 FROM residencia WHERE id = ?", residenciaId)) {
            return noEncontrado<std::vector<EntregaDocumento>>("No se encontró la residencia.");
        }
        // Última versión de cada formato, en el orden del catálogo.
        auto ps = c_->preparar(
            std::string("SELECT ") + kColumnasEntrega +
            " FROM entrega_documento e JOIN tipo_documento t ON t.id = e.tipo_documento_id "
            "WHERE e.residencia_id = ? AND e.version = (SELECT MAX(x.version) FROM "
            "entrega_documento x WHERE x.residencia_id = e.residencia_id AND "
            "x.tipo_documento_id = e.tipo_documento_id) ORDER BY t.orden, t.id");
        ps->setInt64(1, residenciaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<EntregaDocumento> r;
        while (rs->next()) r.push_back(leerEntrega(*rs));
        return R::exito(std::move(r));
    });
}

Result<std::vector<TipoDocumento>> MySqlDocumentos::pendientes(const Sesion& s,
                                                               int64_t residenciaId) {
    using R = Result<std::vector<TipoDocumento>>;
    if (!permitido(s.rol, Accion::VerDocumentos)) return sinPermiso<std::vector<TipoDocumento>>();
    return protegido<std::vector<TipoDocumento>>([&]() -> R {
        if (!existe(*c_, "SELECT 1 FROM residencia WHERE id = ?", residenciaId)) {
            return noEncontrado<std::vector<TipoDocumento>>("No se encontró la residencia.");
        }
        auto ps = c_->preparar(
            "SELECT t.id, t.clave, t.nombre, t.etapa, t.url_openkm, t.obligatorio "
            "FROM tipo_documento t WHERE t.obligatorio = 1 AND NOT EXISTS (SELECT 1 FROM "
            "entrega_documento e WHERE e.residencia_id = ? AND e.tipo_documento_id = t.id) "
            "ORDER BY t.orden, t.id");
        ps->setInt64(1, residenciaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<TipoDocumento> r;
        while (rs->next()) r.push_back(leerTipo(*rs));
        return R::exito(std::move(r));
    });
}

Result<Vacio> MySqlDocumentos::cambiarEstado(const Sesion& s, int64_t entregaId, EstadoDoc nuevo,
                                             const std::string& observaciones) {
    if (!permitido(s.rol, Accion::RevisarDocumentos)) return sinPermiso<Vacio>();
    const std::string obs = recortar(observaciones);
    return protegido<Vacio>([&]() -> Result<Vacio> {
        Transaccion tx(*c_);
        auto ps = c_->preparar(
            "SELECT e.estado, (e.version = (SELECT MAX(x.version) FROM entrega_documento x "
            "WHERE x.residencia_id = e.residencia_id AND x.tipo_documento_id = "
            "e.tipo_documento_id)) AS es_ultima FROM entrega_documento e WHERE e.id = ? "
            "FOR UPDATE");
        ps->setInt64(1, entregaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) return noEncontrado<Vacio>("No se encontró la entrega.");
        const EstadoDoc actual = estadoDeBase(texto(*rs, "estado"));
        const bool esUltima = rs->getBoolean("es_ultima");
        rs.reset();
        if (!esUltima) {
            return datosInvalidos<Vacio>(
                "Solo se puede cambiar el estado de la versión más reciente.");
        }
        if (auto m = validarCambioEstado(actual, nuevo, obs); !m.empty()) {
            return datosInvalidos<Vacio>(m);
        }
        auto up = c_->preparar("UPDATE entrega_documento SET estado = ? WHERE id = ?");
        up->setString(1, estadoABase(nuevo));
        up->setInt64(2, entregaId);
        up->executeUpdate();
        auto h = c_->preparar(
            "INSERT INTO entrega_historial (entrega_id, estado_anterior, estado_nuevo, "
            "observaciones, usuario_id) VALUES (?, ?, ?, ?, ?)");
        h->setInt64(1, entregaId);
        h->setString(2, estadoABase(actual));
        h->setString(3, estadoABase(nuevo));
        textoONulo(*h, 4, obs);
        h->setInt64(5, s.usuarioId);
        h->executeUpdate();
        tx.confirmar();
        return Result<Vacio>::exito({});
    });
}

Result<std::vector<EntregaDocumento>> MySqlDocumentos::versiones(const Sesion& s,
                                                                 int64_t residenciaId,
                                                                 int64_t tipoDocumentoId) {
    using R = Result<std::vector<EntregaDocumento>>;
    if (!permitido(s.rol, Accion::VerDocumentos))
        return sinPermiso<std::vector<EntregaDocumento>>();
    return protegido<std::vector<EntregaDocumento>>([&]() -> R {
        auto ps = c_->preparar(std::string("SELECT ") + kColumnasEntrega +
                               " FROM entrega_documento e WHERE e.residencia_id = ? AND "
                               "e.tipo_documento_id = ? ORDER BY e.version DESC");
        ps->setInt64(1, residenciaId);
        ps->setInt64(2, tipoDocumentoId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<EntregaDocumento> r;
        while (rs->next()) r.push_back(leerEntrega(*rs));
        return R::exito(std::move(r));
    });
}

Result<std::vector<CambioEstado>> MySqlDocumentos::historial(const Sesion& s, int64_t entregaId) {
    using R = Result<std::vector<CambioEstado>>;
    if (!permitido(s.rol, Accion::VerDocumentos)) return sinPermiso<std::vector<CambioEstado>>();
    return protegido<std::vector<CambioEstado>>([&]() -> R {
        if (!existe(*c_, "SELECT 1 FROM entrega_documento WHERE id = ?", entregaId)) {
            return noEncontrado<std::vector<CambioEstado>>("No se encontró la entrega.");
        }
        auto ps = c_->preparar(
            "SELECT id, entrega_id, estado_anterior, estado_nuevo, observaciones, usuario_id, "
            "DATE_FORMAT(fecha, '%Y-%m-%d %H:%i:%s') AS fecha FROM entrega_historial "
            "WHERE entrega_id = ? ORDER BY fecha, id");
        ps->setInt64(1, entregaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<CambioEstado> r;
        while (rs->next()) {
            r.push_back({rs->getInt64("id"), rs->getInt64("entrega_id"),
                         estadoDeBase(texto(*rs, "estado_anterior")),
                         estadoDeBase(texto(*rs, "estado_nuevo")), texto(*rs, "observaciones"),
                         rs->getInt64("usuario_id"), texto(*rs, "fecha")});
        }
        return R::exito(std::move(r));
    });
}

Result<std::string> MySqlDocumentos::rutaArchivo(const Sesion& s, int64_t entregaId) {
    if (!permitido(s.rol, Accion::VerDocumentos)) return sinPermiso<std::string>();
    return protegido<std::string>([&]() -> Result<std::string> {
        auto ps = c_->preparar("SELECT ruta_archivo, sha256 FROM entrega_documento WHERE id = ?");
        ps->setInt64(1, entregaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) return noEncontrado<std::string>("No se encontró la entrega.");
        const fs::path ruta = rutaDesdeUtf8(c_->config().carpetaDocumentos) /
                              rutaDesdeUtf8(texto(*rs, "ruta_archivo"));
        const std::string esperada = texto(*rs, "sha256");
        const std::string rutaTexto = rutaAUtf8(ruta);
        std::error_code ec;
        if (!fs::is_regular_file(ruta, ec)) {
            return Result<std::string>::error(
                codigo::kArchivo, "No se encontró el archivo en la carpeta de documentos.");
        }
        // RNF-11: antes de abrirlo, comprobar que nadie lo modificó desde que se cargó.
        if (sha256Archivo(rutaTexto) != esperada) {
            return Result<std::string>::error(
                codigo::kArchivo,
                "El archivo guardado ya no coincide con el que se cargó: pudo haber sido "
                "modificado fuera del sistema. Avisa al administrador.");
        }
        return Result<std::string>::exito(rutaTexto);
    });
}

}  // namespace sr::mysql
