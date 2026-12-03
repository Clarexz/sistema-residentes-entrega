// Pruebas del backend simulado: que se comporte como se espera del backend real,
// para que la interfaz no tenga sorpresas al cambiar a modo=mysql.
#include <algorithm>
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "sr/api.h"

using namespace sr;

namespace {

class MockTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto r = crearBackend(Config{});
        ASSERT_TRUE(r.ok) << r.mensaje;
        b = r.valor;
    }

    Sesion entrar(const std::string& usuario, const std::string& contrasena) {
        auto r = b->auth->iniciarSesion(usuario, contrasena);
        EXPECT_TRUE(r.ok) << r.mensaje;
        return r.valor;
    }
    Sesion admin() { return entrar("admin", "admin2026"); }
    Sesion coordinacion() { return entrar("coordinacion", "coord2026"); }

    std::shared_ptr<Backend> b;
};

}  // namespace

TEST_F(MockTest, LoginCorrectoRegresaSesionConRol) {
    Sesion s = admin();
    EXPECT_EQ(s.rol, Rol::Administrador);
    EXPECT_GT(s.usuarioId, 0);
}

TEST_F(MockTest, LoginIncorrectoNoRevelaSiExisteElUsuario) {
    auto a = b->auth->iniciarSesion("admin", "mala");
    auto c = b->auth->iniciarSesion("nadie", "mala");
    EXPECT_EQ(a.codigo, codigo::kCredenciales);
    EXPECT_EQ(a.mensaje, c.mensaje);
}

TEST_F(MockTest, CuentaSeBloqueaTrasCincoIntentosYElAdminLaDesbloquea) {
    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(b->auth->iniciarSesion("coordinacion", "x").codigo, codigo::kCredenciales);
    }
    EXPECT_EQ(b->auth->iniciarSesion("coordinacion", "x").codigo, codigo::kCuentaBloqueada);
    EXPECT_EQ(b->auth->iniciarSesion("coordinacion", "coord2026").codigo, codigo::kCuentaBloqueada);

    Sesion a = admin();
    ASSERT_TRUE(b->usuarios->restablecerContrasena(a, 2, "nueva2026").ok);
    EXPECT_TRUE(b->auth->iniciarSesion("coordinacion", "nueva2026").ok);
}

TEST_F(MockTest, CuentaDesactivadaNoEntra) {
    EXPECT_FALSE(b->auth->iniciarSesion("jperez", "inactivo2026").ok);
}

TEST_F(MockTest, SoloElAdministradorVeUsuarios) {
    EXPECT_EQ(b->usuarios->buscar(coordinacion(), {}).codigo, codigo::kNoAutorizado);
    auto r = b->usuarios->buscar(admin(), {});
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.valor.total, 6);
}

TEST_F(MockTest, AltaDeUsuarioPideContrasenaYNoRepiteNombre) {
    Sesion a = admin();
    Usuario u{0, "nuevo", "Usuario Nuevo", Rol::Coordinacion, true};
    EXPECT_EQ(b->usuarios->guardar(a, u, "corta").codigo, codigo::kDatosInvalidos);
    auto r = b->usuarios->guardar(a, u, "larga2026");
    ASSERT_TRUE(r.ok);
    EXPECT_TRUE(b->auth->iniciarSesion("nuevo", "larga2026").ok);
    EXPECT_EQ(b->usuarios->guardar(a, u, "larga2026").codigo, codigo::kDuplicado);
}

TEST_F(MockTest, AdminNoSePuedeDesactivarASiMismo) {
    Sesion a = admin();
    EXPECT_EQ(b->usuarios->desactivar(a, a.usuarioId).codigo, codigo::kDatosInvalidos);
}

TEST_F(MockTest, BuscarAlumnosSinAcentosYPaginado) {
    Sesion c = coordinacion();
    auto r = b->alumnos->buscar(c, {"munoz", 1, 50});
    ASSERT_TRUE(r.ok);
    ASSERT_EQ(r.valor.elementos.size(), 1u);
    EXPECT_EQ(r.valor.elementos[0].matricula, "21580201");

    auto p = b->alumnos->buscar(c, {"", 2, 3});
    ASSERT_TRUE(p.ok);
    EXPECT_EQ(p.valor.total, 8);
    EXPECT_EQ(p.valor.elementos.size(), 3u);
}

