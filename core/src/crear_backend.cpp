// Fábrica del backend: elige Mock* (src/mock/) o MySql* (src/mysql/) según config.modo.
#include "mock/datos_mock.h"
#include "sr/api.h"

#if SR_CON_MYSQL
#include "mysql/servicios_mysql.h"
#endif

namespace sr {

Result<std::shared_ptr<Backend>> crearBackend(const Config& config) {
    using R = Result<std::shared_ptr<Backend>>;
    switch (config.modo) {
        case Config::Modo::Mock:
            try {
                // Cada llamada arranca con los mismos datos de ejemplo.
                return R::exito(mock::crearBackendMock(mock::crearDatosDeEjemplo()));
            } catch (const std::exception&) {
                return R::error(codigo::kInterno, "No se pudo iniciar el backend simulado.");
            }

        case Config::Modo::MySql:
#if SR_CON_MYSQL
            // Se conecta de una vez: si MySQL no responde, la app lo sabe al arrancar.
            return mysql::protegido<std::shared_ptr<Backend>>([&] {
                auto conexion = std::make_shared<mysql::Conexion>(config);
                conexion->obtener();
                return R::exito(mysql::crearBackendMySql(conexion));
            });
#else
            return R::error(codigo::kNoImplementado,
                            "Esta compilación no incluye la conexión a MySQL.");
#endif
    }
    return R::error(codigo::kInterno, "Modo de backend desconocido.");
}

}  // namespace sr
