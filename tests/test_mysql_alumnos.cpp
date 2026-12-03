// MySqlAlumnos contra la base sr_test (RF-03).
#include "mysql_prueba.h"

using namespace sr;
using sr::prueba::MySqlPrueba;

namespace {

class MySqlAlumnosPrueba : public MySqlPrueba {
protected:
    void SetUp() override {
        MySqlPrueba::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        a = admin();
        const char* ind = "Ingeniería Industrial";
        const char* tic = "Ingeniería en Tecnologías de la Información y Comunicaciones";
        for (const Alumno& al : {Alumno{"21580123", "Ana Sofía Hernández", tic, "", ""},
                                 Alumno{"21580145", "Luis Ángel Martínez", ind, "", ""},
                                 Alumno{"21580201", "Valeria Muñoz Castillo", tic, "", ""}}) {
            ASSERT_TRUE(b->alumnos->guardar(a, al).ok);
        }
    }
    Sesion a;
};

}  // namespace

TEST_F(MySqlAlumnosPrueba, AltaYConsulta) {
    auto r = b->alumnos->obtener(a, " 21580145 ");
    ASSERT_TRUE(r.ok) << r.mensaje;
    EXPECT_EQ(r.valor.nombre, "Luis Ángel Martínez");
    EXPECT_TRUE(r.valor.correo.empty()) << "correo vacío se guarda como NULL y regresa vacío";
    EXPECT_EQ(b->alumnos->obtener(a, "99999999").codigo, codigo::kNoEncontrado);
}

TEST_F(MySqlAlumnosPrueba, GuardarExistenteActualiza) {
    Alumno al{"21580123", "Ana Sofía Hernández López", "Ingeniería Industrial",
              "l21580123@reynosa.tecnm.mx", "899 123 4501"};
    ASSERT_TRUE(b->alumnos->guardar(a, al).ok);
    auto r = b->alumnos->obtener(a, "21580123");
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.valor.nombre, al.nombre);
    EXPECT_EQ(r.valor.correo, al.correo);
    EXPECT_EQ(b->alumnos->buscar(a, {}).valor.total, 3);
}

TEST_F(MySqlAlumnosPrueba, ValidaComoElMock) {
    Alumno al{"21589999", "Nuevo", "Ingeniería Industrial", "correo-malo", ""};
    EXPECT_EQ(b->alumnos->guardar(a, al).codigo, codigo::kDatosInvalidos);
    al = {"123", "Nuevo", "Ingeniería Industrial", "", ""};
    EXPECT_EQ(b->alumnos->guardar(a, al).codigo, codigo::kDatosInvalidos);
}

TEST_F(MySqlAlumnosPrueba, BuscarSinAcentosPorCarreraYPaginado) {
    auto r = b->alumnos->buscar(a, {"munoz", 1, 50});
    ASSERT_TRUE(r.ok) << r.mensaje;
    ASSERT_EQ(r.valor.total, 1);
    EXPECT_EQ(r.valor.elementos[0].matricula, "21580201");

    EXPECT_EQ(b->alumnos->buscar(a, {"tecnologias", 1, 50}).valor.total, 2);

    auto p = b->alumnos->buscar(a, {"", 2, 2});
    ASSERT_TRUE(p.ok);
    EXPECT_EQ(p.valor.total, 3);
    ASSERT_EQ(p.valor.elementos.size(), 1u);
    EXPECT_EQ(p.valor.elementos[0].nombre, "Valeria Muñoz Castillo") << "ordenado por nombre";
}

TEST_F(MySqlAlumnosPrueba, PermisosPorRol) {
    ASSERT_TRUE(
        b->usuarios->guardar(a, {0, "asesor", "Asesor", Rol::AsesorInterno, true}, "asesor2026")
            .ok);
    Sesion asesor = entrar("asesor", "asesor2026");
    EXPECT_TRUE(b->alumnos->buscar(asesor, {}).ok);
    EXPECT_EQ(b->alumnos->guardar(asesor, {"21580999", "X", "Y", "", ""}).codigo,
              codigo::kNoAutorizado);
}