TEST_F(MockTest, GuardarAlumnoValidaYActualiza) {
    Sesion c = coordinacion();
    Alumno a{"21589999", "Nuevo Residente", "Ingeniería Industrial", "correo-malo", ""};
    EXPECT_EQ(b->alumnos->guardar(c, a).codigo, codigo::kDatosInvalidos);
    a.correo = "l21589999@reynosa.tecnm.mx";
    ASSERT_TRUE(b->alumnos->guardar(c, a).ok);
    a.telefono = "899 000 0000";
    ASSERT_TRUE(b->alumnos->guardar(c, a).ok);
    EXPECT_EQ(b->alumnos->obtener(c, "21589999").valor.telefono, "899 000 0000");
}

TEST_F(MockTest, AsesorNoEditaAlumnos) {
    Sesion asesor = entrar("lgarza", "asesor2026");
    Alumno a{"21589999", "X", "Ingeniería Industrial", "", ""};
    EXPECT_EQ(b->alumnos->guardar(asesor, a).codigo, codigo::kNoAutorizado);
}

TEST_F(MockTest, BancoDeProyectosFiltraPropuestas) {
    auto r = b->proyectos->buscar(coordinacion(), {}, true);
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.valor.total, 2);
    for (const auto& p : r.valor.elementos) EXPECT_TRUE(p.enBanco);
}

TEST_F(MockTest, ResidenciaValidaTipoDeAsesorYPeriodoUnico) {
    Sesion c = coordinacion();
    Residencia r{0, "21580189", 2, 3 /*externo como interno*/, 0, "AGO-DIC 2026", ""};
    EXPECT_EQ(b->residencias->guardar(c, r).codigo, codigo::kDatosInvalidos);
    r.asesorInternoId = 2;
    auto alta = b->residencias->guardar(c, r);
    ASSERT_TRUE(alta.ok) << alta.mensaje;
    EXPECT_EQ(b->residencias->obtener(c, alta.valor).valor.etapaActual, "Asignación");
    r.id = 0;
    EXPECT_EQ(b->residencias->guardar(c, r).codigo, codigo::kDuplicado);
}

TEST_F(MockTest, FechasDeResidenciaIncluyenLasGenerales) {
    auto r = b->residencias->fechas(coordinacion(), 1, "");
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.valor.size(), 10u) << "9 generales del periodo y 1 propia";
    for (size_t i = 1; i < r.valor.size(); ++i) EXPECT_LE(r.valor[i - 1].fecha, r.valor[i].fecha);
}

TEST_F(MockTest, DocumentoRecorreSusEstadosConHistorial) {
    Sesion c = coordinacion();
    auto archivo = std::filesystem::temp_directory_path() / "sr_prueba_F24.pdf";
    { std::ofstream(archivo, std::ios::binary) << "%PDF-1.4 reporte final"; }
    const std::string ruta = archivo.string();

    auto pend = b->documentos->pendientes(c, 1);
    ASSERT_TRUE(pend.ok);
    const size_t pendientesAntes = pend.valor.size();

    auto v1 = b->documentos->subir(c, 1, 6, ruta);
    ASSERT_TRUE(v1.ok) << v1.mensaje;
    EXPECT_EQ(v1.valor.version, 1);
    EXPECT_EQ(v1.valor.estado, EstadoDoc::Entregado);
    EXPECT_EQ(v1.valor.sha256.size(), 64u);
    EXPECT_EQ(b->documentos->pendientes(c, 1).valor.size(), pendientesAntes - 1);

    ASSERT_TRUE(b->documentos->cambiarEstado(c, v1.valor.id, EstadoDoc::EnRevision, "").ok);
    EXPECT_FALSE(b->documentos->cambiarEstado(c, v1.valor.id, EstadoDoc::ConCorrecciones, "").ok);
    ASSERT_TRUE(
        b->documentos
            ->cambiarEstado(c, v1.valor.id, EstadoDoc::ConCorrecciones, "Faltan conclusiones")
            .ok);

    auto v2 = b->documentos->subir(c, 1, 6, ruta);
    ASSERT_TRUE(v2.ok);
    EXPECT_EQ(v2.valor.version, 2);
    EXPECT_FALSE(b->documentos->cambiarEstado(c, v1.valor.id, EstadoDoc::EnRevision, "").ok)
        << "una versión vieja no cambia de estado";
    ASSERT_TRUE(b->documentos->cambiarEstado(c, v2.valor.id, EstadoDoc::Completado, "").ok);
    EXPECT_EQ(b->documentos->subir(c, 1, 6, ruta).codigo, codigo::kDatosInvalidos);

    EXPECT_EQ(b->documentos->historial(c, v1.valor.id).valor.size(), 3u);
    EXPECT_EQ(b->documentos->versiones(c, 1, 6).valor.front().version, 2);
    EXPECT_EQ(b->documentos->rutaArchivo(c, v2.valor.id).valor, ruta);
    std::filesystem::remove(archivo);
}

