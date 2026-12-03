// MySqlEvaluaciones contra la base sr_test (RF-12, RF-16).
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

namespace {

// Residencia con asesor interno y externo, cada uno ligado a su usuario.
class MySqlEvaluacionesPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        a = admin();
        ASSERT_TRUE(
            b->alumnos->guardar(a, {"21580123", "Ana Sofía", "Ingeniería Industrial", "", ""}).ok);
        interno =
            b->asesores
                ->guardar(a, {0, "1042", "Laura Garza", TipoAsesor::Interno, "Sistemas", "", ""})
                .valor;
        externo = b->asesores
                      ->guardar(a, {0, "", "Roberto Salinas", TipoAsesor::Externo, "Manufacturas",
                                    "", ""})
                      .valor;
        otro =
            b->asesores
                ->guardar(a, {0, "1187", "Jorge Cantú", TipoAsesor::Interno, "Industrial", "", ""})
                .valor;
        auto p =
            b->proyectos->guardar(a, {0, "IND-01", "SMED", "", "", "", "AGO-DIC 2026", 0, false})
                .valor;
        residencia =
            b->residencias->guardar(a, {0, "21580123", p, interno, externo, "AGO-DIC 2026", ""})
                .valor;
        ASSERT_GT(residencia, 0);

        ligar("lgarza", Rol::AsesorInterno, interno);
        ligar("rsalinas", Rol::AsesorExterno, externo);
        ligar("jcantu", Rol::AsesorInterno, otro);
    }

    // El contrato v1 todavía no liga asesor y usuario: se hace directo en la base.
    void ligar(const std::string& usuario, Rol rol, int64_t asesorId) {
        auto u = b->usuarios->guardar(a, {0, usuario, usuario, rol, true}, "asesor2026");
        ASSERT_TRUE(u.ok) << u.mensaje;
        mysql::Conexion c(config);
        auto ps = c.preparar("UPDATE asesor SET usuario_id = ? WHERE id = ?");
        ps->setInt64(1, u.valor);
        ps->setInt64(2, asesorId);
        ps->executeUpdate();
    }

    Sesion a;
    int64_t interno = 0, externo = 0, otro = 0, residencia = 0;
};

}  // namespace

TEST_F(MySqlEvaluacionesPrueba, CadaAsesorCalificaASuNombre) {
    Sesion laura = entrar("lgarza", "asesor2026");
    Sesion roberto = entrar("rsalinas", "asesor2026");
    auto e1 =
        b->evaluaciones->registrar(laura, {0, residencia, 1, interno, 92.5, " Buen avance ", ""});
    ASSERT_TRUE(e1.ok) << e1.mensaje;
    ASSERT_TRUE(
        b->evaluaciones->registrar(roberto, {0, residencia, 1, externo, 88, "", "2026-10-02"}).ok);

    auto lista = b->evaluaciones->porResidencia(a, residencia);
    ASSERT_TRUE(lista.ok) << lista.mensaje;
    ASSERT_EQ(lista.valor.size(), 2u);
    EXPECT_DOUBLE_EQ(lista.valor[0].calificacion, 92.5);
    EXPECT_EQ(lista.valor[0].observaciones, "Buen avance");
    EXPECT_EQ(lista.valor[0].fecha.size(), 10u) << "sin fecha se usa la de hoy";
    EXPECT_EQ(lista.valor[1].fecha, "2026-10-02");
}

TEST_F(MySqlEvaluacionesPrueba, NoSeCalificaPorOtroNiDosVeces) {
    Sesion laura = entrar("lgarza", "asesor2026");
    Evaluacion e{0, residencia, 2, interno, 95, "", ""};
    ASSERT_TRUE(b->evaluaciones->registrar(laura, e).ok);
    EXPECT_EQ(b->evaluaciones->registrar(laura, e).codigo, codigo::kDuplicado);

    e.asesorId = externo;  // asignado, pero no es la sesión
    EXPECT_EQ(b->evaluaciones->registrar(laura, e).codigo, codigo::kNoAutorizado);

    Sesion jorge = entrar("jcantu", "asesor2026");
    e.asesorId = otro;  // no asignado a esta residencia
    EXPECT_EQ(b->evaluaciones->registrar(jorge, e).codigo, codigo::kDatosInvalidos);
}

TEST_F(MySqlEvaluacionesPrueba, AdministradorCapturaPorElAsesor) {
    EXPECT_TRUE(b->evaluaciones->registrar(a, {0, residencia, 3, interno, 100, "", ""}).ok);
}

TEST_F(MySqlEvaluacionesPrueba, ValidaDatos) {
    Sesion laura = entrar("lgarza", "asesor2026");
    EXPECT_EQ(b->evaluaciones->registrar(laura, {0, residencia, 4, interno, 90, "", ""}).codigo,
              codigo::kDatosInvalidos);
    EXPECT_EQ(b->evaluaciones->registrar(laura, {0, residencia, 1, interno, 101, "", ""}).codigo,
              codigo::kDatosInvalidos);
    EXPECT_EQ(
        b->evaluaciones->registrar(laura, {0, residencia, 1, interno, 90, "", "2026-13-01"}).codigo,
        codigo::kDatosInvalidos);
    EXPECT_EQ(b->evaluaciones->registrar(laura, {0, 999999, 1, interno, 90, "", ""}).codigo,
              codigo::kNoEncontrado);
    EXPECT_EQ(b->evaluaciones->porResidencia(a, 999999).codigo, codigo::kNoEncontrado);
}

TEST_F(MySqlEvaluacionesPrueba, CoordinacionVePeroNoCalifica) {
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "coord", "Coordinación", Rol::Coordinacion, true}, "coord2026")
            .ok);
    Sesion c = entrar("coord", "coord2026");
    EXPECT_TRUE(b->evaluaciones->porResidencia(c, residencia).ok);
    EXPECT_EQ(b->evaluaciones->registrar(c, {0, residencia, 1, interno, 90, "", ""}).codigo,
              codigo::kNoAutorizado);
}
