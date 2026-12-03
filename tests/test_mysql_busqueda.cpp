// MySqlBusqueda contra la base sr_test (RF-14).
#include <filesystem>
#include <fstream>

#include "comun/texto.h"
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;
using T = ResultadoBusqueda::Tipo;

namespace {

int cuantos(const std::vector<ResultadoBusqueda>& r, T tipo) {
    int n = 0;
    for (const auto& x : r) n += x.tipo == tipo;
    return n;
}

}  // namespace

TEST_F(MySqlPrueba, BusquedaEncuentraCadaTipoSinAcentos) {
    Sesion a = admin();
    ASSERT_TRUE(
        b->alumnos->guardar(a, {"21580123", "José Garza Ríos", "Ingeniería Industrial", "", ""})
            .ok);
    auto asesor = b->asesores->guardar(
        a, {0, "1042", "Laura Garza", TipoAsesor::Interno, "Sistemas", "", ""});
    auto p = b->proyectos->guardar(
        a, {0, "IND-01", "Garzas y grúas", "", "Manufacturas", "", "AGO-DIC 2026", 0, false});
    ASSERT_TRUE(asesor.ok && p.ok);
    auto res =
        b->residencias->guardar(a, {0, "21580123", p.valor, asesor.valor, 0, "AGO-DIC 2026", ""});
    ASSERT_TRUE(res.ok);
    auto tipos = b->documentos->tipos(a).valor;
    const auto archivo = std::filesystem::temp_directory_path() / "reporte_final.pdf";
    std::ofstream(archivo) << "%PDF";
    ASSERT_TRUE(b->documentos->subir(a, res.valor, tipos.front().id, comun::rutaAUtf8(archivo)).ok);
    std::filesystem::remove(archivo);

    auto r = b->busqueda->buscar(a, "garza");
    ASSERT_TRUE(r.ok) << r.mensaje;
    EXPECT_EQ(cuantos(r.valor, T::Alumno), 1);
    EXPECT_EQ(cuantos(r.valor, T::Asesor), 1);
    EXPECT_EQ(cuantos(r.valor, T::Proyecto), 1);
    EXPECT_EQ(cuantos(r.valor, T::Documento), 1) << "por el nombre del alumno";

    auto rios = b->busqueda->buscar(a, "rios");
    ASSERT_TRUE(rios.ok);
    ASSERT_EQ(cuantos(rios.valor, T::Alumno), 1);
    EXPECT_EQ(rios.valor[0].id, "21580123");
    EXPECT_EQ(cuantos(b->busqueda->buscar(a, "reporte_final").valor, T::Documento), 1);
}

TEST_F(MySqlPrueba, BusquedaRespetaPermisosYLargoMinimo) {
    Sesion a = admin();
    ASSERT_TRUE(
        b->alumnos->guardar(a, {"21580123", "Ana Garza", "Ingeniería Industrial", "", ""}).ok);
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "alumno", "Alumno", Rol::Alumno, true}, "alumno2026").ok);
    Sesion al = entrar("alumno", "alumno2026");
    auto r = b->busqueda->buscar(al, "garza");
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(cuantos(r.valor, T::Alumno), 0) << "el alumno no ve otros alumnos";
    EXPECT_EQ(b->busqueda->buscar(a, " a ").codigo, codigo::kDatosInvalidos);
    EXPECT_TRUE(b->busqueda->buscar(a, "%_").valor.empty()) << "comodines como texto";
}
