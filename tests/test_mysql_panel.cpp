// Seguimiento (residencias->buscar) e Inicio (panel) contra la base sr_test (contrato v2).
// Las fechas se arman alrededor de hoy, porque el servicio usa la fecha del sistema.
#include <filesystem>
#include <fstream>

#include "comun/texto.h"
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;
namespace fs = std::filesystem;

namespace {

constexpr const char* kPeriodo = "AGO-DIC 2026";

// Tres residencias: A con la solicitud por revisar, B con correcciones y C sin nada y con la
// fecha límite de la solicitud vencida ayer. A tiene un asesor interno con cuenta.
class MySqlPanelPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        a = admin();
        hoy = comun::ahora().substr(0, 10);
        for (const char* m : {"21000001", "21000002", "21000003"}) {
            ASSERT_TRUE(
                b->alumnos
                    ->guardar(a, {m, std::string("Alumno ") + m, "Ingeniería Industrial", "", ""})
                    .ok);
        }
        auto p = b->proyectos->guardar(a, {0, "IND-01", "SMED", "", "", "", kPeriodo, 0, false});
        ASSERT_TRUE(p.ok);
        auto cuenta = b->usuarios->guardar(a, {0, "asesor", "Asesor", Rol::AsesorInterno, true},
                                           "asesor2026");
        ASSERT_TRUE(cuenta.ok);
        auto x = b->asesores->guardar(
            a, {0, "1042", "Laura", TipoAsesor::Interno, "Sistemas", "", "", cuenta.valor});
        ASSERT_TRUE(x.ok) << x.mensaje;
        asesor = x.valor;
        resA = b->residencias->guardar(a, {0, "21000001", p.valor, asesor, 0, kPeriodo, ""}).valor;
        resB = b->residencias->guardar(a, {0, "21000002", p.valor, 0, 0, kPeriodo, ""}).valor;
        resC = b->residencias->guardar(a, {0, "21000003", p.valor, 0, 0, kPeriodo, ""}).valor;
        ASSERT_GT(resC, 0);

        int64_t sol = 0, f37 = 0;
        for (const auto& t : b->documentos->tipos(a).valor) {
            if (t.clave == "SOL") sol = t.id;
            if (t.clave == "F37") f37 = t.id;
        }
        ayer = comun::sumarDias(hoy, -1);
        ASSERT_TRUE(
            b->residencias->guardarFecha(a, {0, 0, kPeriodo, "Entrega", ayer, "Solicitud", sol, 0})
                .ok);
        ASSERT_TRUE(b->residencias
                        ->guardarFecha(a, {0, 0, kPeriodo, "Entrega", comun::sumarDias(hoy, 40),
                                           "Reporte preliminar", f37, 0})
                        .ok);
        ASSERT_TRUE(b->residencias
                        ->guardarFecha(a, {0, 0, kPeriodo, "Evaluación", comun::sumarDias(hoy, 3),
                                           "Primera evaluación", 0, 1})
                        .ok);

        origen = fs::temp_directory_path() / "sr_panel_solicitud.pdf";
        std::ofstream(origen, std::ios::binary) << "%PDF-1.4 solicitud";
        const std::string ruta = comun::rutaAUtf8(origen);
        ASSERT_TRUE(b->documentos->subir(a, resA, sol, ruta).ok);
        auto eb = b->documentos->subir(a, resB, sol, ruta);
        ASSERT_TRUE(eb.ok);
        ASSERT_TRUE(b->documentos->cambiarEstado(a, eb.valor.id, EstadoDoc::EnRevision, "").ok);
        ASSERT_TRUE(
            b->documentos->cambiarEstado(a, eb.valor.id, EstadoDoc::ConCorrecciones, "Falta firma")
                .ok);
    }
    void TearDown() override { fs::remove(origen); }

    const ResumenResidencia* fila(const Pagina<ResumenResidencia>& p, const char* matricula) {
        for (const auto& f : p.elementos) {
            if (f.matricula == matricula) return &f;
        }
        return nullptr;
    }

    Sesion a;
    std::string hoy, ayer;
    int64_t asesor = 0, resA = 0, resB = 0, resC = 0;
    fs::path origen;
};

}  // namespace

