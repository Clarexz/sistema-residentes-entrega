// MySqlResidencias contra la base sr_test (RF-05 a RF-07).
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

namespace {

constexpr const char* kPeriodo = "AGO-DIC 2026";

// Alumnos, asesores (interno y externo) y un proyecto para asignar.
class MySqlResidenciasPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        a = admin();
        ASSERT_TRUE(
            b->alumnos->guardar(a, {"21580123", "Ana Sofía", "Ingeniería Industrial", "", ""}).ok);
        ASSERT_TRUE(
            b->alumnos->guardar(a, {"21580145", "Luis Ángel", "Ingeniería Industrial", "", ""}).ok);
        interno =
            b->asesores
                ->guardar(a, {0, "1042", "Laura Garza", TipoAsesor::Interno, "Sistemas", "", ""})
                .valor;
        externo = b->asesores
                      ->guardar(a, {0, "", "Roberto Salinas", TipoAsesor::Externo, "Manufacturas",
                                    "", ""})
                      .valor;
        proyecto =
            b->proyectos->guardar(a, {0, "IND-01", "SMED", "", "", "", kPeriodo, 0, false}).valor;
        ASSERT_GT(interno, 0);
        ASSERT_GT(externo, 0);
        ASSERT_GT(proyecto, 0);
    }
    Sesion a;
    int64_t interno = 0, externo = 0, proyecto = 0;
};

}  // namespace

TEST_F(MySqlResidenciasPrueba, AltaConAsesoresYEtapaInicial) {
    auto id = b->residencias->guardar(a, {0, "21580123", proyecto, interno, externo, kPeriodo, ""});
    ASSERT_TRUE(id.ok) << id.mensaje;
    auto r = b->residencias->obtener(a, id.valor);
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.valor.asesorInternoId, interno);
    EXPECT_EQ(r.valor.asesorExternoId, externo);
    EXPECT_EQ(r.valor.etapaActual, "Asignación");

    auto lista = b->residencias->porAlumno(a, "21580123");
    ASSERT_TRUE(lista.ok);
    EXPECT_EQ(lista.valor.size(), 1u);
    EXPECT_EQ(b->residencias->porAlumno(a, "99999999").codigo, codigo::kNoEncontrado);
}

TEST_F(MySqlResidenciasPrueba, ValidaTipoDeAsesorYExistencias) {
    Residencia r{0, "21580123", proyecto, externo, 0, kPeriodo, ""};
    EXPECT_EQ(b->residencias->guardar(a, r).codigo, codigo::kDatosInvalidos)
        << "externo como interno";
    r = {0, "21580123", proyecto, 0, interno, kPeriodo, ""};
    EXPECT_EQ(b->residencias->guardar(a, r).codigo, codigo::kDatosInvalidos)
        << "interno como externo";
    r = {0, "99999999", proyecto, 0, 0, kPeriodo, ""};
    EXPECT_EQ(b->residencias->guardar(a, r).codigo, codigo::kNoEncontrado);
    r = {0, "21580123", 999999, 0, 0, kPeriodo, ""};
    EXPECT_EQ(b->residencias->guardar(a, r).codigo, codigo::kNoEncontrado);
    r = {0, "21580123", proyecto, 999999, 0, kPeriodo, ""};
    EXPECT_EQ(b->residencias->guardar(a, r).codigo, codigo::kNoEncontrado);
}

TEST_F(MySqlResidenciasPrueba, UnaResidenciaPorPeriodo) {
    Residencia r{0, "21580123", proyecto, interno, 0, kPeriodo, ""};
    ASSERT_TRUE(b->residencias->guardar(a, r).ok);
    EXPECT_EQ(b->residencias->guardar(a, r).codigo, codigo::kDuplicado);
    r.periodo = "ENE-JUN 2027";
    EXPECT_TRUE(b->residencias->guardar(a, r).ok);
}

TEST_F(MySqlResidenciasPrueba, CambioConservaEtapaYCambiarEtapa) {
    auto id = b->residencias->guardar(a, {0, "21580123", proyecto, interno, 0, kPeriodo, ""}).valor;
    ASSERT_TRUE(b->residencias->cambiarEtapa(a, id, "Desarrollo").ok);
    EXPECT_EQ(b->residencias->cambiarEtapa(a, id, "  ").codigo, codigo::kDatosInvalidos);
    EXPECT_EQ(b->residencias->cambiarEtapa(a, 999999, "X").codigo, codigo::kNoEncontrado);

    // Asignar el externo después, sin mandar la etapa: se conserva.
    ASSERT_TRUE(
        b->residencias->guardar(a, {id, "21580123", proyecto, interno, externo, kPeriodo, ""}).ok);
    auto r = b->residencias->obtener(a, id).valor;
    EXPECT_EQ(r.asesorExternoId, externo);
    EXPECT_EQ(r.etapaActual, "Desarrollo");

    // Quitar asesores (0 = sin asignar).
    ASSERT_TRUE(b->residencias->guardar(a, {id, "21580123", proyecto, 0, 0, kPeriodo, ""}).ok);
    EXPECT_EQ(b->residencias->obtener(a, id).valor.asesorInternoId, 0);
}

