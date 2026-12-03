// sr_base / mysql::instalar contra un servidor MySQL real (fase 4).
// Necesita una cuenta que pueda crear bases y usuarios, distinta de sr_app:
//   SR_TEST_MYSQL_ADMIN_USUARIO (root por omisión) y SR_TEST_MYSQL_ADMIN_CONTRASENA.
// Sin SR_TEST_MYSQL_ADMIN_CONTRASENA la prueba se salta. Usa la base sr_test_instalacion y
// el usuario sr_app_prueba, y los borra al terminar.
#include <filesystem>
#include <fstream>
#include <sstream>

#include "comun/texto.h"
#include "mysql/instalacion.h"
#include "mysql_prueba.h"

using namespace sr;
namespace fs = std::filesystem;

TEST(Instalacion, SentenciasSePartenPorPuntoYComaAlFinal) {
    auto s = mysql::sentenciasDe(
        "-- comentario\nSET NAMES utf8mb4;\nINSERT INTO t VALUES\n  ('a;b'),\n  ('c');\n"
        "  -- otro\nSELECT 1;   \r\n");
    ASSERT_EQ(s.size(), 3u);
    EXPECT_EQ(s[1], "INSERT INTO t VALUES\n  ('a;b'),\n  ('c');\n");
}

TEST(Instalacion, IdentificadoresSeguros) {
    EXPECT_TRUE(mysql::esIdentificadorSeguro("sistema_residentes"));
    EXPECT_FALSE(mysql::esIdentificadorSeguro(""));
    EXPECT_FALSE(mysql::esIdentificadorSeguro("x`; DROP DATABASE y"));
    EXPECT_FALSE(mysql::esIdentificadorSeguro("sr'app"));
}

namespace {

class InstalacionPrueba : public ::testing::Test {
protected:
    void SetUp() override {
        const char* clave = std::getenv("SR_TEST_MYSQL_ADMIN_CONTRASENA");
        if (!clave) GTEST_SKIP() << "Sin SR_TEST_MYSQL_ADMIN_CONTRASENA.";
        o.host = prueba::entorno("SR_TEST_MYSQL_HOST", "localhost");
        o.puerto = std::stoi(prueba::entorno("SR_TEST_MYSQL_PUERTO", "3306"));
        o.usuarioAdminMySql = prueba::entorno("SR_TEST_MYSQL_ADMIN_USUARIO", "root");
        o.contrasenaAdminMySql = clave;
        o.base = "sr_test_instalacion";
        o.usuarioApp = "sr_app_prueba";
        o.carpetaDb = comun::rutaAUtf8(fs::path(SR_RAIZ_REPO) / "db");
        carpeta = fs::temp_directory_path() / "sr_instalacion_prueba";
        fs::remove_all(carpeta);
        o.carpetaDocumentos = comun::rutaAUtf8(carpeta / "documentos");
        o.rutaConfig = comun::rutaAUtf8(carpeta / "config.ini");
        o.usuarioAdmin = "jefa";
        o.contrasenaAdmin = "inicial-2026";
        limpiar();
    }
    void TearDown() override {
        if (IsSkipped()) return;
        limpiar();
        fs::remove_all(carpeta);
    }

    // Conexión con la cuenta de administración de MySQL.
    Config comoAdmin() const {
        Config c;
        c.host = o.host;
        c.puerto = o.puerto;
        c.usuario = o.usuarioAdminMySql;
        c.contrasena = o.contrasenaAdminMySql;
        c.base = "mysql";
        return c;
    }
    void limpiar() {
        mysql::Conexion c(comoAdmin());
        std::unique_ptr<sql::Statement> st(c.obtener().createStatement());
        st->execute("DROP DATABASE IF EXISTS sr_test_instalacion");
        st->execute("DROP USER IF EXISTS 'sr_app_prueba'@'localhost'");
    }
    std::string leer(const fs::path& p) {
        std::ifstream in(p);
        std::stringstream s;
        s << in.rdbuf();
        return s.str();
    }

    mysql::OpcionesInstalacion o;
    fs::path carpeta;
};

}  // namespace

