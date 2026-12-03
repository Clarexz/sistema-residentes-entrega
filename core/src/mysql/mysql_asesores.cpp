// MySqlAsesores (RF-05). Mismas reglas y mensajes que MockAsesores.
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

namespace {

constexpr const char* kColumnas =
    "id, num_empleado, nombre, tipo, departamento, correo, telefono, usuario_id";

Asesor leerAsesor(sql::ResultSet& rs) {
    Asesor a;
    a.id = rs.getInt64("id");
    a.numEmpleado = texto(rs, "num_empleado");
    a.nombre = texto(rs, "nombre");
    a.tipo = texto(rs, "tipo") == "externo" ? TipoAsesor::Externo : TipoAsesor::Interno;
    a.departamento = texto(rs, "departamento");
    a.correo = texto(rs, "correo");
    a.telefono = texto(rs, "telefono");
    a.usuarioId = id(rs, "usuario_id");
    return a;
}

}  // namespace

Result<Pagina<Asesor>> MySqlAsesores::buscar(const Sesion& s, const Filtro& filtro) {
    if (!permitido(s.rol, Accion::VerAsesores)) return sinPermiso<Pagina<Asesor>>();
    const Filtro f = normalizarFiltro(filtro);
    return protegido<Pagina<Asesor>>([&]() -> Result<Pagina<Asesor>> {
        const std::string patron = patronLike(f.texto);
        const std::string donde =
            " FROM asesor WHERE nombre LIKE ? OR num_empleado LIKE ? OR departamento LIKE ?";
        Pagina<Asesor> p;

        auto cuenta = c_->preparar("SELECT COUNT(*)" + donde);
        for (unsigned int i = 1; i <= 3; ++i) cuenta->setString(i, patron);
        std::unique_ptr<sql::ResultSet> rc(cuenta->executeQuery());
        rc->next();
        p.total = rc->getInt64(1);

        auto ps = c_->preparar(std::string("SELECT ") + kColumnas + donde +
                               " ORDER BY nombre, id LIMIT ? OFFSET ?");
        for (unsigned int i = 1; i <= 3; ++i) ps->setString(i, patron);
        ps->setInt(4, f.porPagina);
        ps->setInt(5, (f.pagina - 1) * f.porPagina);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) p.elementos.push_back(leerAsesor(*rs));
        return Result<Pagina<Asesor>>::exito(std::move(p));
    });
}

Result<Asesor> MySqlAsesores::obtener(const Sesion& s, int64_t asesorId) {
    if (!permitido(s.rol, Accion::VerAsesores)) return sinPermiso<Asesor>();
    return protegido<Asesor>([&]() -> Result<Asesor> {
        auto ps = c_->preparar(std::string("SELECT ") + kColumnas + " FROM asesor WHERE id = ?");
        ps->setInt64(1, asesorId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) return noEncontrado<Asesor>("No se encontró el asesor.");
        return Result<Asesor>::exito(leerAsesor(*rs));
    });
}

Result<int64_t> MySqlAsesores::guardar(const Sesion& s, const Asesor& entrada) {
    if (!permitido(s.rol, Accion::EditarAsesores)) return sinPermiso<int64_t>();
    Asesor a = entrada;
    a.nombre = recortar(a.nombre);
    a.numEmpleado = recortar(a.numEmpleado);
    a.departamento = recortar(a.departamento);
    a.correo = recortar(a.correo);
    a.telefono = recortar(a.telefono);
    if (auto m = validarAsesor(a); !m.empty()) return datosInvalidos<int64_t>(m);

    return protegido<int64_t>([&]() -> Result<int64_t> {
        if (a.id != 0) {
            auto existe = c_->preparar("SELECT 1 FROM asesor WHERE id = ?");
            existe->setInt64(1, a.id);
            std::unique_ptr<sql::ResultSet> re(existe->executeQuery());
            if (!re->next()) return noEncontrado<int64_t>("No se encontró el asesor.");
        }
        if (!a.numEmpleado.empty()) {
            auto dup = c_->preparar("SELECT 1 FROM asesor WHERE num_empleado = ? AND id <> ?");
            dup->setString(1, a.numEmpleado);
            dup->setInt64(2, a.id);
            std::unique_ptr<sql::ResultSet> rd(dup->executeQuery());
            if (rd->next()) {
                return Result<int64_t>::error(codigo::kDuplicado,
                                              "Ya existe un asesor con ese número de empleado.");
            }
        }
        if (a.usuarioId != 0) {
            auto cu = c_->preparar("SELECT rol FROM usuario WHERE id = ?");
            cu->setInt64(1, a.usuarioId);
            std::unique_ptr<sql::ResultSet> rc(cu->executeQuery());
            if (!rc->next()) return noEncontrado<int64_t>(kCuentaNoExiste);
            const Rol rol = rolDeBase(texto(*rc, "rol"));
            rc.reset();
            if (auto m = validarCuentaDeAsesor(a.tipo, rol); !m.empty()) {
                return datosInvalidos<int64_t>(m);
            }
            auto lig = c_->preparar("SELECT 1 FROM asesor WHERE usuario_id = ? AND id <> ?");
            lig->setInt64(1, a.usuarioId);
            lig->setInt64(2, a.id);
            std::unique_ptr<sql::ResultSet> rl(lig->executeQuery());
            if (rl->next()) return Result<int64_t>::error(codigo::kDuplicado, kCuentaYaLigada);
        }
        const char* tipo = a.tipo == TipoAsesor::Externo ? "externo" : "interno";

        if (a.id == 0) {
            auto ps = c_->preparar(
                "INSERT INTO asesor (num_empleado, nombre, tipo, departamento, correo, telefono, "
                "usuario_id) VALUES (?, ?, ?, ?, ?, ?, ?)");
            textoONulo(*ps, 1, a.numEmpleado);
            ps->setString(2, a.nombre);
            ps->setString(3, tipo);
            ps->setString(4, a.departamento);
            textoONulo(*ps, 5, a.correo);
            textoONulo(*ps, 6, a.telefono);
            idONulo(*ps, 7, a.usuarioId);
            ps->executeUpdate();
            return Result<int64_t>::exito(c_->ultimoId());
        }

        auto ps = c_->preparar(
            "UPDATE asesor SET num_empleado = ?, nombre = ?, tipo = ?, departamento = ?, "
            "correo = ?, telefono = ?, usuario_id = ? WHERE id = ?");
        textoONulo(*ps, 1, a.numEmpleado);
        ps->setString(2, a.nombre);
        ps->setString(3, tipo);
        ps->setString(4, a.departamento);
        textoONulo(*ps, 5, a.correo);
        textoONulo(*ps, 6, a.telefono);
        idONulo(*ps, 7, a.usuarioId);
        ps->setInt64(8, a.id);
        ps->executeUpdate();
        return Result<int64_t>::exito(a.id);
    });
}

}  // namespace sr::mysql
