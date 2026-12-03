// db/demostracion/datos.sql deja MySQL con los mismos datos del mock. Esta prueba lo comprueba
// comparando respuestas de los dos backends: si alguien cambia uno, la prueba avisa.
#include <algorithm>

#include "comun/texto.h"
#include "mysql/instalacion.h"
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

namespace {

class DemostracionPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        mysql::Conexion c(config);
        const auto datos =
            std::filesystem::path(SR_RAIZ_REPO) / "db" / "demostracion" / "datos.sql";
        mysql::aplicarArchivo(c.obtener(), comun::rutaAUtf8(datos));
        mysql::aplicarArchivo(c.obtener(), comun::rutaAUtf8(datos));  // se puede repetir
        auto m = crearBackend(Config{});
        ASSERT_TRUE(m.ok);
        mock = m.valor;
    }
    Sesion entrarEn(Backend& x, const char* usuario, const char* contrasena) {
        auto r = x.auth->iniciarSesion(usuario, contrasena);
        EXPECT_TRUE(r.ok) << usuario << ": " << r.mensaje;
        return r.valor;
    }
    std::shared_ptr<Backend> mock;
};

}  // namespace

TEST_F(DemostracionPrueba, LosMismosUsuariosEntran) {
    for (auto [u, c] : {std::pair{"admin", "admin2026"},
                        {"coordinacion", "coord2026"},
                        {"lgarza", "asesor2026"},
                        {"rsalinas", "asesor2026"},
                        {"21580123", "alumno2026"}}) {
        Sesion sm = entrarEn(*mock, u, c);
        Sesion sb = entrarEn(*b, u, c);
        EXPECT_EQ(sm.rol, sb.rol) << u;
        EXPECT_EQ(sm.asesorId, sb.asesorId) << u;
    }
    EXPECT_EQ(b->auth->iniciarSesion("jperez", "inactivo2026").codigo,
              mock->auth->iniciarSesion("jperez", "inactivo2026").codigo);
}

TEST_F(DemostracionPrueba, SeguimientoYPanelIgualQueElMock) {
    for (auto [u, c] : {std::pair{"coordinacion", "coord2026"},
                        {"lgarza", "asesor2026"},
                        {"rsalinas", "asesor2026"},
                        {"21580123", "alumno2026"}}) {
        Sesion sm = entrarEn(*mock, u, c);
        Sesion sb = entrarEn(*b, u, c);
        auto lm = mock->residencias->buscar(sm, {});
        auto lb = b->residencias->buscar(sb, {});
        ASSERT_TRUE(lm.ok && lb.ok) << u << ": mock=" << lm.mensaje << " mysql=" << lb.mensaje;
        ASSERT_EQ(lm.valor.total, lb.valor.total) << u;
        for (size_t i = 0; i < lm.valor.elementos.size(); ++i) {
            const auto& x = lm.valor.elementos[i];
            const auto& y = lb.valor.elementos[i];
            EXPECT_EQ(x.matricula, y.matricula) << u;
            EXPECT_EQ(x.nombre, y.nombre);
            EXPECT_EQ(x.estado, y.estado) << x.matricula;
            EXPECT_EQ(x.formatoEnEspera, y.formatoEnEspera) << x.matricula;
            EXPECT_EQ(x.diasEsperando, y.diasEsperando) << x.matricula;
            EXPECT_EQ(x.atrasado, y.atrasado) << x.matricula;
        }

        auto pm = mock->panel->resumen(sm, "AGO-DIC 2026").valor;
        auto pb = b->panel->resumen(sb, "AGO-DIC 2026");
        ASSERT_TRUE(pb.ok) << pb.mensaje;
        EXPECT_EQ(pm.activos, pb.valor.activos) << u;
        EXPECT_EQ(pm.porRevisar, pb.valor.porRevisar) << u;
        EXPECT_EQ(pm.conCorrecciones, pb.valor.conCorrecciones) << u;
        EXPECT_EQ(pm.sinEntregar, pb.valor.sinEntregar) << u;
        EXPECT_EQ(pm.atrasados, pb.valor.atrasados) << u;
        EXPECT_EQ(pm.evaluacionesProximas, pb.valor.evaluacionesProximas) << u;
        EXPECT_EQ(pm.documentosPorRevisar, pb.valor.documentosPorRevisar) << u;

        auto perm = mock->panel->periodos(sm).valor;
        auto perb = b->panel->periodos(sb);
        ASSERT_TRUE(perb.ok) << perb.mensaje;
        EXPECT_EQ(perm.lista, perb.valor.lista) << u;
        EXPECT_EQ(perm.vigente, perb.valor.vigente) << u;

        auto am = mock->panel->avancePorMes(sm, "AGO-DIC 2026").valor;
        auto ab = b->panel->avancePorMes(sb, "AGO-DIC 2026").valor;
        ASSERT_EQ(am.size(), ab.size()) << u;
        for (size_t i = 0; i < am.size(); ++i) {
            EXPECT_EQ(am[i].mes, ab[i].mes);
            EXPECT_EQ(am[i].futuro, ab[i].futuro);
            EXPECT_EQ(am[i].alCorriente, ab[i].alCorriente) << am[i].mes;
            EXPECT_EQ(am[i].porRevisar, ab[i].porRevisar) << am[i].mes;
            EXPECT_EQ(am[i].matriculasAtrasados, ab[i].matriculasAtrasados) << am[i].mes;
            EXPECT_EQ(am[i].nombresAtrasados, ab[i].nombresAtrasados) << am[i].mes;
        }
    }
}

TEST_F(DemostracionPrueba, CatalogosYReportesIgualQueElMock) {
    Sesion sm = entrarEn(*mock, "admin", "admin2026");
    Sesion sb = entrarEn(*b, "admin", "admin2026");
    EXPECT_EQ(mock->alumnos->buscar(sm, {}).valor.total, b->alumnos->buscar(sb, {}).valor.total);
    EXPECT_EQ(mock->asesores->buscar(sm, {}).valor.total, b->asesores->buscar(sb, {}).valor.total);
    EXPECT_EQ(mock->proyectos->buscar(sm, {}, true).valor.total,
              b->proyectos->buscar(sb, {}, true).valor.total);
    auto hm = mock->documentos->historial(sm, 4).valor;
    auto hb = b->documentos->historial(sb, 4).valor;
    ASSERT_EQ(hm.size(), hb.size());
    EXPECT_EQ(hm.back().observaciones, hb.back().observaciones);
    for (auto t : {TipoReporte::Alumnos, TipoReporte::Proyectos, TipoReporte::Documentos,
                   TipoReporte::Avances}) {
        auto rm = mock->reportes->generar(sm, t, "AGO-DIC 2026").valor;
        auto rb = b->reportes->generar(sb, t, "AGO-DIC 2026");
        ASSERT_TRUE(rb.ok) << rb.mensaje;
        // Cada backend ordena a su manera; lo que importa es que tengan las mismas filas.
        std::sort(rm.filas.begin(), rm.filas.end());
        std::sort(rb.valor.filas.begin(), rb.valor.filas.end());
        EXPECT_EQ(rm.filas, rb.valor.filas) << rm.titulo;
    }
}
