// MySqlProyectos (RF-04, RF-15). Mismas reglas y mensajes que MockProyectos.
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

namespace {

constexpr const char* kColumnas =
    "id, clave, titulo, objetivo, empresa, carrera_requerida, periodo, asesor_id, en_banco";

Proyecto leerProyecto(sql::ResultSet& rs) {
    Proyecto p;
    p.id = rs.getInt64("id");
    p.clave = texto(rs, "clave");
    p.titulo = texto(rs, "titulo");
    p.objetivo = texto(rs, "objetivo");
    p.empresa = texto(rs, "empresa");
    p.carreraRequerida = texto(rs, "carrera_requerida");
    p.periodo = texto(rs, "periodo");
    p.asesorId = id(rs, "asesor_id");
    p.enBanco = rs.getBoolean("en_banco");
    return p;
}

void ponerDatos(sql::PreparedStatement& ps, const Proyecto& p) {
    ps.setString(1, p.clave);
    ps.setString(2, p.titulo);
    textoONulo(ps, 3, p.objetivo);
    textoONulo(ps, 4, p.empresa);
    textoONulo(ps, 5, p.carreraRequerida);
    ps.setString(6, p.periodo);
    idONulo(ps, 7, p.asesorId);
    ps.setBoolean(8, p.enBanco);
}

bool existe(Conexion& c, const char* consulta, int64_t id) {
    auto ps = c.preparar(consulta);
    ps->setInt64(1, id);
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    return rs->next();
}

}  // namespace

Result<Pagina<Proyecto>> MySqlProyectos::buscar(const Sesion& s, const Filtro& filtro,
                                                bool soloBanco) {
    if (!permitido(s.rol, Accion::VerProyectos)) return sinPermiso<Pagina<Proyecto>>();
    const Filtro f = normalizarFiltro(filtro);
    return protegido<Pagina<Proyecto>>([&]() -> Result<Pagina<Proyecto>> {
        const std::string patron = patronLike(f.texto);
        const std::string donde =
            " FROM proyecto WHERE (? = 0 OR en_banco = 1) AND (clave LIKE ? OR titulo LIKE ? "
            "OR empresa LIKE ? OR carrera_requerida LIKE ? OR periodo LIKE ?)";
        auto parametros = [&](sql::PreparedStatement& ps) {
            ps.setBoolean(1, soloBanco);
            for (unsigned int i = 2; i <= 6; ++i) ps.setString(i, patron);
        };
        Pagina<Proyecto> p;

        auto cuenta = c_->preparar("SELECT COUNT(*)" + donde);
        parametros(*cuenta);
        std::unique_ptr<sql::ResultSet> rc(cuenta->executeQuery());
        rc->next();
        p.total = rc->getInt64(1);

        auto ps = c_->preparar(std::string("SELECT ") + kColumnas + donde +
                               " ORDER BY clave LIMIT ? OFFSET ?");
        parametros(*ps);
        ps->setInt(7, f.porPagina);
        ps->setInt(8, (f.pagina - 1) * f.porPagina);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) p.elementos.push_back(leerProyecto(*rs));
        return Result<Pagina<Proyecto>>::exito(std::move(p));
    });
}

Result<Proyecto> MySqlProyectos::obtener(const Sesion& s, int64_t proyectoId) {
    if (!permitido(s.rol, Accion::VerProyectos)) return sinPermiso<Proyecto>();
    return protegido<Proyecto>([&]() -> Result<Proyecto> {
        auto ps = c_->preparar(std::string("SELECT ") + kColumnas + " FROM proyecto WHERE id = ?");
        ps->setInt64(1, proyectoId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) return noEncontrado<Proyecto>("No se encontró el proyecto.");
        return Result<Proyecto>::exito(leerProyecto(*rs));
    });
}

Result<int64_t> MySqlProyectos::guardar(const Sesion& s, const Proyecto& entrada) {
    if (!permitido(s.rol, Accion::EditarProyectos)) return sinPermiso<int64_t>();
    Proyecto p = entrada;
    p.clave = recortar(p.clave);
    p.titulo = recortar(p.titulo);
    p.objetivo = recortar(p.objetivo);
    p.empresa = recortar(p.empresa);
    p.carreraRequerida = recortar(p.carreraRequerida);
    p.periodo = recortar(p.periodo);
    if (auto m = validarProyecto(p); !m.empty()) return datosInvalidos<int64_t>(m);

    return protegido<int64_t>([&]() -> Result<int64_t> {
        if (p.asesorId != 0 && !existe(*c_, "SELECT 1 FROM asesor WHERE id = ?", p.asesorId)) {
            return noEncontrado<int64_t>("El asesor seleccionado no existe.");
        }
        auto dup = c_->preparar("SELECT 1 FROM proyecto WHERE clave = ? AND id <> ?");
        dup->setString(1, p.clave);
        dup->setInt64(2, p.id);
        std::unique_ptr<sql::ResultSet> rd(dup->executeQuery());
        if (rd->next()) {
            return Result<int64_t>::error(codigo::kDuplicado,
                                          "Ya existe un proyecto con esa clave.");
        }

        if (p.id == 0) {
            auto ps = c_->preparar(
                "INSERT INTO proyecto (clave, titulo, objetivo, empresa, carrera_requerida, "
                "periodo, asesor_id, en_banco) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
            ponerDatos(*ps, p);
            ps->executeUpdate();
            return Result<int64_t>::exito(c_->ultimoId());
        }

        if (!existe(*c_, "SELECT 1 FROM proyecto WHERE id = ?", p.id)) {
            return noEncontrado<int64_t>("No se encontró el proyecto.");
        }
        auto ps = c_->preparar(
            "UPDATE proyecto SET clave = ?, titulo = ?, objetivo = ?, empresa = ?, "
            "carrera_requerida = ?, periodo = ?, asesor_id = ?, en_banco = ? WHERE id = ?");
        ponerDatos(*ps, p);
        ps->setInt64(9, p.id);
        ps->executeUpdate();
        return Result<int64_t>::exito(p.id);
    });
}

}  // namespace sr::mysql
