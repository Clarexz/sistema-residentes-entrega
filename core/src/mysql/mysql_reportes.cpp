// MySqlReportes (RF-17). Mismas columnas que MockReportes; la interfaz muestra la tabla y la
// exporta a CSV. Periodo vacío = todos los periodos.
#include <cstdio>

#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

namespace {

const char* estadoLegible(const std::string& s) {
    if (s == "entregado") return nombreEstado(EstadoDoc::Entregado);
    if (s == "en_revision") return nombreEstado(EstadoDoc::EnRevision);
    if (s == "con_correcciones") return nombreEstado(EstadoDoc::ConCorrecciones);
    if (s == "completado") return nombreEstado(EstadoDoc::Completado);
    return nombreEstado(EstadoDoc::Pendiente);
}

// Ejecuta la consulta con el periodo en los dos primeros parámetros y agrega una fila por
// renglón, leyendo las columnas en orden como texto.
void llenar(Conexion& c, const std::string& consulta, const std::string& periodo, TablaReporte& t) {
    auto ps = c.preparar(consulta);
    ps->setString(1, periodo);
    ps->setString(2, periodo);
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    const auto columnas = static_cast<unsigned int>(t.columnas.size());
    while (rs->next()) {
        std::vector<std::string> fila;
        for (unsigned int i = 1; i <= columnas; ++i) {
            fila.push_back(rs->isNull(i) ? std::string() : rs->getString(i).asStdString());
        }
        t.filas.push_back(std::move(fila));
    }
}

}  // namespace

Result<TablaReporte> MySqlReportes::generar(const Sesion& s, TipoReporte tipo,
                                            const std::string& periodo) {
    if (!permitido(s.rol, Accion::GenerarReportes)) return sinPermiso<TablaReporte>();
    const std::string p = recortar(periodo);
    const std::string sufijo = p.empty() ? "" : " · " + p;

    return protegido<TablaReporte>([&]() -> Result<TablaReporte> {
        TablaReporte t;
        switch (tipo) {
            case TipoReporte::Alumnos:
                t.titulo = "Estudiantes residentes" + sufijo;
                t.columnas = {"Número de control", "Nombre",         "Carrera", "Proyecto",
                              "Asesor interno",    "Asesor externo", "Etapa"};
                llenar(*c_,
                       "SELECT r.matricula, a.nombre, a.carrera, p.titulo, ai.nombre, ae.nombre, "
                       "r.etapa_actual FROM residencia r "
                       "JOIN alumno a ON a.matricula = r.matricula "
                       "JOIN proyecto p ON p.id = r.proyecto_id "
                       "LEFT JOIN asesor ai ON ai.id = r.asesor_interno_id "
                       "LEFT JOIN asesor ae ON ae.id = r.asesor_externo_id "
                       "WHERE ? = '' OR r.periodo = ? ORDER BY a.nombre, r.matricula",
                       p, t);
                break;

            case TipoReporte::Proyectos:
                t.titulo = "Proyectos" + sufijo;
                t.columnas = {"Clave",     "Título", "Empresa",
                              "Carrera",   "Asesor", "Banco de Proyectos",
                              "Residentes"};
                llenar(*c_,
                       "SELECT p.clave, p.titulo, p.empresa, p.carrera_requerida, a.nombre, "
                       "IF(p.en_banco, 'Sí', 'No'), "
                       "(SELECT COUNT(*) FROM residencia r WHERE r.proyecto_id = p.id) "
                       "FROM proyecto p LEFT JOIN asesor a ON a.id = p.asesor_id "
                       "WHERE ? = '' OR p.periodo = ? ORDER BY p.clave",
                       p, t);
                break;

            case TipoReporte::Documentos:
                t.titulo = "Documentos entregados" + sufijo;
                t.columnas = {"Número de control", "Nombre", "Formato",
                              "Versión",           "Estado", "Fecha de entrega"};
                llenar(*c_,
                       "SELECT r.matricula, a.nombre, td.clave, e.version, e.estado, "
                       "DATE_FORMAT(e.fecha_entrega, '%Y-%m-%d %H:%i:%s') "
                       "FROM entrega_documento e "
                       "JOIN residencia r ON r.id = e.residencia_id "
                       "JOIN alumno a ON a.matricula = r.matricula "
                       "JOIN tipo_documento td ON td.id = e.tipo_documento_id "
                       "WHERE ? = '' OR r.periodo = ? "
                       "ORDER BY a.nombre, r.matricula, td.orden, e.version",
                       p, t);
                for (auto& fila : t.filas) fila[4] = estadoLegible(fila[4]);
                break;

            case TipoReporte::Avances:
                t.titulo = "Avance por estudiante" + sufijo;
                t.columnas = {
                    "Número de control",       "Nombre",       "Etapa",   "Documentos completados",
                    "Documentos obligatorios", "Evaluaciones", "Promedio"};
                // Completado = formato obligatorio con alguna versión completada.
                llenar(*c_,
                       "SELECT r.matricula, a.nombre, r.etapa_actual, "
                       "(SELECT COUNT(DISTINCT e.tipo_documento_id) FROM entrega_documento e "
                       " JOIN tipo_documento td ON td.id = e.tipo_documento_id "
                       " WHERE e.residencia_id = r.id AND td.obligatorio = 1 "
                       " AND e.estado = 'completado'), "
                       "(SELECT COUNT(*) FROM tipo_documento WHERE obligatorio = 1), "
                       "(SELECT COUNT(*) FROM evaluacion v WHERE v.residencia_id = r.id), "
                       "(SELECT FORMAT(AVG(v.calificacion), 1, 'en_US') FROM evaluacion v "
                       " WHERE v.residencia_id = r.id) "
                       "FROM residencia r JOIN alumno a ON a.matricula = r.matricula "
                       "WHERE ? = '' OR r.periodo = ? ORDER BY a.nombre, r.matricula",
                       p, t);
                break;
        }
        return Result<TablaReporte>::exito(std::move(t));
    });
}

}  // namespace sr::mysql
