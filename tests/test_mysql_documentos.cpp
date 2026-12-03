// MySqlDocumentos contra la base sr_test y una carpeta temporal (RF-08 a RF-13, RF-19, RNF-11).
#include <filesystem>
#include <fstream>

#include "comun/texto.h"
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;
namespace fs = std::filesystem;

namespace {

// Una residencia lista y un archivo de origen. Los formatos vienen de la semilla 001:
// F37 (obligatorio) y ANX (opcional).
class MySqlDocumentosPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        a = admin();
        ASSERT_TRUE(
            b->alumnos->guardar(a, {"21580123", "Ana Sofía", "Ingeniería Industrial", "", ""}).ok);
        auto p =
            b->proyectos->guardar(a, {0, "IND-01", "SMED", "", "", "", "AGO-DIC 2026", 0, false});
        ASSERT_TRUE(p.ok);
        auto r = b->residencias->guardar(a, {0, "21580123", p.valor, 0, 0, "AGO-DIC 2026", ""});
        ASSERT_TRUE(r.ok);
        residencia = r.valor;
        auto t = b->documentos->tipos(a);
        ASSERT_TRUE(t.ok) << t.mensaje;
        for (const auto& x : t.valor) {
            if (x.clave == "F37") f37 = x.id;
            if (x.clave == "ANX") anexo = x.id;
        }
        ASSERT_GT(f37, 0);
        origen = fs::temp_directory_path() / sr::comun::rutaDesdeUtf8("Reporte preliminar ñ.DOCX");
        std::ofstream(origen, std::ios::binary) << std::string("PK\x03\x04 contenido\0binario", 22);
    }
    void TearDown() override { fs::remove(origen); }

    // Las rutas del contrato van en UTF-8 (en Windows, path::string() no lo es).
    std::string rutaOrigen() const { return sr::comun::rutaAUtf8(origen); }

    Sesion a;
    int64_t residencia = 0, f37 = 0, anexo = 0;
    fs::path origen;
};

}  // namespace

TEST_F(MySqlDocumentosPrueba, TiposVienenDeLaSemillaEnOrden) {
    auto t = b->documentos->tipos(a).valor;
    ASSERT_EQ(t.size(), 8u);
    EXPECT_EQ(t.front().clave, "SOL");
    EXPECT_FALSE(t.back().obligatorio);
}

TEST_F(MySqlDocumentosPrueba, SubirCopiaIntactoYDeSoloLectura) {
    auto e = b->documentos->subir(a, residencia, f37, rutaOrigen());
    ASSERT_TRUE(e.ok) << e.mensaje;
    EXPECT_EQ(e.valor.version, 1);
    EXPECT_EQ(e.valor.estado, EstadoDoc::Entregado);
    EXPECT_EQ(e.valor.nombreArchivo, "Reporte preliminar ñ.DOCX");
    EXPECT_EQ(e.valor.tamanoBytes, 22);

    auto ruta = b->documentos->rutaArchivo(a, e.valor.id);
    ASSERT_TRUE(ruta.ok) << ruta.mensaje;
    EXPECT_NE(ruta.valor, rutaOrigen()) << "se guarda una copia, no el original";
    const fs::path guardada = sr::comun::rutaDesdeUtf8(ruta.valor);
    EXPECT_EQ(guardada.filename().string(), std::to_string(residencia) + "_F37_v1.docx");
    std::ifstream copia(guardada, std::ios::binary), original(origen, std::ios::binary);
    EXPECT_EQ(std::string(std::istreambuf_iterator<char>(copia), {}),
              std::string(std::istreambuf_iterator<char>(original), {}));
    auto perms = fs::status(guardada).permissions();
    EXPECT_EQ(perms & fs::perms::owner_write, fs::perms::none);

    auto lista = b->documentos->entregas(a, residencia);
    ASSERT_TRUE(lista.ok);
    ASSERT_EQ(lista.valor.size(), 1u);
    EXPECT_EQ(lista.valor[0].sha256, e.valor.sha256);
    EXPECT_EQ(lista.valor[0].tamanoBytes, 22);
}

TEST_F(MySqlDocumentosPrueba, ArchivoModificadoSeDetecta) {
    auto e = b->documentos->subir(a, residencia, f37, rutaOrigen());
    ASSERT_TRUE(e.ok);
    const fs::path ruta = sr::comun::rutaDesdeUtf8(b->documentos->rutaArchivo(a, e.valor.id).valor);
    fs::permissions(ruta, fs::perms::owner_write, fs::perm_options::add);
    std::ofstream(ruta, std::ios::app) << "cambio";
    EXPECT_EQ(b->documentos->rutaArchivo(a, e.valor.id).codigo, codigo::kArchivo);
}

