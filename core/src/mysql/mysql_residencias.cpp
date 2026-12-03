// MySqlResidencias (RF-05 a RF-07): residencias, asignación de asesores, etapas y fechas.
// Mismas reglas y mensajes que MockResidencias.
#include <map>
#include <optional>

#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

namespace {

constexpr const char* kColumnas =
    "id, matricula, proyecto_id, asesor_interno_id, asesor_externo_id, periodo, etapa_actual";
constexpr const char* kColumnasFecha =
    "id, residencia_id, periodo, tipo, DATE_FORMAT(fecha, '%Y-%m-%d') AS fecha, descripcion, "
    "tipo_documento_id, numero_evaluacion";

// Las residencias las consulta quien ve alumnos o documentos.
bool puedeVerResidencias(Rol rol) {
    return permitido(rol, Accion::VerAlumnos) || permitido(rol, Accion::VerDocumentos);
}

Residencia leerResidencia(sql::ResultSet& rs) {
    return {rs.getInt64("id"),           texto(rs, "matricula"),      rs.getInt64("proyecto_id"),
            id(rs, "asesor_interno_id"), id(rs, "asesor_externo_id"), texto(rs, "periodo"),
            texto(rs, "etapa_actual")};
}

FechaActividad leerFecha(sql::ResultSet& rs) {
    return {rs.getInt64("id"),           id(rs, "residencia_id"),
            texto(rs, "periodo"),        texto(rs, "tipo"),
            texto(rs, "fecha"),          texto(rs, "descripcion"),
            id(rs, "tipo_documento_id"), static_cast<int>(id(rs, "numero_evaluacion"))};
}

bool existe(Conexion& c, const char* consulta, int64_t id) {
    auto ps = c.preparar(consulta);
    ps->setInt64(1, id);
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    return rs->next();
}

// Tipo del asesor ("interno"/"externo"), o vacío si no existe.
std::string tipoAsesor(Conexion& c, int64_t asesorId) {
    auto ps = c.preparar("SELECT tipo FROM asesor WHERE id = ?");
    ps->setInt64(1, asesorId);
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    return rs->next() ? texto(*rs, "tipo") : std::string();
}

// Periodo de una residencia, o std::nullopt si no existe.
std::optional<std::string> periodoDe(Conexion& c, int64_t residenciaId) {
    auto ps = c.preparar("SELECT periodo FROM residencia WHERE id = ?");
    ps->setInt64(1, residenciaId);
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    if (!rs->next()) return std::nullopt;
    return texto(*rs, "periodo");
}

}  // namespace

Result<std::vector<Residencia>> MySqlResidencias::porAlumno(const Sesion& s,
                                                            const std::string& matricula) {
    using R = Result<std::vector<Residencia>>;
    if (!puedeVerResidencias(s.rol)) return sinPermiso<std::vector<Residencia>>();
    const std::string m = recortar(matricula);
    return protegido<std::vector<Residencia>>([&]() -> R {
        auto al = c_->preparar("SELECT 1 FROM alumno WHERE matricula = ?");
        al->setString(1, m);
        std::unique_ptr<sql::ResultSet> ra(al->executeQuery());
        if (!ra->next()) {
            return noEncontrado<std::vector<Residencia>>(
                "No existe un estudiante con ese número de control.");
        }
        auto ps = c_->preparar(std::string("SELECT ") + kColumnas +
                               " FROM residencia WHERE matricula = ? ORDER BY id");
        ps->setString(1, m);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<Residencia> r;
        while (rs->next()) r.push_back(leerResidencia(*rs));
        return R::exito(std::move(r));
    });
}

Result<Residencia> MySqlResidencias::obtener(const Sesion& s, int64_t residenciaId) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<Residencia>();
    return protegido<Residencia>([&]() -> Result<Residencia> {
        auto ps =
            c_->preparar(std::string("SELECT ") + kColumnas + " FROM residencia WHERE id = ?");
        ps->setInt64(1, residenciaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) return noEncontrado<Residencia>("No se encontró la residencia.");
        return Result<Residencia>::exito(leerResidencia(*rs));
    });
}

