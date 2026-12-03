// MySqlBusqueda (RF-14). Mismas reglas y mensajes que MockBusqueda: hasta 50 resultados por
// tipo, y cada tipo solo aparece si el rol puede verlo (RF-18).
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

namespace {

constexpr int kMaxPorTipo = 50;

const char* nombreEstadoBase(const std::string& s) {
    if (s == "entregado") return nombreEstado(EstadoDoc::Entregado);
    if (s == "en_revision") return nombreEstado(EstadoDoc::EnRevision);
    if (s == "con_correcciones") return nombreEstado(EstadoDoc::ConCorrecciones);
    if (s == "completado") return nombreEstado(EstadoDoc::Completado);
    return nombreEstado(EstadoDoc::Pendiente);
}

}  // namespace

Result<std::vector<ResultadoBusqueda>> MySqlBusqueda::buscar(const Sesion& s,
                                                             const std::string& texto) {
    using RB = ResultadoBusqueda;
    using R = Result<std::vector<RB>>;
    if (s.usuarioId == 0) return sinPermiso<std::vector<RB>>();
    const std::string t = recortar(texto);
    if (t.size() < 2)
        return datosInvalidos<std::vector<RB>>("Escribe al menos 2 letras para buscar.");
    const std::string patron = patronLike(t);

    return protegido<std::vector<RB>>([&]() -> R {
        std::vector<RB> r;
        auto consultar = [&](const std::string& sql, int parametros, auto&& agregar) {
            auto ps = c_->preparar(sql + " LIMIT ?");
            for (int i = 1; i <= parametros; ++i)
                ps->setString(static_cast<unsigned int>(i), patron);
            ps->setInt(static_cast<unsigned int>(parametros + 1), kMaxPorTipo);
            std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
            while (rs->next()) agregar(*rs);
        };

        if (permitido(s.rol, Accion::VerAlumnos)) {
            consultar(
                "SELECT matricula, nombre, carrera FROM alumno WHERE matricula LIKE ? OR "
                "nombre LIKE ? ORDER BY nombre",
                2, [&](sql::ResultSet& rs) {
                    const std::string m = mysql::texto(rs, "matricula");
                    r.push_back({RB::Tipo::Alumno, m, mysql::texto(rs, "nombre"),
                                 m + " · " + mysql::texto(rs, "carrera")});
                });
        }
        if (permitido(s.rol, Accion::VerProyectos)) {
            consultar(
                "SELECT id, clave, titulo, empresa FROM proyecto WHERE clave LIKE ? OR "
                "titulo LIKE ? OR empresa LIKE ? ORDER BY clave",
                3, [&](sql::ResultSet& rs) {
                    r.push_back({RB::Tipo::Proyecto, std::to_string(rs.getInt64("id")),
                                 mysql::texto(rs, "titulo"),
                                 mysql::texto(rs, "clave") + " · " + mysql::texto(rs, "empresa")});
                });
        }
        if (permitido(s.rol, Accion::VerAsesores)) {
            consultar(
                "SELECT id, nombre, tipo, departamento FROM asesor WHERE nombre LIKE ? OR "
                "departamento LIKE ? ORDER BY nombre",
                2, [&](sql::ResultSet& rs) {
                    const bool interno = mysql::texto(rs, "tipo") == "interno";
                    r.push_back({RB::Tipo::Asesor, std::to_string(rs.getInt64("id")),
                                 mysql::texto(rs, "nombre"),
                                 std::string(interno ? "Interno · " : "Externo · ") +
                                     mysql::texto(rs, "departamento")});
                });
        }
        if (permitido(s.rol, Accion::VerDocumentos)) {
            consultar(
                "SELECT e.id, e.nombre_archivo, e.version, e.estado, t.clave, a.nombre "
                "FROM entrega_documento e JOIN tipo_documento t ON t.id = e.tipo_documento_id "
                "JOIN residencia r ON r.id = e.residencia_id "
                "JOIN alumno a ON a.matricula = r.matricula "
                "WHERE e.nombre_archivo LIKE ? OR a.nombre LIKE ? OR t.clave LIKE ? OR "
                "t.nombre LIKE ? ORDER BY e.fecha_entrega DESC, e.id DESC",
                4, [&](sql::ResultSet& rs) {
                    r.push_back(
                        {RB::Tipo::Documento, std::to_string(rs.getInt64("id")),
                         mysql::texto(rs, "clave") + " · " + mysql::texto(rs, "nombre_archivo"),
                         mysql::texto(rs, "nombre") + " · versión " +
                             std::to_string(rs.getUInt("version")) + " · " +
                             nombreEstadoBase(mysql::texto(rs, "estado"))});
                });
        }
        return R::exito(std::move(r));
    });
}

}  // namespace sr::mysql