TEST_F(MySqlDocumentosPrueba, RecorridoCompletoConVersionesEHistorial) {
    auto pendientesAntes = b->documentos->pendientes(a, residencia).valor.size();
    auto v1 = b->documentos->subir(a, residencia, f37, rutaOrigen()).valor;
    EXPECT_EQ(b->documentos->pendientes(a, residencia).valor.size(), pendientesAntes - 1);

    ASSERT_TRUE(b->documentos->cambiarEstado(a, v1.id, EstadoDoc::EnRevision, "").ok);
    EXPECT_EQ(b->documentos->cambiarEstado(a, v1.id, EstadoDoc::ConCorrecciones, "").codigo,
              codigo::kDatosInvalidos);
    ASSERT_TRUE(
        b->documentos->cambiarEstado(a, v1.id, EstadoDoc::ConCorrecciones, "Falta el cronograma")
            .ok);

    auto v2 = b->documentos->subir(a, residencia, f37, rutaOrigen());
    ASSERT_TRUE(v2.ok) << v2.mensaje;
    EXPECT_EQ(v2.valor.version, 2);
    EXPECT_EQ(b->documentos->cambiarEstado(a, v1.id, EstadoDoc::EnRevision, "").codigo,
              codigo::kDatosInvalidos)
        << "una versión vieja no cambia de estado";
    ASSERT_TRUE(b->documentos->cambiarEstado(a, v2.valor.id, EstadoDoc::Completado, "").ok);
    EXPECT_EQ(b->documentos->subir(a, residencia, f37, rutaOrigen()).codigo,
              codigo::kDatosInvalidos)
        << "completado no acepta otra versión";

    auto h = b->documentos->historial(a, v1.id);
    ASSERT_TRUE(h.ok);
    ASSERT_EQ(h.valor.size(), 3u);
    EXPECT_EQ(h.valor[0].estadoNuevo, EstadoDoc::Entregado);
    EXPECT_EQ(h.valor[2].estadoNuevo, EstadoDoc::ConCorrecciones);
    EXPECT_EQ(h.valor[2].observaciones, "Falta el cronograma");

    auto vs = b->documentos->versiones(a, residencia, f37).valor;
    ASSERT_EQ(vs.size(), 2u);
    EXPECT_EQ(vs[0].version, 2);
    EXPECT_EQ(vs[0].estado, EstadoDoc::Completado);
    EXPECT_EQ(b->documentos->entregas(a, residencia).valor.size(), 1u) << "solo la última versión";
}

TEST_F(MySqlDocumentosPrueba, OpcionalNoCuentaComoPendiente) {
    for (const auto& t : b->documentos->pendientes(a, residencia).valor) {
        EXPECT_NE(t.id, anexo);
    }
}

TEST_F(MySqlDocumentosPrueba, ErroresDeArchivoYDeDatos) {
    EXPECT_EQ(b->documentos->subir(a, residencia, f37, "/no/existe.pdf").codigo, codigo::kArchivo);
    EXPECT_EQ(b->documentos->subir(a, 999999, f37, rutaOrigen()).codigo, codigo::kNoEncontrado);
    EXPECT_EQ(b->documentos->subir(a, residencia, 999999, rutaOrigen()).codigo,
              codigo::kNoEncontrado);
    EXPECT_EQ(b->documentos->cambiarEstado(a, 999999, EstadoDoc::Completado, "").codigo,
              codigo::kNoEncontrado);
    EXPECT_EQ(b->documentos->entregas(a, 999999).codigo, codigo::kNoEncontrado);
}

TEST_F(MySqlDocumentosPrueba, SinCarpetaConfiguradaNoSube) {
    Config c = config;
    c.carpetaDocumentos.clear();
    auto otro = crearBackend(c);
    ASSERT_TRUE(otro.ok);
    EXPECT_EQ(otro.valor->documentos->subir(a, residencia, f37, rutaOrigen()).codigo,
              codigo::kArchivo);
}

TEST_F(MySqlDocumentosPrueba, AsesorVePeroNoRevisa) {
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "asesor", "Asesor", Rol::AsesorInterno, true}, "asesor2026")
            .ok);
    Sesion asesor = entrar("asesor", "asesor2026");
    auto e = b->documentos->subir(a, residencia, f37, rutaOrigen()).valor;
    EXPECT_TRUE(b->documentos->entregas(asesor, residencia).ok);
    EXPECT_EQ(b->documentos->subir(asesor, residencia, f37, rutaOrigen()).codigo,
              codigo::kNoAutorizado);
    EXPECT_EQ(b->documentos->cambiarEstado(asesor, e.id, EstadoDoc::EnRevision, "").codigo,
              codigo::kNoAutorizado);
}
