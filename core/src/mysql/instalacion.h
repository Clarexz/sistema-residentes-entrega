// Creación y actualización de la base en la PC de la universidad (fase 4).
// La usa la herramienta sr_base (core/herramienta/), que corre el instalador o el técnico.
// No es parte del contrato: la interfaz nunca crea bases ni usuarios de MySQL.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "mysql/jdbc.h"
#include "sr/api.h"

namespace sr::mysql {

struct OpcionesInstalacion {
    // Cuenta de MySQL con permiso de crear bases y usuarios (root en la instalación).
    std::string host = "localhost";
    int puerto = 3306;
    std::string usuarioAdminMySql = "root";
    std::string contrasenaAdminMySql;

    std::string base = "sistema_residentes";
    std::string usuarioApp = "sr_app";
    std::string carpetaDb;          // la carpeta db/ con migraciones/ y semillas/
    std::string carpetaDocumentos;  // va a config.ini; se crea si no existe
    std::string rutaConfig;         // config.ini que se escribe al final

    // Administrador inicial del sistema. Solo se crea si la base no tiene ninguno.
    std::string usuarioAdmin = "admin";
    std::string nombreAdmin = "Administrador del sistema";
    std::string contrasenaAdmin;
};

struct ResultadoInstalacion {
    std::vector<int> migracionesAplicadas;  // números, en orden
    bool adminCreado = false;
    Config config;  // lo que quedó en config.ini
};

// Crea (o pone al día) la base, el usuario de la app con una contraseña nueva aleatoria y
// permisos solo de datos (RNF-10), aplica las migraciones pendientes y las semillas de
// instalación (las 9xx son de desarrollo y nunca se aplican), crea el administrador inicial
// y escribe config.ini. Se puede volver a correr: no borra datos.
Result<ResultadoInstalacion> instalar(const OpcionesInstalacion& o);

// Conexión con la cuenta de administración de MySQL (sin base seleccionada).
// Lanza sql::SQLException si no puede conectarse.
std::unique_ptr<sql::Connection> conectarComoAdmin(const OpcionesInstalacion& o);

// Solo aplica las migraciones pendientes (al instalar una versión nueva de la app).
Result<std::vector<int>> migrar(const OpcionesInstalacion& o);

// Parte un script .sql en sentencias: cada una termina con ';' al final de su línea y las
// líneas que empiezan con "--" se ignoran (ver db/README.md).
std::vector<std::string> sentenciasDe(const std::string& script);

// Aplica un archivo .sql completo en la conexión.
void aplicarArchivo(sql::Connection& con, const std::string& rutaUtf8);

// Escribe config.ini con las secciones que lee cargarConfig.
Result<Vacio> escribirConfig(const Config& c, const std::string& rutaUtf8);

// true si es un nombre simple de base o usuario (letras, dígitos y _). Los nombres no se
// pueden pasar como parámetros de una consulta preparada, así que se validan antes.
bool esIdentificadorSeguro(const std::string& nombre);

}  // namespace sr::mysql
