// Respaldo con mysqldump y restauración probada (RNF-08). Usa la base sr_test.
// Respaldar necesita mysqldump en el PATH (o SR_TEST_MYSQLDUMP con su ruta); restaurar,
// además, la cuenta de administración (SR_TEST_MYSQL_ADMIN_USUARIO/CONTRASENA). Sin ellos,
// las pruebas se saltan.
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "comun/texto.h"
#include "mysql/respaldo.h"
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;
namespace fs = std::filesystem;

namespace {

class RespaldoPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        mysqldump = prueba::entorno("SR_TEST_MYSQLDUMP", "mysqldump");
        if (std::system(("\"" + mysqldump + "\" --version > " + nulo()).c_str()) != 0) {
            GTEST_SKIP() << "Sin mysqldump en el PATH.";
        }
        destino = fs::temp_directory_path() / "sr_respaldos_prueba";
        prueba::limpiarCarpeta(destino);
        a = admin();
        ASSERT_TRUE(b->alumnos->guardar(a, {"21580123", "Ana Sofía", "Industrial", "", ""}).ok);
        auto p =
            b->proyectos->guardar(a, {0, "IND-01", "SMED", "", "", "", "AGO-DIC 2026", 0, false});
        residencia =
            b->residencias->guardar(a, {0, "21580123", p.valor, 0, 0, "AGO-DIC 2026", ""}).valor;
        for (const auto& t : b->documentos->tipos(a).valor) {
            if (t.clave == "SOL") sol = t.id;
        }
        origen = fs::temp_directory_path() / "sr_respaldo_solicitud.pdf";
        std::ofstream(origen, std::ios::binary) << "%PDF-1.4 solicitud";
        auto e = b->documentos->subir(a, residencia, sol, comun::rutaAUtf8(origen));
        ASSERT_TRUE(e.ok) << e.mensaje;
        entrega = e.valor.id;
    }
    void TearDown() override {
        fs::remove(origen);
        prueba::limpiarCarpeta(destino);
    }
    static std::string nulo() {
#ifdef _WIN32
        return "NUL";
#else
        return "/dev/null";
#endif
    }
    mysql::OpcionesRespaldo opciones() {
        mysql::OpcionesRespaldo o;
        o.config = config;
        o.destino = comun::rutaAUtf8(destino);
        o.mysqldump = mysqldump;
        return o;
    }

    std::string mysqldump;
    fs::path destino, origen;
    Sesion a;
    int64_t residencia = 0, sol = 0, entrega = 0;
};

}  // namespace

TEST_F(RespaldoPrueba, RespaldaBaseYDocumentos) {
    auto r = mysql::respaldar(opciones());
    ASSERT_TRUE(r.ok) << r.mensaje;
    const fs::path carpeta = comun::rutaDesdeUtf8(r.valor.carpeta);
    EXPECT_TRUE(fs::exists(carpeta / "base.sql"));
    EXPECT_GT(r.valor.bytesBase, 1000);
    EXPECT_EQ(r.valor.documentos, 1);
    std::ifstream m(carpeta / "respaldo.txt");
    std::string manifiesto((std::istreambuf_iterator<char>(m)), {});
    EXPECT_NE(manifiesto.find("sha256="), std::string::npos);
    EXPECT_EQ(manifiesto.find(config.contrasena), std::string::npos) << "sin contraseñas";
}

TEST_F(RespaldoPrueba, ConservaSoloLosUltimos) {
    for (const char* viejo : {"2020-01-01_000000", "2020-01-02_000000", "2020-01-03_000000"}) {
        fs::create_directories(destino / viejo);
        std::ofstream(destino / viejo / "respaldo.txt") << "fecha=vieja\n";
    }
    fs::create_directories(destino / "mis_notas");  // lo que no es respaldo no se toca
    auto o = opciones();
    o.conservar = 2;
    auto r = mysql::respaldar(o);
    ASSERT_TRUE(r.ok) << r.mensaje;
    EXPECT_EQ(r.valor.borrados, 2);
    EXPECT_FALSE(fs::exists(destino / "2020-01-02_000000"));
    EXPECT_TRUE(fs::exists(destino / "2020-01-03_000000"));
    EXPECT_TRUE(fs::exists(destino / "mis_notas"));
}

TEST_F(RespaldoPrueba, MysqldumpQueFallaNoDejaRespaldoComoBueno) {
    auto o = opciones();
    o.config.contrasena = "incorrecta";
    auto r = mysql::respaldar(o);
    EXPECT_EQ(r.codigo, codigo::kSinConexion);
    EXPECT_NE(r.mensaje.find("mysqldump.log"), std::string::npos);
}

TEST_F(RespaldoPrueba, RestauracionProbada) {
    const char* clave = std::getenv("SR_TEST_MYSQL_ADMIN_CONTRASENA");
    if (!clave) GTEST_SKIP() << "Sin SR_TEST_MYSQL_ADMIN_CONTRASENA.";
    auto r = mysql::respaldar(opciones());
    ASSERT_TRUE(r.ok) << r.mensaje;

    // Después del respaldo: un alumno nuevo y la carpeta de documentos perdida.
    ASSERT_TRUE(b->alumnos->guardar(a, {"21580999", "Después", "Industrial", "", ""}).ok);
    prueba::limpiarCarpeta(config.carpetaDocumentos);
    EXPECT_EQ(b->documentos->rutaArchivo(a, entrega).codigo, codigo::kArchivo);

    mysql::OpcionesRestauracion o;
    o.config = config;
    o.usuarioAdminMySql = prueba::entorno("SR_TEST_MYSQL_ADMIN_USUARIO", "root");
    o.contrasenaAdminMySql = clave;
    o.respaldo = r.valor.carpeta;
    auto res = mysql::restaurar(o);
    ASSERT_TRUE(res.ok) << res.mensaje;

    auto otro = crearBackend(config);  // conexión nueva: la base cambió por debajo
    ASSERT_TRUE(otro.ok);
    Sesion s = otro.valor->auth->iniciarSesion("admin", "admin2026").valor;
    EXPECT_TRUE(otro.valor->alumnos->obtener(s, "21580123").ok);
    EXPECT_EQ(otro.valor->alumnos->obtener(s, "21580999").codigo, codigo::kNoEncontrado);
    auto ruta = otro.valor->documentos->rutaArchivo(s, entrega);
    EXPECT_TRUE(ruta.ok) << "el documento vuelve y su huella coincide: " << ruta.mensaje;
}

TEST_F(RespaldoPrueba, RespaldoDanadoNoSeRestaura) {
    auto r = mysql::respaldar(opciones());
    ASSERT_TRUE(r.ok) << r.mensaje;
    std::ofstream(comun::rutaDesdeUtf8(r.valor.carpeta) / "base.sql", std::ios::app) << "x";
    mysql::OpcionesRestauracion o;
    o.config = config;
    o.respaldo = r.valor.carpeta;
    EXPECT_EQ(mysql::restaurar(o).codigo, codigo::kArchivo);
    o.respaldo = comun::rutaAUtf8(destino / "no-existe");
    EXPECT_EQ(mysql::restaurar(o).codigo, codigo::kArchivo);
}
