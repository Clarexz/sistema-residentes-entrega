// Base para las pruebas de MySql*: recrea el esquema de `sr_test` antes de cada prueba
// aplicando db/migraciones y db/semillas, igual que en una instalación nueva.
//
// Conexión (variables de entorno, con valores por omisión):
//   SR_TEST_MYSQL_HOST=localhost  SR_TEST_MYSQL_PUERTO=3306  SR_TEST_MYSQL_BASE=sr_test
//   SR_TEST_MYSQL_USUARIO=sr_app  SR_TEST_MYSQL_CONTRASENA=(vacía)
// Si no hay conexión, las pruebas se saltan (GTEST_SKIP) en vez de fallar.
#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "comun/texto.h"
#include "mysql/conexion.h"
#include "mysql/instalacion.h"
#include "sr/api.h"

namespace sr::prueba {

inline std::string entorno(const char* nombre, const char* omision) {
    const char* v = std::getenv(nombre);
    return v ? v : omision;
}

inline Config configDePrueba() {
    Config c;
    c.modo = Config::Modo::MySql;
    c.host = entorno("SR_TEST_MYSQL_HOST", "localhost");
    c.puerto = std::stoi(entorno("SR_TEST_MYSQL_PUERTO", "3306"));
    c.base = entorno("SR_TEST_MYSQL_BASE", "sr_test");
    c.usuario = entorno("SR_TEST_MYSQL_USUARIO", "sr_app");
    c.contrasena = entorno("SR_TEST_MYSQL_CONTRASENA", "");
    c.carpetaDocumentos =
        (std::filesystem::temp_directory_path() / "sr_documentos_prueba").string();
    return c;
}

inline void aplicarCarpeta(sql::Connection& con, const std::filesystem::path& carpeta) {
    std::vector<std::filesystem::path> archivos;
    for (const auto& e : std::filesystem::directory_iterator(carpeta)) {
        if (e.path().extension() == ".sql") archivos.push_back(e.path());
    }
    std::sort(archivos.begin(), archivos.end());
    for (const auto& a : archivos) mysql::aplicarArchivo(con, comun::rutaAUtf8(a));
}

// Vacía la carpeta de documentos de prueba. Los archivos cargados quedan de solo lectura,
// y en Windows hay que devolverles el permiso de escritura antes de borrarlos.
inline void limpiarCarpeta(const std::filesystem::path& carpeta) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::exists(carpeta, ec)) return;
    for (const auto& e : fs::recursive_directory_iterator(carpeta, ec)) {
        fs::permissions(e.path(), fs::perms::owner_all, fs::perm_options::add, ec);
    }
    fs::remove_all(carpeta, ec);
}

class MySqlPrueba : public ::testing::Test {
protected:
    void SetUp() override {
        config = configDePrueba();
        limpiarCarpeta(config.carpetaDocumentos);
        try {
            mysql::Conexion c(config);
            sql::Connection& con = c.obtener();
            std::unique_ptr<sql::Statement> st(con.createStatement());
            st->execute("SET FOREIGN_KEY_CHECKS = 0");
            std::unique_ptr<sql::ResultSet> rs(
                st->executeQuery("SELECT table_name FROM information_schema.tables WHERE "
                                 "table_schema = DATABASE()"));
            std::vector<std::string> tablas;
            while (rs->next()) tablas.push_back(rs->getString(1).asStdString());
            for (const auto& t : tablas) st->execute("DROP TABLE `" + t + "`");
            st->execute("SET FOREIGN_KEY_CHECKS = 1");
            const std::filesystem::path raiz = SR_RAIZ_REPO;
            aplicarCarpeta(con, raiz / "db" / "migraciones");
            aplicarCarpeta(con, raiz / "db" / "semillas");
        } catch (const sql::SQLException& e) {
            GTEST_SKIP() << "Sin MySQL de prueba (" << e.what() << "). Ver tests/mysql_prueba.h.";
        }
        auto r = crearBackend(config);
        ASSERT_TRUE(r.ok) << r.mensaje;
        b = r.valor;
    }

    Sesion entrar(const std::string& usuario, const std::string& contrasena) {
        auto r = b->auth->iniciarSesion(usuario, contrasena);
        EXPECT_TRUE(r.ok) << r.mensaje;
        return r.valor;
    }
    Sesion admin() { return entrar("admin", "admin2026"); }

    Config config;
    std::shared_ptr<Backend> b;
};

}  // namespace sr::prueba