Result<int64_t> MySqlResidencias::guardar(const Sesion& s, const Residencia& entrada) {
    if (!permitido(s.rol, Accion::AsignarAsesores)) return sinPermiso<int64_t>();
    Residencia r = entrada;
    r.matricula = recortar(r.matricula);
    r.periodo = recortar(r.periodo);
    r.etapaActual = recortar(r.etapaActual);
    if (auto m = validarResidencia(r); !m.empty()) return datosInvalidos<int64_t>(m);

    return protegido<int64_t>([&]() -> Result<int64_t> {
        auto al = c_->preparar("SELECT 1 FROM alumno WHERE matricula = ?");
        al->setString(1, r.matricula);
        std::unique_ptr<sql::ResultSet> ra(al->executeQuery());
        if (!ra->next()) return noEncontrado<int64_t>("El estudiante no existe.");
        if (!existe(*c_, "SELECT 1 FROM proyecto WHERE id = ?", r.proyectoId)) {
            return noEncontrado<int64_t>("El proyecto no existe.");
        }
        if (r.asesorInternoId != 0) {
            const std::string t = tipoAsesor(*c_, r.asesorInternoId);
            if (t.empty()) return noEncontrado<int64_t>("El asesor interno no existe.");
            if (t != "interno") {
                return datosInvalidos<int64_t>("El asesor seleccionado como interno es externo.");
            }
        }
        if (r.asesorExternoId != 0) {
            const std::string t = tipoAsesor(*c_, r.asesorExternoId);
            if (t.empty()) return noEncontrado<int64_t>("El asesor externo no existe.");
            if (t != "externo") {
                return datosInvalidos<int64_t>("El asesor seleccionado como externo es interno.");
            }
        }
        auto dup = c_->preparar(
            "SELECT 1 FROM residencia WHERE matricula = ? AND periodo = ? AND id <> ?");
        dup->setString(1, r.matricula);
        dup->setString(2, r.periodo);
        dup->setInt64(3, r.id);
        std::unique_ptr<sql::ResultSet> rd(dup->executeQuery());
        if (rd->next()) {
            return Result<int64_t>::error(codigo::kDuplicado,
                                          "El estudiante ya tiene una residencia en ese periodo.");
        }

        if (r.id == 0) {
            auto ps = c_->preparar(
                "INSERT INTO residencia (matricula, proyecto_id, asesor_interno_id, "
                "asesor_externo_id, periodo, etapa_actual) VALUES (?, ?, ?, ?, ?, ?)");
            ps->setString(1, r.matricula);
            ps->setInt64(2, r.proyectoId);
            idONulo(*ps, 3, r.asesorInternoId);
            idONulo(*ps, 4, r.asesorExternoId);
            ps->setString(5, r.periodo);
            ps->setString(6, r.etapaActual.empty() ? "Asignación" : r.etapaActual);
            ps->executeUpdate();
            return Result<int64_t>::exito(c_->ultimoId());
        }

        if (!existe(*c_, "SELECT 1 FROM residencia WHERE id = ?", r.id)) {
            return noEncontrado<int64_t>("No se encontró la residencia.");
        }
        // Etapa vacía = se conserva la actual.
        auto ps = c_->preparar(
            "UPDATE residencia SET matricula = ?, proyecto_id = ?, asesor_interno_id = ?, "
            "asesor_externo_id = ?, periodo = ?, "
            "etapa_actual = IF(? = '', etapa_actual, ?) WHERE id = ?");
        ps->setString(1, r.matricula);
        ps->setInt64(2, r.proyectoId);
        idONulo(*ps, 3, r.asesorInternoId);
        idONulo(*ps, 4, r.asesorExternoId);
        ps->setString(5, r.periodo);
        ps->setString(6, r.etapaActual);
        ps->setString(7, r.etapaActual);
        ps->setInt64(8, r.id);
        ps->executeUpdate();
        return Result<int64_t>::exito(r.id);
    });
}

Result<Vacio> MySqlResidencias::cambiarEtapa(const Sesion& s, int64_t residenciaId,
                                             const std::string& etapa) {
    if (!permitido(s.rol, Accion::EditarFechasYEtapas)) return sinPermiso<Vacio>();
    const std::string e = recortar(etapa);
    return protegido<Vacio>([&]() -> Result<Vacio> {
        if (!existe(*c_, "SELECT 1 FROM residencia WHERE id = ?", residenciaId)) {
            return noEncontrado<Vacio>("No se encontró la residencia.");
        }
        if (e.empty()) return datosInvalidos<Vacio>("Selecciona la etapa.");
        auto ps = c_->preparar("UPDATE residencia SET etapa_actual = ? WHERE id = ?");
        ps->setString(1, e);
        ps->setInt64(2, residenciaId);
        ps->executeUpdate();
        return Result<Vacio>::exito({});
    });
}