TEST_F(MySqlPanelPrueba, SeguimientoConEstadoAgregado) {
    auto r = b->residencias->buscar(a, {});
    ASSERT_TRUE(r.ok) << r.mensaje;
    ASSERT_EQ(r.valor.total, 3);
    const auto* fa = fila(r.valor, "21000001");
    const auto* fb = fila(r.valor, "21000002");
    const auto* fc = fila(r.valor, "21000003");
    ASSERT_TRUE(fa && fb && fc);
    EXPECT_EQ(fa->estado, EstadoSeguimiento::PorRevisar);
    EXPECT_EQ(fa->formatoEnEspera, "SOL");
    EXPECT_GT(fa->entregaEnEsperaId, 0);
    EXPECT_EQ(fa->nombre, "Alumno 21000001");
    EXPECT_EQ(fa->asesorInternoId, asesor);
    EXPECT_FALSE(fa->atrasado);
    EXPECT_EQ(fb->estado, EstadoSeguimiento::ConCorrecciones);
    EXPECT_EQ(fc->estado, EstadoSeguimiento::SinEntregar);
    EXPECT_TRUE(fc->atrasado);

    FiltroSeguimiento f;
    f.estado = EstadoSeguimiento::ConCorrecciones;
    auto solo = b->residencias->buscar(a, f);
    ASSERT_EQ(solo.valor.total, 1);
    EXPECT_EQ(solo.valor.elementos[0].matricula, "21000002");
    f = {};
    f.base.porPagina = 2;
    f.base.pagina = 2;
    auto pag = b->residencias->buscar(a, f);
    EXPECT_EQ(pag.valor.total, 3);
    EXPECT_EQ(pag.valor.elementos.size(), 1u);
    f = {};
    f.periodo = "ENE-JUN 2027";
    EXPECT_EQ(b->residencias->buscar(a, f).valor.total, 0);
}

TEST_F(MySqlPanelPrueba, AsesorSoloVeLasSuyas) {
    Sesion s = entrar("asesor", "asesor2026");
    ASSERT_EQ(s.asesorId, asesor);
    auto r = b->residencias->buscar(s, {});
    ASSERT_TRUE(r.ok);
    ASSERT_EQ(r.valor.total, 1);
    EXPECT_EQ(r.valor.elementos[0].matricula, "21000001");
    EXPECT_EQ(b->panel->resumen(s, kPeriodo).valor.activos, 1);
}

TEST_F(MySqlPanelPrueba, ResumenDelPanel) {
    auto p = b->panel->resumen(a, kPeriodo);
    ASSERT_TRUE(p.ok) << p.mensaje;
    EXPECT_EQ(p.valor.activos, 3);
    EXPECT_EQ(p.valor.porRevisar, 1);
    EXPECT_EQ(p.valor.conCorrecciones, 1);
    EXPECT_EQ(p.valor.sinEntregar, 1);
    EXPECT_EQ(p.valor.terminados, 0);
    EXPECT_EQ(p.valor.atrasados, 1);
    EXPECT_EQ(p.valor.evaluacionesProximas, 1) << "solo A tiene asesor y le falta la 1.ª";
    EXPECT_EQ(p.valor.documentosPorRevisar, 1) << "A entregó; la de B regresó con correcciones";

    ASSERT_TRUE(b->evaluaciones->registrar(a, {0, resA, 1, asesor, 90, "", hoy}).ok);
    EXPECT_EQ(b->panel->resumen(a, kPeriodo).valor.evaluacionesProximas, 0);
}

TEST_F(MySqlPanelPrueba, AvancePorMes) {
    auto m = b->panel->avancePorMes(a, kPeriodo);
    ASSERT_TRUE(m.ok) << m.mensaje;
    ASSERT_EQ(m.valor.size(), 2u);
    EXPECT_EQ(m.valor[0].mes, ayer.substr(0, 7));
    EXPECT_FALSE(m.valor[0].futuro);
    EXPECT_EQ(m.valor[0].atrasados, 1);
    EXPECT_EQ(m.valor[0].matriculasAtrasados, std::vector<std::string>{"21000003"});
    EXPECT_EQ(m.valor[0].nombresAtrasados, std::vector<std::string>{"Alumno 21000003"});
    EXPECT_EQ(m.valor[0].porRevisar, 2) << "A y B entregaron, sin completar";
    EXPECT_TRUE(m.valor[1].futuro);
    EXPECT_EQ(b->panel->avancePorMes(a, "").codigo, codigo::kDatosInvalidos);
}

TEST_F(MySqlPanelPrueba, Periodos) {
    ASSERT_TRUE(b->residencias
                    ->guardarFecha(a, {0, 0, "ENE-JUN 2020", "Entrega", "2020-03-01", "Vieja", 0,
                                       0})
                    .ok);
    auto p = b->panel->periodos(a);
    ASSERT_TRUE(p.ok) << p.mensaje;
    EXPECT_EQ(p.valor.lista, (std::vector<std::string>{kPeriodo, "ENE-JUN 2020"}));
    EXPECT_EQ(p.valor.vigente, kPeriodo);

    Sesion s = b->auth->iniciarSesion("asesor", "asesor2026").valor;
    auto pa = b->panel->periodos(s);
    ASSERT_TRUE(pa.ok) << pa.mensaje;
    EXPECT_EQ(pa.valor.lista, std::vector<std::string>{kPeriodo})
        << "un asesor solo ve los periodos de sus residencias";
}
