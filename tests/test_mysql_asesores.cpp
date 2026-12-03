// MySqlAsesores contra la base sr_test (RF-05).
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

namespace {

Asesor interno(const char* emp, const char* nombre) {
    return {0, emp, nombre, TipoAsesor::Interno, "Sistemas y Computación", "", ""};
}
Asesor externo(const char* nombre, const char* empresa) {
    return {0, "", nombre, TipoAsesor::Externo, empresa, "", ""};
}

}  // namespace

TEST_F(MySqlPrueba, AsesoresAltaConsultaYCambio) {
    Sesion a = admin();
    auto id = b->asesores->guardar(a, interno("1042", "Mtra. Laura Garza Treviño"));
    ASSERT_TRUE(id.ok) << id.mensaje;
    auto r = b->asesores->obtener(a, id.valor);
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.valor.tipo, TipoAsesor::Interno);
    EXPECT_EQ(r.valor.numEmpleado, "1042");

    Asesor cambio = r.valor;
    cambio.correo = "laura.garza@reynosa.tecnm.mx";
    ASSERT_TRUE(b->asesores->guardar(a, cambio).ok);
    ASSERT_TRUE(b->asesores->guardar(a, cambio).ok) << "guardar sin cambios no es error";
    EXPECT_EQ(b->asesores->obtener(a, id.valor).valor.correo, cambio.correo);

    cambio.id = 999999;
    EXPECT_EQ(b->asesores->guardar(a, cambio).codigo, codigo::kNoEncontrado);
    EXPECT_EQ(b->asesores->obtener(a, 999999).codigo, codigo::kNoEncontrado);
}

TEST_F(MySqlPrueba, AsesoresExternosSinNumeroDeEmpleado) {
    Sesion a = admin();
    ASSERT_TRUE(
        b->asesores->guardar(a, externo("Ing. Roberto Salinas", "Manufacturas del Norte")).ok);
    ASSERT_TRUE(b->asesores->guardar(a, externo("Lic. Patricia Ramos", "Soluciones del Golfo")).ok)
        << "varios externos sin número de empleado no chocan en el UNIQUE";
    EXPECT_EQ(b->asesores->guardar(a, externo("Sin empresa", "")).codigo, codigo::kDatosInvalidos);
    EXPECT_EQ(b->asesores->guardar(a, interno("", "Sin número")).codigo, codigo::kDatosInvalidos);
}

TEST_F(MySqlPrueba, AsesoresNumeroDeEmpleadoUnico) {
    Sesion a = admin();
    ASSERT_TRUE(b->asesores->guardar(a, interno("1187", "Dr. Jorge Cantú Leal")).ok);
    EXPECT_EQ(b->asesores->guardar(a, interno("1187", "Otro")).codigo, codigo::kDuplicado);
}

TEST_F(MySqlPrueba, AsesoresBuscarPorNombreYEmpresa) {
    Sesion a = admin();
    ASSERT_TRUE(b->asesores->guardar(a, interno("1187", "Dr. Jorge Cantú Leal")).ok);
    ASSERT_TRUE(
        b->asesores->guardar(a, externo("Ing. Roberto Salinas", "Manufacturas del Norte")).ok);
    EXPECT_EQ(b->asesores->buscar(a, {"cantu", 1, 50}).valor.total, 1);
    EXPECT_EQ(b->asesores->buscar(a, {"manufacturas", 1, 50}).valor.total, 1);
    auto todos = b->asesores->buscar(a, {});
    ASSERT_TRUE(todos.ok);
    ASSERT_EQ(todos.valor.total, 2);
    EXPECT_EQ(todos.valor.elementos[0].nombre, "Dr. Jorge Cantú Leal");
}

TEST_F(MySqlPrueba, AsesoresSoloCoordinacionLosEdita) {
    Sesion a = admin();
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "alumno", "Alumno", Rol::Alumno, true}, "alumno2026").ok);
    Sesion al = entrar("alumno", "alumno2026");
    EXPECT_EQ(b->asesores->buscar(al, {}).codigo, codigo::kNoAutorizado);
    EXPECT_EQ(b->asesores->guardar(al, interno("1", "X")).codigo, codigo::kNoAutorizado);
}

TEST_F(MySqlPrueba, AsesorLigadoASuCuenta) {  // contrato v2
    Sesion a = admin();
    auto cuenta =
        b->usuarios->guardar(a, {0, "lgarza", "Laura", Rol::AsesorInterno, true}, "asesor2026");
    auto otra =
        b->usuarios->guardar(a, {0, "rsalinas", "Roberto", Rol::AsesorExterno, true}, "asesor2026");
    ASSERT_TRUE(cuenta.ok && otra.ok);

    Asesor laura = interno("1042", "Mtra. Laura Garza Treviño");
    laura.usuarioId = otra.valor;
    EXPECT_EQ(b->asesores->guardar(a, laura).codigo, codigo::kDatosInvalidos) << "rol externo";
    laura.usuarioId = 999999;
    EXPECT_EQ(b->asesores->guardar(a, laura).codigo, codigo::kNoEncontrado);
    laura.usuarioId = cuenta.valor;
    auto id = b->asesores->guardar(a, laura);
    ASSERT_TRUE(id.ok) << id.mensaje;
    EXPECT_EQ(b->asesores->obtener(a, id.valor).valor.usuarioId, cuenta.valor);
    EXPECT_EQ(entrar("lgarza", "asesor2026").asesorId, id.valor);
    EXPECT_EQ(admin().asesorId, 0);

    Asesor otro = interno("1187", "Dr. Jorge Cantú Leal");
    otro.usuarioId = cuenta.valor;
    EXPECT_EQ(b->asesores->guardar(a, otro).codigo, codigo::kDuplicado);

    laura.id = id.valor;
    laura.usuarioId = 0;
    ASSERT_TRUE(b->asesores->guardar(a, laura).ok);
    EXPECT_EQ(entrar("lgarza", "asesor2026").asesorId, 0) << "desligar quita el vínculo";
}
