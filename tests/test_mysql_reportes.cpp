// MySqlReportes contra la base sr_test (RF-17).
#include <filesystem>
#include <fstream>

#include "comun/texto.h"
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

namespace {

// Dos residencias en AGO-DIC 2026 y una en ENE-JUN 2027, con una entrega completada y dos
// evaluaciones en la primera.
class MySqlReportesPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        a = admin();
        for (const Alumno& al :
             {Alumno{"21580123", "Ana Sofía", "Ingeniería Industrial", "", ""},
              Alumno{"21580145", "Luis Ángel", "Ingeniería Industrial", "", ""},
              Alumno{"21580167", "María Fernanda", "Ingeniería Industrial", "", ""}}) {
            ASSERT_TRUE(b->alumnos->guardar(a, al).ok);
        }
        interno =
            b->asesores
                ->guardar(a, {0, "1042", "Laura Garza", TipoAsesor::Interno, "Sistemas", "", ""})
                .valor;
        auto p1 = b->proyectos
                      ->guardar(a, {0, "IND-01", "SMED", "", "Manufacturas", "Industrial", kPeriodo,
                                    interno, false})
                      .valor;
        auto p2 = b->proyectos
                      ->guardar(a, {0, "BP-07", "Balanceo", "", "Manufacturas", "Industrial",
                                    kPeriodo, 0, true})
                      .valor;
        auto p3 =
            b->proyectos->guardar(a, {0, "IND-02", "Mermas", "", "", "", "ENE-JUN 2027", 0, false})
                .valor;
        r1 = b->residencias->guardar(a, {0, "21580123", p1, interno, 0, kPeriodo, ""}).valor;
        ASSERT_TRUE(b->residencias->guardar(a, {0, "21580145", p1, 0, 0, kPeriodo, ""}).ok);
        ASSERT_TRUE(b->residencias->guardar(a, {0, "21580167", p3, 0, 0, "ENE-JUN 2027", ""}).ok);
        (void)p2;

        const auto archivo = std::filesystem::temp_directory_path() / "solicitud.pdf";
        std::ofstream(archivo) << "%PDF";
        auto e = b->documentos->subir(a, r1, b->documentos->tipos(a).valor.front().id,
                                      comun::rutaAUtf8(archivo));
        std::filesystem::remove(archivo);
        ASSERT_TRUE(e.ok) << e.mensaje;
        ASSERT_TRUE(b->documentos->cambiarEstado(a, e.valor.id, EstadoDoc::Completado, "").ok);
        ASSERT_TRUE(b->evaluaciones->registrar(a, {0, r1, 1, interno, 90, "", ""}).ok);
        ASSERT_TRUE(b->evaluaciones->registrar(a, {0, r1, 2, interno, 85, "", ""}).ok);
    }

    TablaReporte generar(TipoReporte t, const std::string& periodo = kPeriodo) {
        auto r = b->reportes->generar(a, t, periodo);
        EXPECT_TRUE(r.ok) << r.mensaje;
        for (const auto& fila : r.valor.filas) EXPECT_EQ(fila.size(), r.valor.columnas.size());
        return r.valor;
    }

    static constexpr const char* kPeriodo = "AGO-DIC 2026";
    Sesion a;
    int64_t interno = 0, r1 = 0;
};

}  // namespace

TEST_F(MySqlReportesPrueba, AlumnosDelPeriodo) {
    auto t = generar(TipoReporte::Alumnos);
    EXPECT_EQ(t.titulo, "Estudiantes residentes · AGO-DIC 2026");
    ASSERT_EQ(t.filas.size(), 2u);
    EXPECT_EQ(t.filas[0][0], "21580123");
    EXPECT_EQ(t.filas[0][4], "Laura Garza");
    EXPECT_EQ(t.filas[0][5], "") << "sin asesor externo";
    EXPECT_EQ(t.filas[0][6], "Asignación");
    EXPECT_EQ(generar(TipoReporte::Alumnos, "").filas.size(), 3u) << "sin periodo: todos";
}

TEST_F(MySqlReportesPrueba, ProyectosConResidentesYBanco) {
    auto t = generar(TipoReporte::Proyectos);
    ASSERT_EQ(t.filas.size(), 2u);
    EXPECT_EQ(t.filas[0][0], "BP-07");
    EXPECT_EQ(t.filas[0][5], "Sí");
    EXPECT_EQ(t.filas[0][6], "0");
    EXPECT_EQ(t.filas[1][4], "Laura Garza");
    EXPECT_EQ(t.filas[1][6], "2");
}

TEST_F(MySqlReportesPrueba, DocumentosConEstadoLegible) {
    auto t = generar(TipoReporte::Documentos);
    ASSERT_EQ(t.filas.size(), 1u);
    EXPECT_EQ(t.filas[0][2], "SOL");
    EXPECT_EQ(t.filas[0][3], "1");
    EXPECT_EQ(t.filas[0][4], "Completado");
}

TEST_F(MySqlReportesPrueba, AvancesConPromedio) {
    auto t = generar(TipoReporte::Avances);
    ASSERT_EQ(t.filas.size(), 2u);
    EXPECT_EQ(t.filas[0][3], "1");
    EXPECT_EQ(t.filas[0][4], "7") << "obligatorios de la semilla 001";
    EXPECT_EQ(t.filas[0][5], "2");
    EXPECT_EQ(t.filas[0][6], "87.5");
    EXPECT_EQ(t.filas[1][6], "") << "sin evaluaciones: vacío";
}

TEST_F(MySqlReportesPrueba, SoloQuienPuedeGenerarReportes) {
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "asesor", "Asesor", Rol::AsesorInterno, true}, "asesor2026")
            .ok);
    EXPECT_EQ(b->reportes->generar(entrar("asesor", "asesor2026"), TipoReporte::Alumnos, "").codigo,
              codigo::kNoAutorizado);
}