TEST_F(MockTest, SubirArchivoInexistenteEsErrorDeArchivo) {
    auto r = b->documentos->subir(coordinacion(), 1, 6, "/no/existe.pdf");
    EXPECT_EQ(r.codigo, codigo::kArchivo);
}

TEST_F(MockTest, AlumnoNoRevisaDocumentos) {
    Sesion al = entrar("21580123", "alumno2026");
    EXPECT_EQ(b->documentos->cambiarEstado(al, 5, EstadoDoc::Completado, "").codigo,
              codigo::kNoAutorizado);
}

TEST_F(MockTest, SoloElAsesorAsignadoCalifica) {
    Sesion interno = entrar("lgarza", "asesor2026");  // asesor 1, asignado a la residencia 1
    Evaluacion e{0, 1, 2, 1, 95.0, "", ""};
    auto r = b->evaluaciones->registrar(interno, e);
    ASSERT_TRUE(r.ok) << r.mensaje;
    EXPECT_EQ(b->evaluaciones->registrar(interno, e).codigo, codigo::kDuplicado);

    e.asesorId = 4;  // el externo de la residencia 1, pero no es esta sesión
    e.numero = 3;
    EXPECT_EQ(b->evaluaciones->registrar(interno, e).codigo, codigo::kNoAutorizado);

    Sesion externo = entrar("rsalinas", "asesor2026");  // asesor 3, no asignado a la 1
    e.asesorId = 3;
    EXPECT_EQ(b->evaluaciones->registrar(externo, e).codigo, codigo::kDatosInvalidos);

    e.asesorId = 1;
    e.calificacion = 120;
    EXPECT_EQ(b->evaluaciones->registrar(interno, e).codigo, codigo::kDatosInvalidos);
}

TEST_F(MockTest, BusquedaRespetaPermisos) {
    auto todo = b->busqueda->buscar(coordinacion(), "garza");
    ASSERT_TRUE(todo.ok);
    bool hayAlumno = false;
    for (const auto& r : todo.valor) hayAlumno |= r.tipo == ResultadoBusqueda::Tipo::Alumno;
    EXPECT_TRUE(hayAlumno);

    auto alumno = b->busqueda->buscar(entrar("21580123", "alumno2026"), "garza");
    ASSERT_TRUE(alumno.ok);
    for (const auto& r : alumno.valor) EXPECT_NE(r.tipo, ResultadoBusqueda::Tipo::Alumno);

    EXPECT_EQ(b->busqueda->buscar(coordinacion(), "a").codigo, codigo::kDatosInvalidos);
}

TEST_F(MockTest, ReportesTienenUnaColumnaPorDato) {
    Sesion c = coordinacion();
    for (TipoReporte t : {TipoReporte::Alumnos, TipoReporte::Proyectos, TipoReporte::Documentos,
                          TipoReporte::Avances}) {
        auto r = b->reportes->generar(c, t, "AGO-DIC 2026");
        ASSERT_TRUE(r.ok);
        EXPECT_FALSE(r.valor.filas.empty());
        for (const auto& fila : r.valor.filas) EXPECT_EQ(fila.size(), r.valor.columnas.size());
    }
    EXPECT_EQ(b->reportes->generar(entrar("lgarza", "asesor2026"), TipoReporte::Alumnos, "").codigo,
              codigo::kNoAutorizado);
}

// --- Contrato v2 -----------------------------------------------------------

TEST_F(MockTest, AsesorEntraConSuAsesorLigado) {
    EXPECT_EQ(entrar("lgarza", "asesor2026").asesorId, 1);
    EXPECT_EQ(entrar("rsalinas", "asesor2026").asesorId, 3);
    EXPECT_EQ(coordinacion().asesorId, 0);
    EXPECT_EQ(b->asesores->obtener(admin(), 1).valor.usuarioId, 3);
}

TEST_F(MockTest, LigarCuentaAAsesorValidaRolYDuplicado) {
    Sesion a = admin();
    Asesor jorge = b->asesores->obtener(a, 2).valor;  // interno, sin cuenta
    jorge.usuarioId = 4;                              // rsalinas: asesor externo
    EXPECT_EQ(b->asesores->guardar(a, jorge).codigo, codigo::kDatosInvalidos);
    jorge.usuarioId = 3;  // ya es de Laura Garza
    EXPECT_EQ(b->asesores->guardar(a, jorge).codigo, codigo::kDuplicado);
    jorge.usuarioId = 999;
    EXPECT_EQ(b->asesores->guardar(a, jorge).codigo, codigo::kNoEncontrado);
    jorge.id = 999;
    jorge.usuarioId = 0;
    EXPECT_EQ(b->asesores->guardar(a, jorge).codigo, codigo::kNoEncontrado);
}

