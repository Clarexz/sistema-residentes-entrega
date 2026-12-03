#include <gtest/gtest.h>

#include "sr/api.h"

TEST(Contrato, ResultExitoNoTraeError) {
    auto r = sr::Result<int64_t>::exito(42);
    EXPECT_TRUE(r.ok);
    EXPECT_EQ(r.valor, 42);
    EXPECT_TRUE(r.codigo.empty());
}

TEST(Contrato, ResultErrorTraeCodigoYMensaje) {
    auto r = sr::Result<sr::Alumno>::error(sr::codigo::kNoEncontrado, "No existe la matrícula.");
    EXPECT_FALSE(r.ok);
    EXPECT_EQ(r.codigo, "no_encontrado");
    EXPECT_EQ(r.mensaje, "No existe la matrícula.");
}

TEST(Contrato, CrearBackendMockTraeTodosLosServicios) {
    sr::Config config;  // modo Mock por omisión
    auto r = sr::crearBackend(config);
    ASSERT_TRUE(r.ok) << r.mensaje;
    ASSERT_NE(r.valor, nullptr);
    const sr::Backend& b = *r.valor;
    EXPECT_TRUE(b.auth && b.usuarios && b.alumnos && b.asesores && b.proyectos && b.residencias &&
                b.documentos && b.evaluaciones && b.busqueda && b.reportes && b.panel);
}
