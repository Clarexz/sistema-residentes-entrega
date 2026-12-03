// Respaldo y restauración de la base y de la carpeta de documentos (RNF-08, fase 4).
// Lo usa sr_base; la tarea programada de Windows corre "sr_base respaldar" cada día.
#pragma once

#include <string>

#include "sr/api.h"

namespace sr::mysql {

struct OpcionesRespaldo {
    Config config;                        // el de config.ini: respalda con el usuario de la app
    std::string destino;                  // carpeta de respaldos; se crea si no existe
    std::string mysqldump = "mysqldump";  // ruta del ejecutable (el instalador da la completa)
    int conservar = 30;                   // respaldos que se quedan; los más viejos se borran
};

struct Respaldo {
    std::string carpeta;  // destino/AAAA-MM-DD_HHMMSS
    int64_t bytesBase = 0;
    int documentos = 0;  // archivos copiados
    int borrados = 0;    // respaldos viejos que se quitaron
};

// Crea destino/AAAA-MM-DD_HHMMSS con base.sql (mysqldump, transacción consistente),
// documentos/ (copia de la carpeta de documentos) y respaldo.txt (fecha y SHA-256 de base.sql).
Result<Respaldo> respaldar(const OpcionesRespaldo& o);

struct OpcionesRestauracion {
    Config config;  // el de config.ini: qué base y qué carpeta de documentos se reemplazan
    std::string usuarioAdminMySql = "root";
    std::string contrasenaAdminMySql;
    std::string respaldo;  // una carpeta creada por respaldar
};

struct Restauracion {
    std::string documentosAnteriores;  // adonde se movió la carpeta de documentos previa
};

// Comprueba la huella de base.sql, lo carga en una base temporal y, si todo entró, cambia las
// tablas de la base real por las restauradas. Los documentos actuales no se borran: se mueven
// a "<carpeta>.antes_<fecha>" y en su lugar se copian los del respaldo.
Result<Restauracion> restaurar(const OpcionesRestauracion& o);

}  // namespace sr::mysql