TEST_F(MockTest, SeguimientoListaConEstadoAgregado) {
    auto r = b->residencias->buscar(coordinacion(), {});
    ASSERT_TRUE(r.ok) << r.mensaje;
    ASSERT_EQ(r.valor.total, 3);
    for (const auto& f : r.valor.elementos) {
        if (f.matricula == "21580123") {
            EXPECT_EQ(f.estado, EstadoSeguimiento::PorRevisar);
            EXPECT_EQ(f.formatoEnEspera, "F37");
            EXPECT_EQ(f.entregaEnEsperaId, 5);
        }
        if (f.matricula == "21580167") {
            EXPECT_EQ(f.estado, EstadoSeguimiento::SinEntregar);
            EXPECT_EQ(f.nombre, "María Fernanda Treviño Garza");
        }
    }
    FiltroSeguimiento f;
    f.estado = EstadoSeguimiento::SinEntregar;
    EXPECT_EQ(b->residencias->buscar(coordinacion(), f).valor.total, 1);
    f = {};
    f.base.texto = "martinez";
    EXPECT_EQ(b->residencias->buscar(coordinacion(), f).valor.total, 1) << "sin acentos";
}

TEST_F(MockTest, SeguimientoDeUnAsesorSoloTraeLasSuyas) {
    auto r = b->residencias->buscar(entrar("rsalinas", "asesor2026"), {});
    ASSERT_TRUE(r.ok);
    ASSERT_EQ(r.valor.total, 1);
    EXPECT_EQ(r.valor.elementos[0].matricula, "21580145");
    auto alumno = b->residencias->buscar(entrar("21580123", "alumno2026"), {});
    ASSERT_TRUE(alumno.ok);
    EXPECT_EQ(alumno.valor.total, 1);
}

TEST_F(MockTest, PanelCuentaLoMismoQueLaLista) {
    auto p = b->panel->resumen(coordinacion(), "AGO-DIC 2026");
    ASSERT_TRUE(p.ok) << p.mensaje;
    EXPECT_EQ(
        p.valor.porRevisar + p.valor.conCorrecciones + p.valor.sinEntregar + p.valor.terminados, 3);
    EXPECT_EQ(p.valor.porRevisar, 2);
    EXPECT_EQ(b->panel->resumen(coordinacion(), "ENE-JUN 2020").valor.activos, 0);

    auto meses = b->panel->avancePorMes(coordinacion(), "AGO-DIC 2026");
    ASSERT_TRUE(meses.ok) << meses.mensaje;
    EXPECT_EQ(meses.valor.front().mes, "2026-08");
    EXPECT_EQ(b->panel->avancePorMes(coordinacion(), "").codigo, codigo::kDatosInvalidos);
}

TEST_F(MockTest, PeriodosYDocumentosPorRevisar) {
    auto p = b->panel->periodos(coordinacion());
    ASSERT_TRUE(p.ok) << p.mensaje;
    ASSERT_FALSE(p.valor.lista.empty());
    EXPECT_FALSE(p.valor.vigente.empty());
    EXPECT_NE(std::find(p.valor.lista.begin(), p.valor.lista.end(), "AGO-DIC 2026"),
              p.valor.lista.end());

    auto r = b->panel->resumen(coordinacion(), "AGO-DIC 2026");
    ASSERT_TRUE(r.ok);
    EXPECT_GE(r.valor.documentosPorRevisar, r.valor.porRevisar)
        << "cada residencia por revisar tiene al menos un documento por revisar";
    auto meses = b->panel->avancePorMes(coordinacion(), "AGO-DIC 2026").valor;
    for (const auto& m : meses) {
        EXPECT_EQ(m.matriculasAtrasados.size(), m.nombresAtrasados.size()) << m.mes;
    }
}

TEST_F(MockTest, FechaLigadaAFormatoInexistenteNoSeGuarda) {
    FechaActividad f{0, 0, "AGO-DIC 2026", "Entrega", "2026-12-01", "Prueba", 999, 0};
    EXPECT_EQ(b->residencias->guardarFecha(coordinacion(), f).codigo, codigo::kNoEncontrado);
    f.tipoDocumentoId = 0;
    f.numeroEvaluacion = 4;
    EXPECT_EQ(b->residencias->guardarFecha(coordinacion(), f).codigo, codigo::kDatosInvalidos);
    f.numeroEvaluacion = 1;
    EXPECT_TRUE(b->residencias->guardarFecha(coordinacion(), f).ok);
}
