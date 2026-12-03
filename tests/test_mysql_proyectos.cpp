// MySqlProyectos contra la base sr_test (RF-04, RF-15).
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

namespace {

Proyecto proyecto(const char* clave, const char* titulo, bool banco, int64_t asesor = 0) {
    return {0,
            clave,
            titulo,
            "Objetivo de prueba",
            "Manufacturas del Norte",
            "Ingeniería Industrial",
            "AGO-DIC 2026",
            asesor,
            banco};
}

}  // namespace

TEST_F(MySqlPrueba, ProyectosAltaConsultaYCambio) {
    Sesion a = admin();
    auto asesor = b->asesores->guardar(
        a, {0, "1187", "Dr. Jorge Cantú", TipoAsesor::Interno, "Industrial", "", ""});
    ASSERT_TRUE(asesor.ok);
    auto id = b->proyectos->guardar(
        a, proyecto("IND-2026-01", "SMED en la línea 3", false, asesor.valor));
    ASSERT_TRUE(id.ok) << id.mensaje;

    auto r = b->proyectos->obtener(a, id.valor);
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.valor.asesorId, asesor.valor);
    EXPECT_FALSE(r.valor.enBanco);

    Proyecto cambio = r.valor;
    cambio.asesorId = 0;  // quitar el asesor
    cambio.objetivo = "";
    ASSERT_TRUE(b->proyectos->guardar(a, cambio).ok);
    auto r2 = b->proyectos->obtener(a, id.valor);
    EXPECT_EQ(r2.valor.asesorId, 0);
    EXPECT_TRUE(r2.valor.objetivo.empty());

    EXPECT_EQ(b->proyectos->obtener(a, 999999).codigo, codigo::kNoEncontrado);
}

TEST_F(MySqlPrueba, ProyectosValidanClaveYAsesor) {
    Sesion a = admin();
    ASSERT_TRUE(b->proyectos->guardar(a, proyecto("TIC-01", "Inventario", false)).ok);
    EXPECT_EQ(b->proyectos->guardar(a, proyecto("TIC-01", "Otro", false)).codigo,
              codigo::kDuplicado);
    EXPECT_EQ(b->proyectos->guardar(a, proyecto("TIC-02", "Otro", false, 999999)).codigo,
              codigo::kNoEncontrado);
    EXPECT_EQ(b->proyectos->guardar(a, proyecto("", "Sin clave", false)).codigo,
              codigo::kDatosInvalidos);
}

TEST_F(MySqlPrueba, BancoDeProyectosYBusqueda) {
    Sesion a = admin();
    ASSERT_TRUE(
        b->proyectos->guardar(a, proyecto("BP-07", "Aplicación de mantenimiento", true)).ok);
    ASSERT_TRUE(b->proyectos->guardar(a, proyecto("BP-08", "Balanceo de línea", true)).ok);
    ASSERT_TRUE(b->proyectos->guardar(a, proyecto("IND-01", "Reducción de mermas", false)).ok);

    auto banco = b->proyectos->buscar(a, {}, true);
    ASSERT_TRUE(banco.ok) << banco.mensaje;
    EXPECT_EQ(banco.valor.total, 2);
    for (const auto& p : banco.valor.elementos) EXPECT_TRUE(p.enBanco);

    EXPECT_EQ(b->proyectos->buscar(a, {}, false).valor.total, 3);
    EXPECT_EQ(b->proyectos->buscar(a, {"aplicacion", 1, 50}, false).valor.total, 1);
    EXPECT_EQ(b->proyectos->buscar(a, {"linea", 1, 50}, true).valor.total, 1);
    EXPECT_EQ(b->proyectos->buscar(a, {"ago-dic", 1, 50}, false).valor.total, 3);

    auto p = b->proyectos->buscar(a, {"", 1, 2}, false);
    ASSERT_EQ(p.valor.elementos.size(), 2u);
    EXPECT_EQ(p.valor.elementos[0].clave, "BP-07") << "ordenado por clave";
}

TEST_F(MySqlPrueba, ProyectosSoloCoordinacionLosEdita) {
    Sesion a = admin();
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "alumno", "Alumno", Rol::Alumno, true}, "alumno2026").ok);
    Sesion al = entrar("alumno", "alumno2026");
    EXPECT_TRUE(b->proyectos->buscar(al, {}, true).ok) << "el alumno consulta el Banco";
    EXPECT_EQ(b->proyectos->guardar(al, proyecto("X-1", "X", false)).codigo, codigo::kNoAutorizado);
}
