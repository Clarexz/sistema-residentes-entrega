#include <gtest/gtest.h>

#include "sr/api.h"

using sr::Accion;
using sr::Rol;
using sr::permitido;

TEST(Permisos, AdministradorPuedeTodo) {
    EXPECT_TRUE(permitido(Rol::Administrador, Accion::AdministrarUsuarios));
    EXPECT_TRUE(permitido(Rol::Administrador, Accion::GenerarReportes));
}

TEST(Permisos, SoloElAdministradorAdministraUsuarios) {
    for (Rol rol : {Rol::Coordinacion, Rol::AsesorInterno, Rol::AsesorExterno, Rol::Alumno}) {
        EXPECT_FALSE(permitido(rol, Accion::AdministrarUsuarios));
    }
}

TEST(Permisos, CoordinacionRevisaPeroNoCalifica) {
    EXPECT_TRUE(permitido(Rol::Coordinacion, Accion::RevisarDocumentos));
    EXPECT_TRUE(permitido(Rol::Coordinacion, Accion::SubirDocumentos));
    EXPECT_FALSE(permitido(Rol::Coordinacion, Accion::CalificarEvaluaciones));
}

TEST(Permisos, AsesoresCalificanPeroNoEditanAlumnos) {
    for (Rol rol : {Rol::AsesorInterno, Rol::AsesorExterno}) {
        EXPECT_TRUE(permitido(rol, Accion::CalificarEvaluaciones));
        EXPECT_FALSE(permitido(rol, Accion::EditarAlumnos));
    }
}

TEST(Permisos, AlumnoSubeDocumentosPeroNoLosRevisa) {
    EXPECT_TRUE(permitido(Rol::Alumno, Accion::SubirDocumentos));
    EXPECT_FALSE(permitido(Rol::Alumno, Accion::RevisarDocumentos));
    EXPECT_FALSE(permitido(Rol::Alumno, Accion::VerAlumnos));
}
