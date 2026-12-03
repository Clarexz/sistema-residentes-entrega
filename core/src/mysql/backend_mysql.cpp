// Arma el Backend real: todos los servicios MySql* comparten la misma Conexion.
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

std::shared_ptr<Backend> crearBackendMySql(std::shared_ptr<Conexion> c) {
    auto b = std::make_shared<Backend>();
    b->auth = std::make_unique<MySqlAuth>(c);
    b->usuarios = std::make_unique<MySqlUsuarios>(c);
    b->alumnos = std::make_unique<MySqlAlumnos>(c);
    b->asesores = std::make_unique<MySqlAsesores>(c);
    b->proyectos = std::make_unique<MySqlProyectos>(c);
    b->residencias = std::make_unique<MySqlResidencias>(c);
    b->documentos = std::make_unique<MySqlDocumentos>(c);
    b->evaluaciones = std::make_unique<MySqlEvaluaciones>(c);
    b->busqueda = std::make_unique<MySqlBusqueda>(c);
    b->reportes = std::make_unique<MySqlReportes>(c);
    b->panel = std::make_unique<MySqlPanel>(c);
    return b;
}

}  // namespace sr::mysql