Result<std::vector<FechaActividad>> MySqlResidencias::fechas(const Sesion& s, int64_t residenciaId,
                                                             const std::string& periodo) {
    using R = Result<std::vector<FechaActividad>>;
    if (s.usuarioId == 0) return sinPermiso<std::vector<FechaActividad>>();
    std::string p = recortar(periodo);
    return protegido<std::vector<FechaActividad>>([&]() -> R {
        if (residenciaId != 0) {
            auto periodoResidencia = periodoDe(*c_, residenciaId);
            if (!periodoResidencia) {
                return noEncontrado<std::vector<FechaActividad>>("No se encontró la residencia.");
            }
            if (p.empty()) p = *periodoResidencia;
        }
        // Fechas generales del periodo y, si se pidió una residencia, también las suyas.
        auto ps = c_->preparar(std::string("SELECT ") + kColumnasFecha +
                               " FROM fecha_actividad WHERE "
                               "(residencia_id IS NULL AND (? = '' OR periodo = ?)) "
                               "OR (? <> 0 AND residencia_id = ?) ORDER BY fecha, id");
        ps->setString(1, p);
        ps->setString(2, p);
        ps->setInt64(3, residenciaId);
        ps->setInt64(4, residenciaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<FechaActividad> r;
        while (rs->next()) r.push_back(leerFecha(*rs));
        return R::exito(std::move(r));
    });
}

Result<int64_t> MySqlResidencias::guardarFecha(const Sesion& s, const FechaActividad& entrada) {
    if (!permitido(s.rol, Accion::EditarFechasYEtapas)) return sinPermiso<int64_t>();
    FechaActividad f = entrada;
    f.periodo = recortar(f.periodo);
    f.tipo = recortar(f.tipo);
    f.descripcion = recortar(f.descripcion);
    return protegido<int64_t>([&]() -> Result<int64_t> {
        if (f.residenciaId != 0) {
            auto periodoResidencia = periodoDe(*c_, f.residenciaId);
            if (!periodoResidencia) return noEncontrado<int64_t>("No se encontró la residencia.");
            if (f.periodo.empty()) f.periodo = *periodoResidencia;
        }
        if (auto m = validarFecha(f); !m.empty()) return datosInvalidos<int64_t>(m);
        if (f.tipoDocumentoId != 0 &&
            !existe(*c_, "SELECT 1 FROM tipo_documento WHERE id = ?", f.tipoDocumentoId)) {
            return noEncontrado<int64_t>(kFormatoNoExiste);
        }

        if (f.id == 0) {
            auto ps = c_->preparar(
                "INSERT INTO fecha_actividad (residencia_id, periodo, tipo, fecha, descripcion, "
                "tipo_documento_id, numero_evaluacion) VALUES (?, ?, ?, ?, ?, ?, ?)");
            idONulo(*ps, 1, f.residenciaId);
            ps->setString(2, f.periodo);
            ps->setString(3, f.tipo);
            ps->setString(4, f.fecha);
            ps->setString(5, f.descripcion);
            idONulo(*ps, 6, f.tipoDocumentoId);
            idONulo(*ps, 7, f.numeroEvaluacion);
            ps->executeUpdate();
            return Result<int64_t>::exito(c_->ultimoId());
        }

        if (!existe(*c_, "SELECT 1 FROM fecha_actividad WHERE id = ?", f.id)) {
            return noEncontrado<int64_t>("No se encontró la fecha.");
        }
        auto ps = c_->preparar(
            "UPDATE fecha_actividad SET residencia_id = ?, periodo = ?, tipo = ?, fecha = ?, "
            "descripcion = ?, tipo_documento_id = ?, numero_evaluacion = ? WHERE id = ?");
        idONulo(*ps, 1, f.residenciaId);
        ps->setString(2, f.periodo);
        ps->setString(3, f.tipo);
        ps->setString(4, f.fecha);
        ps->setString(5, f.descripcion);
        idONulo(*ps, 6, f.tipoDocumentoId);
        idONulo(*ps, 7, f.numeroEvaluacion);
        ps->setInt64(8, f.id);
        ps->executeUpdate();
        return Result<int64_t>::exito(f.id);
    });
}

// --- v2: Seguimiento ------------------------------------------------------

std::vector<TipoDocumento> cargarTipos(Conexion& c) {
    auto ps = c.preparar(
        "SELECT id, clave, nombre, etapa, url_openkm, obligatorio FROM tipo_documento "
        "ORDER BY orden, id");
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    std::vector<TipoDocumento> r;
    while (rs->next()) r.push_back(leerTipo(*rs));
    return r;
}

std::vector<DatosSeguimiento> cargarSeguimiento(Conexion& c, const Sesion& s,
                                                const std::string& periodo) {
    // 1. Residencias con su alumno. La visibilidad por sesión se aplica aquí mismo con
    //    puedeVerResidencia, igual que el mock.
    std::vector<DatosSeguimiento> datos;
    std::map<int64_t, size_t> indice;  // residenciaId -> posición en datos
    {
        auto ps = c.preparar(
            "SELECT r.id, r.matricula, r.proyecto_id, r.asesor_interno_id, r.asesor_externo_id, "
            "r.periodo, r.etapa_actual, a.nombre AS nombre_alumno, a.carrera "
            "FROM residencia r JOIN alumno a ON a.matricula = r.matricula "
            "WHERE ? = '' OR r.periodo = ? ORDER BY r.id");
        ps->setString(1, periodo);
        ps->setString(2, periodo);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) {
            DatosSeguimiento d;
            d.residencia = leerResidencia(*rs);
            d.nombre = texto(*rs, "nombre_alumno");
            d.carrera = texto(*rs, "carrera");
            if (!puedeVerResidencia(s, d.residencia)) continue;
            indice[d.residencia.id] = datos.size();
            datos.push_back(std::move(d));
        }
    }
    if (datos.empty()) return datos;

    // 2. Última versión de cada formato.
    {
        auto ps = c.preparar(
            std::string("SELECT ") + kColumnasEntrega +
            " FROM entrega_documento e JOIN residencia r ON r.id = e.residencia_id "
            "JOIN tipo_documento t ON t.id = e.tipo_documento_id "
            "WHERE (? = '' OR r.periodo = ?) AND e.version = (SELECT MAX(x.version) FROM "
            "entrega_documento x WHERE x.residencia_id = e.residencia_id AND "
            "x.tipo_documento_id = e.tipo_documento_id) ORDER BY t.orden, t.id");
        ps->setString(1, periodo);
        ps->setString(2, periodo);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) {
            EntregaDocumento e = leerEntrega(*rs);
            if (auto it = indice.find(e.residenciaId); it != indice.end()) {
                datos[it->second].ultimas.push_back(std::move(e));
            }
        }
    }

    // 3. Fechas: las generales van a cada residencia de su periodo; las propias, a la suya.
    {
        auto ps = c.preparar(std::string("SELECT ") + kColumnasFecha +
                             " FROM fecha_actividad WHERE ? = '' OR periodo = ? "
                             "ORDER BY fecha, id");
        ps->setString(1, periodo);
        ps->setString(2, periodo);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) {
            FechaActividad f = leerFecha(*rs);
            if (f.residenciaId != 0) {
                if (auto it = indice.find(f.residenciaId); it != indice.end()) {
                    datos[it->second].fechas.push_back(std::move(f));
                }
                continue;
            }
            for (auto& d : datos) {
                if (d.residencia.periodo == f.periodo) d.fechas.push_back(f);
            }
        }
    }
    return datos;
}