TEST_F(MySqlResidenciasPrueba, FechasGeneralesYPropias) {
    auto res =
        b->residencias->guardar(a, {0, "21580123", proyecto, interno, 0, kPeriodo, ""}).valor;
    ASSERT_TRUE(
        b->residencias
            ->guardarFecha(a, {0, 0, kPeriodo, "Evaluación", "2026-10-02", "Primera evaluación"})
            .ok);
    ASSERT_TRUE(
        b->residencias
            ->guardarFecha(a, {0, 0, kPeriodo, "Entrega", "2026-09-04", "Reporte preliminar"})
            .ok);
    ASSERT_TRUE(
        b->residencias
            ->guardarFecha(a, {0, 0, "ENE-JUN 2027", "Entrega", "2027-02-01", "Otro periodo"})
            .ok);
    auto propia = b->residencias->guardarFecha(
        a, {0, res, "", "Actividad", "2026-10-16", "Visita a la empresa"});
    ASSERT_TRUE(propia.ok) << propia.mensaje;

    auto generales = b->residencias->fechas(a, 0, kPeriodo);
    ASSERT_TRUE(generales.ok) << generales.mensaje;
    ASSERT_EQ(generales.valor.size(), 2u);
    EXPECT_EQ(generales.valor[0].fecha, "2026-09-04") << "ordenadas por fecha";

    auto deResidencia = b->residencias->fechas(a, res, "");
    ASSERT_TRUE(deResidencia.ok);
    ASSERT_EQ(deResidencia.valor.size(), 3u);
    EXPECT_EQ(deResidencia.valor[2].periodo, kPeriodo) << "toma el periodo de la residencia";
    EXPECT_EQ(deResidencia.valor[2].residenciaId, res);

    EXPECT_EQ(b->residencias->fechas(a, 0, "").valor.size(), 3u)
        << "sin periodo: todas las generales";
}

TEST_F(MySqlResidenciasPrueba, FechasValidanYSeEditan) {
    EXPECT_EQ(
        b->residencias->guardarFecha(a, {0, 0, kPeriodo, "Entrega", "2026-02-30", "X"}).codigo,
        codigo::kDatosInvalidos);
    EXPECT_EQ(b->residencias->guardarFecha(a, {0, 0, "", "Entrega", "2026-02-01", "X"}).codigo,
              codigo::kDatosInvalidos);
    EXPECT_EQ(b->residencias->guardarFecha(a, {0, 999999, "", "Entrega", "2026-02-01", "X"}).codigo,
              codigo::kNoEncontrado);
    auto id =
        b->residencias->guardarFecha(a, {0, 0, kPeriodo, "Entrega", "2026-09-04", "F37"}).valor;
    ASSERT_TRUE(b->residencias
                    ->guardarFecha(a, {id, 0, kPeriodo, "Entrega", "2026-09-11", "F37 (prórroga)"})
                    .ok);
    auto f = b->residencias->fechas(a, 0, kPeriodo).valor;
    ASSERT_EQ(f.size(), 1u);
    EXPECT_EQ(f[0].fecha, "2026-09-11");
}

TEST_F(MySqlResidenciasPrueba, PermisosPorRol) {
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "asesor", "Asesor", Rol::AsesorInterno, true}, "asesor2026")
            .ok);
    Sesion asesor = entrar("asesor", "asesor2026");
    EXPECT_TRUE(b->residencias->porAlumno(asesor, "21580123").ok);
    EXPECT_EQ(b->residencias->guardar(asesor, {0, "21580123", proyecto, 0, 0, kPeriodo, ""}).codigo,
              codigo::kNoAutorizado);
    EXPECT_EQ(
        b->residencias->guardarFecha(asesor, {0, 0, kPeriodo, "Entrega", "2026-09-04", "X"}).codigo,
        codigo::kNoAutorizado);
    EXPECT_TRUE(b->residencias->fechas(asesor, 0, kPeriodo).ok) << "las fechas las ve cualquiera";
}

TEST_F(MySqlPrueba, FechaLigadaAFormatoYEvaluacion) {  // contrato v2
    Sesion a = admin();
    int64_t f24 = 0;
    for (const auto& t : b->documentos->tipos(a).valor) {
        if (t.clave == "F24") f24 = t.id;
    }
    ASSERT_GT(f24, 0);
    FechaActividad f{0, 0, kPeriodo, "Entrega", "2026-12-04", "Reporte final", f24, 3};
    auto id = b->residencias->guardarFecha(a, f);
    ASSERT_TRUE(id.ok) << id.mensaje;
    auto lista = b->residencias->fechas(a, 0, kPeriodo).valor;
    ASSERT_EQ(lista.size(), 1u);
    EXPECT_EQ(lista[0].tipoDocumentoId, f24);
    EXPECT_EQ(lista[0].numeroEvaluacion, 3);

    f.id = id.valor;
    f.tipoDocumentoId = 0;
    f.numeroEvaluacion = 0;
    ASSERT_TRUE(b->residencias->guardarFecha(a, f).ok);
    EXPECT_EQ(b->residencias->fechas(a, 0, kPeriodo).valor[0].tipoDocumentoId, 0);

    f.tipoDocumentoId = 999999;
    EXPECT_EQ(b->residencias->guardarFecha(a, f).codigo, codigo::kNoEncontrado);
    f.tipoDocumentoId = 0;
    f.numeroEvaluacion = 4;
    EXPECT_EQ(b->residencias->guardarFecha(a, f).codigo, codigo::kDatosInvalidos);
}