TEST_F(InstalacionPrueba, InstalaDesdeCeroYSePuedeEntrar) {
    auto r = mysql::instalar(o);
    ASSERT_TRUE(r.ok) << r.mensaje;
    EXPECT_FALSE(r.valor.migracionesAplicadas.empty());
    EXPECT_EQ(r.valor.migracionesAplicadas.front(), 1);
    EXPECT_TRUE(r.valor.adminCreado);
    EXPECT_TRUE(fs::is_directory(carpeta / "documentos"));
    EXPECT_EQ(r.valor.config.usuario, "sr_app_prueba");
    EXPECT_EQ(r.valor.config.contrasena.size(), 48u);

    const std::string ini = leer(carpeta / "config.ini");
    EXPECT_NE(ini.find("modo=mysql"), std::string::npos);
    EXPECT_NE(ini.find("contrasena=" + r.valor.config.contrasena), std::string::npos);
    EXPECT_NE(ini.find("carpeta=" + o.carpetaDocumentos), std::string::npos);

    // La app entra con el usuario sr_app_prueba y el administrador inicial.
    auto b = crearBackend(r.valor.config);
    ASSERT_TRUE(b.ok) << b.mensaje;
    auto s = b.valor->auth->iniciarSesion("jefa", "inicial-2026");
    ASSERT_TRUE(s.ok) << s.mensaje;
    EXPECT_EQ(s.valor.rol, Rol::Administrador);
    EXPECT_EQ(b.valor->documentos->tipos(s.valor).valor.size(), 8u) << "catálogo instalado";
    EXPECT_FALSE(b.valor->auth->iniciarSesion("admin", "admin2026").ok)
        << "la semilla 900 de desarrollo no se instala";

    // El usuario de la app solo toca datos (RNF-10).
    mysql::Conexion app(r.valor.config);
    std::unique_ptr<sql::Statement> st(app.obtener().createStatement());
    EXPECT_THROW(st->execute("CREATE TABLE intruso (id INT)"), sql::SQLException);
}

TEST_F(InstalacionPrueba, SegundaVezNoDuplicaNiBorra) {
    ASSERT_TRUE(mysql::instalar(o).ok);
    auto otra = o;
    otra.contrasenaAdmin.clear();  // ya hay administrador: no hace falta
    auto r = mysql::instalar(otra);
    ASSERT_TRUE(r.ok) << r.mensaje;
    EXPECT_TRUE(r.valor.migracionesAplicadas.empty());
    EXPECT_FALSE(r.valor.adminCreado);
    auto b = crearBackend(r.valor.config);
    ASSERT_TRUE(b.ok) << "config.ini queda con la contraseña nueva de la app";
    EXPECT_TRUE(b.valor->auth->iniciarSesion("jefa", "inicial-2026").ok);

    auto m = mysql::migrar(o);
    ASSERT_TRUE(m.ok) << m.mensaje;
    EXPECT_TRUE(m.valor.empty());
}

TEST_F(InstalacionPrueba, ValidaAntesDeTocarNada) {
    auto mal = o;
    mal.base = "x`; DROP DATABASE mysql; --";
    EXPECT_EQ(mysql::instalar(mal).codigo, codigo::kDatosInvalidos);
    mal = o;
    mal.carpetaDb = "/no/existe";
    EXPECT_EQ(mysql::instalar(mal).codigo, codigo::kDatosInvalidos);
    mal = o;
    mal.contrasenaAdmin = "corta";
    EXPECT_EQ(mysql::instalar(mal).codigo, codigo::kDatosInvalidos);
    mal = o;
    mal.contrasenaAdminMySql = "incorrecta";
    EXPECT_EQ(mysql::instalar(mal).codigo, codigo::kSinConexion);
}

TEST_F(InstalacionPrueba, SiFaltaLaContrasenaDelAdminConfigQuedaAlDia) {
    auto sin = o;
    sin.contrasenaAdmin.clear();
    EXPECT_EQ(mysql::instalar(sin).codigo, codigo::kDatosInvalidos) << "no hay administrador";
    // La app ya entra con el config.ini escrito, aunque falte el administrador.
    const std::string ini = leer(carpeta / "config.ini");
    const auto ini0 = ini.find("contrasena=") + 11;
    Config c;
    c.modo = Config::Modo::MySql;
    c.host = o.host;
    c.puerto = o.puerto;
    c.base = o.base;
    c.usuario = o.usuarioApp;
    c.contrasena = ini.substr(ini0, ini.find('\n', ini0) - ini0);
    ASSERT_TRUE(crearBackend(c).ok);
    ASSERT_TRUE(mysql::instalar(o).ok);
}