Result<Pagina<ResumenResidencia>> MySqlResidencias::buscar(const Sesion& s,
                                                           const FiltroSeguimiento& filtro) {
    using R = Result<Pagina<ResumenResidencia>>;
    if (!puedeVerResidencias(s.rol)) return sinPermiso<Pagina<ResumenResidencia>>();
    FiltroSeguimiento f = filtro;
    f.base = normalizarFiltro(f.base);
    return protegido<Pagina<ResumenResidencia>>([&]() -> R {
        const auto tipos = cargarTipos(*c_);
        const std::string hoy = ahora().substr(0, 10);
        std::vector<ResumenResidencia> filas;
        for (const auto& d : cargarSeguimiento(*c_, s, recortar(f.periodo))) {
            ResumenResidencia r = resumir(d, tipos, hoy);
            if (cumpleFiltro(r, f)) filas.push_back(std::move(r));
        }
        ordenarSeguimiento(filas);
        // Se pagina en memoria: el estado agregado no se puede filtrar en SQL sin repetir
        // la regla, y un periodo tiene decenas de residencias, no miles.
        Pagina<ResumenResidencia> p;
        p.total = static_cast<int64_t>(filas.size());
        const size_t ini =
            static_cast<size_t>(f.base.pagina - 1) * static_cast<size_t>(f.base.porPagina);
        for (size_t i = ini; i < filas.size() && i < ini + static_cast<size_t>(f.base.porPagina);
             ++i) {
            p.elementos.push_back(std::move(filas[i]));
        }
        return R::exito(std::move(p));
    });
}

}  // namespace sr::mysql
