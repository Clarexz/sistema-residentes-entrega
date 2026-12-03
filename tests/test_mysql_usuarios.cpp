// MySqlAuth y MySqlUsuarios contra la base sr_test (RF-01, RF-02).
#include "mysql/contrasena.h"
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

TEST(Contrasena, HashVerificaYUsaSalNueva) {
    auto a = mysql::generarHash("secreta2026", 1000);
    auto b = mysql::generarHash("secreta2026", 1000);
    EXPECT_EQ(a.hash.size(), 64u);
    EXPECT_EQ(a.sal.size(), 32u);
    EXPECT_NE(a.sal, b.sal);
    EXPECT_NE(a.hash, b.hash);
    EXPECT_TRUE(mysql::verificarContrasena("secreta2026", a));
    EXPECT_FALSE(mysql::verificarContrasena("secreta2027", a));
}

TEST(Contrasena, CoincideConLaSemillaDeDesarrollo) {
    // db/semillas/900_desarrollo.sql: admin / admin2026.
    mysql::HashContrasena semilla{
        "d28657cd1fdd98f78dd64a6b582970c04c9c636e74999cd5be03904a10dcfac4",
        "41b2a041d31ff370e9b32265aeef4073", 600000};
    EXPECT_TRUE(mysql::verificarContrasena("admin2026", semilla));
}

TEST(MySqlSinServidor, ErrorDeConexionEsSinConexion) {
    Config c = sr::prueba::configDePrueba();
    c.puerto = 1;  // nadie escucha ahí
    auto r = crearBackend(c);
    EXPECT_FALSE(r.ok);
    EXPECT_EQ(r.codigo, codigo::kSinConexion);
}

TEST_F(MySqlPrueba, LoginDelAdministradorSemilla) {
    Sesion s = admin();
    EXPECT_EQ(s.rol, Rol::Administrador);
    EXPECT_EQ(s.nombre, "Administrador del sistema");
}

TEST_F(MySqlPrueba, LoginIncorrectoNoRevelaSiExisteElUsuario) {
    auto a = b->auth->iniciarSesion("admin", "mala");
    auto c = b->auth->iniciarSesion("nadie", "mala");
    EXPECT_EQ(a.codigo, codigo::kCredenciales);
    EXPECT_EQ(a.mensaje, c.mensaje);
}

TEST_F(MySqlPrueba, AltaCambioYBloqueoDeUsuario) {
    Sesion a = admin();
    Usuario u{0, "coord", "Coordinación de Residencias", Rol::Coordinacion, true};
    EXPECT_EQ(b->usuarios->guardar(a, u, "corta").codigo, codigo::kDatosInvalidos);
    auto alta = b->usuarios->guardar(a, u, "coord2026");
    ASSERT_TRUE(alta.ok) << alta.mensaje;
    EXPECT_EQ(b->usuarios->guardar(a, u, "coord2026").codigo, codigo::kDuplicado);

    Sesion c = entrar("coord", "coord2026");
    EXPECT_EQ(c.rol, Rol::Coordinacion);
    EXPECT_EQ(b->usuarios->buscar(c, {}).codigo, codigo::kNoAutorizado);

    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(b->auth->iniciarSesion("coord", "x").codigo, codigo::kCredenciales);
    }
    EXPECT_EQ(b->auth->iniciarSesion("coord", "x").codigo, codigo::kCuentaBloqueada);
    EXPECT_EQ(b->auth->iniciarSesion("coord", "coord2026").codigo, codigo::kCuentaBloqueada);
    ASSERT_TRUE(b->usuarios->restablecerContrasena(a, alta.valor, "nueva2026").ok);
    EXPECT_TRUE(b->auth->iniciarSesion("coord", "nueva2026").ok);

    u.id = alta.valor;
    u.nombre = "Mtra. Claudia Ríos";
    ASSERT_TRUE(b->usuarios->guardar(a, u, "").ok);
    ASSERT_TRUE(b->usuarios->desactivar(a, u.id).ok);
    EXPECT_FALSE(b->auth->iniciarSesion("coord", "nueva2026").ok);
}

TEST_F(MySqlPrueba, BuscarUsuariosIgnoraAcentosYPagina) {
    Sesion a = admin();
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "rmunoz", "Rocío Muñoz", Rol::Coordinacion, true}, "clave2026")
            .ok);
    auto r = b->usuarios->buscar(a, {"munoz", 1, 50});
    ASSERT_TRUE(r.ok) << r.mensaje;
    ASSERT_EQ(r.valor.total, 1);
    EXPECT_EQ(r.valor.elementos[0].nombre, "Rocío Muñoz");

    auto p = b->usuarios->buscar(a, {"", 2, 1});
    ASSERT_TRUE(p.ok);
    EXPECT_EQ(p.valor.total, 2);
    ASSERT_EQ(p.valor.elementos.size(), 1u);

    auto comodin = b->usuarios->buscar(a, {"%", 1, 50});
    ASSERT_TRUE(comodin.ok);
    EXPECT_EQ(comodin.valor.total, 0) << "% se busca como texto, no como comodín";
}

TEST_F(MySqlPrueba, AdminNoSeQuitaSuAcceso) {
    Sesion a = admin();
    EXPECT_EQ(b->usuarios->desactivar(a, a.usuarioId).codigo, codigo::kDatosInvalidos);
    Usuario yo{a.usuarioId, "admin", "Administrador", Rol::Coordinacion, true};
    EXPECT_EQ(b->usuarios->guardar(a, yo, "").codigo, codigo::kDatosInvalidos);
}

TEST_F(MySqlPrueba, CambiarContrasenaPropia) {
    Sesion a = admin();
    EXPECT_EQ(b->auth->cambiarContrasena(a, "mala", "otra2026x").codigo, codigo::kCredenciales);
    ASSERT_TRUE(b->auth->cambiarContrasena(a, "admin2026", "otra2026x").ok);
    EXPECT_TRUE(b->auth->iniciarSesion("admin", "otra2026x").ok);
}
