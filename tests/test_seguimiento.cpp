// Estado agregado, panel y avance por mes (contrato v2), con fechas fijas.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "comun/seguimiento.h"
#include "comun/texto.h"
#include "sr/api.h"

using namespace sr;
using namespace sr::comun;

namespace {

const std::vector<TipoDocumento> kTipos = {
    {1, "SOL", "Solicitud", "Asignación", "", true},
    {2, "F37", "Reporte preliminar", "Anteproyecto", "", true},
    {3, "ANX", "Anexos", "Final", "", false},
};

EntregaDocumento entrega(int64_t id, int64_t tipo, EstadoDoc estado, const char* fecha) {
    EntregaDocumento e;
    e.id = id;
    e.residenciaId = 1;
    e.tipoDocumentoId = tipo;
    e.version = 1;
    e.estado = estado;
    e.fechaEntrega = fecha;
    return e;
}

FechaActividad limite(int64_t tipo, const char* fecha) {
    FechaActividad f;
    f.periodo = "AGO-DIC 2026";
    f.tipo = "Entrega";
    f.fecha = fecha;
    f.tipoDocumentoId = tipo;
    return f;
}

DatosSeguimiento datos(int64_t id, const char* matricula, std::vector<EntregaDocumento> ultimas,
                       std::vector<FechaActividad> fechas = {}) {
    DatosSeguimiento d;
    d.residencia = {id, matricula, 1, 10, 20, "AGO-DIC 2026", "Desarrollo"};
    d.nombre = std::string("Alumno ") + matricula;
    d.ultimas = std::move(ultimas);
    d.fechas = std::move(fechas);
    return d;
}

}  // namespace

TEST(Fechas, DiasEntreYSumarDias) {
    EXPECT_EQ(diasEntre("2026-11-28", "2026-12-05"), 7);
    EXPECT_EQ(diasEntre("2026-12-05 10:00:00", "2026-11-28"), -7);
    EXPECT_EQ(diasEntre("2024-02-28", "2024-03-01"), 2) << "bisiesto";
    EXPECT_EQ(diasEntre("no", "2026-11-28"), 0);
    EXPECT_EQ(sumarDias("2026-12-28", 7), "2027-01-04");
    EXPECT_EQ(sumarDias("2026-13-01", 1), "");
}

TEST(Seguimiento, EstadoAgregadoSigueElOrdenDelContrato) {
    using E = EstadoDoc;
    using S = EstadoSeguimiento;
    EXPECT_EQ(estadoAgregado(kTipos, {}), S::SinEntregar);
    EXPECT_EQ(estadoAgregado(kTipos, {entrega(1, 1, E::Completado, "")}), S::SinEntregar);
    EXPECT_EQ(estadoAgregado(kTipos, {entrega(1, 1, E::ConCorrecciones, "")}), S::ConCorrecciones);
    EXPECT_EQ(estadoAgregado(kTipos, {entrega(1, 1, E::ConCorrecciones, ""),
                                      entrega(2, 2, E::EnRevision, "")}),
              S::PorRevisar)
        << "lo que espera a la coordinación gana";
    EXPECT_EQ(estadoAgregado(kTipos,
                             {entrega(1, 1, E::Completado, ""), entrega(2, 2, E::Completado, "")}),
              S::Terminado)
        << "el opcional no hace falta";
}

TEST(Seguimiento, ResumenTraeLaEntregaMasAntiguaYSiVaAtrasado) {
    auto d = datos(1, "21580123",
                   {entrega(5, 1, EstadoDoc::EnRevision, "2026-11-20 09:00:00"),
                    entrega(6, 3, EstadoDoc::Entregado, "2026-11-25 09:00:00")},
                   {limite(1, "2026-11-01"), limite(2, "2026-11-27"), limite(3, "2026-12-10")});
    auto r = resumir(d, kTipos, "2026-11-28");
    EXPECT_EQ(r.estado, EstadoSeguimiento::PorRevisar);
    EXPECT_EQ(r.formatoEnEspera, "SOL");
    EXPECT_EQ(r.entregaEnEsperaId, 5);
    EXPECT_EQ(r.diasEsperando, 8);
    EXPECT_TRUE(r.atrasado) << "F37 venció el 27 y no tiene entrega";

    d.fechas = {limite(2, "2026-11-28")};
    EXPECT_FALSE(resumir(d, kTipos, "2026-11-28").atrasado) << "vence hoy: aún no va atrasado";
}

TEST(Seguimiento, FiltroYOrden) {
    std::vector<ResumenResidencia> filas = {
        resumir(datos(1, "21580123", {}), kTipos, "2026-11-28"),
        resumir(datos(2, "21580145", {entrega(1, 1, EstadoDoc::Entregado, "2026-11-18")}), kTipos,
                "2026-11-28"),
        resumir(datos(3, "21580167", {entrega(2, 1, EstadoDoc::Entregado, "2026-11-26")}), kTipos,
                "2026-11-28"),
    };
    ordenarSeguimiento(filas);
    EXPECT_EQ(filas[0].matricula, "21580145");
    EXPECT_EQ(filas[1].matricula, "21580167");
    EXPECT_EQ(filas[2].matricula, "21580123");

    FiltroSeguimiento f;
    EXPECT_TRUE(cumpleFiltro(filas[0], f));
    f.estado = EstadoSeguimiento::SinEntregar;
    EXPECT_FALSE(cumpleFiltro(filas[0], f));
    EXPECT_TRUE(cumpleFiltro(filas[2], f));
    f = {};
    f.base.texto = "0145";
    EXPECT_TRUE(cumpleFiltro(filas[0], f));
    EXPECT_FALSE(cumpleFiltro(filas[1], f));
    f = {};
    f.asesorId = 99;
    EXPECT_FALSE(cumpleFiltro(filas[0], f));
}

TEST(Seguimiento, PuedeVerResidencia) {
    Residencia r{1, "21580123", 1, 10, 20, "AGO-DIC 2026", ""};
    Sesion s;
    s.rol = Rol::Coordinacion;
    EXPECT_TRUE(puedeVerResidencia(s, r));
    s.rol = Rol::AsesorInterno;
    EXPECT_FALSE(puedeVerResidencia(s, r)) << "asesor sin vínculo no ve nada";
    s.asesorId = 20;
    EXPECT_TRUE(puedeVerResidencia(s, r));
    s.asesorId = 30;
    EXPECT_FALSE(puedeVerResidencia(s, r));
    s = {};
    s.rol = Rol::Alumno;
    s.usuario = "21580123";
    EXPECT_TRUE(puedeVerResidencia(s, r));
    s.usuario = "21580145";
    EXPECT_FALSE(puedeVerResidencia(s, r));
}

TEST(Seguimiento, EvaluacionesProximasCuentanPorAsesorQueFalta) {
    FechaActividad cierre;
    cierre.fecha = "2026-12-04";
    cierre.numeroEvaluacion = 3;
    FechaActividad lejana = cierre;
    lejana.fecha = "2026-12-20";
    lejana.numeroEvaluacion = 2;
    std::vector<DatosSeguimiento> ds = {datos(1, "21580123", {}, {cierre, lejana}),
                                        datos(2, "21580145", {}, {cierre})};
    std::vector<Evaluacion> hechas = {{1, 1, 3, 10, 90, "", "2026-11-27"}};
    EXPECT_EQ(evaluacionesProximas(ds, hechas, 0, "2026-11-28"), 3);
    EXPECT_EQ(evaluacionesProximas(ds, hechas, 10, "2026-11-28"), 1);
    EXPECT_EQ(evaluacionesProximas(ds, hechas, 0, "2026-12-05"), 0) << "ya cerró";
}

TEST(Seguimiento, AvancePorMes) {
    auto f = std::vector<FechaActividad>{limite(1, "2026-10-15"), limite(2, "2026-11-30"),
                                         limite(3, "2027-01-10")};
    std::vector<DatosSeguimiento> ds = {
        datos(1, "A", {entrega(1, 1, EstadoDoc::Completado, "")}, f),
        datos(2, "B", {entrega(2, 1, EstadoDoc::EnRevision, "")}, f),
        datos(3, "C", {}, f),
    };
    auto meses = avancePorMes(ds, f, "2026-11-28");
    ASSERT_EQ(meses.size(), 3u);
    EXPECT_EQ(meses[0].mes, "2026-10");
    EXPECT_EQ(meses[0].alCorriente, 1);
    EXPECT_EQ(meses[0].porRevisar, 1);
    EXPECT_EQ(meses[0].atrasados, 1);
    EXPECT_EQ(meses[0].matriculasAtrasados, std::vector<std::string>{"C"});
    EXPECT_EQ(meses[0].nombresAtrasados, std::vector<std::string>{ds[2].nombre});
    EXPECT_FALSE(meses[1].futuro);
    EXPECT_EQ(meses[1].atrasados + meses[1].alCorriente + meses[1].porRevisar, 0)
        << "la fecha del mes en curso aún no pasa";
    EXPECT_TRUE(meses[2].futuro);
}

TEST(Seguimiento, ResumenDelPanel) {
    std::vector<ResumenResidencia> filas(4);
    filas[0].estado = EstadoSeguimiento::PorRevisar;
    filas[1].estado = EstadoSeguimiento::Terminado;
    filas[2].estado = EstadoSeguimiento::SinEntregar;
    filas[2].atrasado = true;
    filas[3].estado = EstadoSeguimiento::ConCorrecciones;
    auto p = resumirPanel(filas, 2);
    EXPECT_EQ(p.activos, 3);
    EXPECT_EQ(p.porRevisar, 1);
    EXPECT_EQ(p.terminados, 1);
    EXPECT_EQ(p.sinEntregar, 1);
    EXPECT_EQ(p.conCorrecciones, 1);
    EXPECT_EQ(p.atrasados, 1);
    EXPECT_EQ(p.evaluacionesProximas, 2);
}

TEST(Seguimiento, DocumentosPorRevisarCuentaDocumentosNoResidencias) {
    std::vector<DatosSeguimiento> ds = {
        datos(1, "A",
              {entrega(1, 1, EstadoDoc::Entregado, ""), entrega(1, 2, EstadoDoc::EnRevision, ""),
               entrega(1, 3, EstadoDoc::Completado, "")},
              {}),
        datos(2, "B", {entrega(2, 1, EstadoDoc::ConCorrecciones, "")}, {}),
    };
    EXPECT_EQ(documentosPorRevisar(ds), 2);
}

TEST(Seguimiento, PeriodosVigenteYOrden) {
    const std::vector<FechaDePeriodo> fechas = {
        {"ENE-JUN 2026", "2026-02-01"}, {"ENE-JUN 2026", "2026-06-20"},
        {"AGO-DIC 2026", "2026-08-15"}, {"AGO-DIC 2026", "2026-12-10"},
        {"ENE-JUN 2027", "2027-01-20"}, {"OTRO", "2026-09-01"},  // OTRO no lo ve la sesión
    };
    const std::vector<std::string> nombres = {"AGO-DIC 2026", "ENE-JUN 2026", "ENE-JUN 2027",
                                              "SIN FECHAS", "AGO-DIC 2026"};
    auto p = periodosDe(nombres, fechas, "2026-11-28");
    EXPECT_EQ(p.lista, (std::vector<std::string>{"ENE-JUN 2027", "AGO-DIC 2026", "ENE-JUN 2026",
                                                 "SIN FECHAS"}));
    EXPECT_EQ(p.vigente, "AGO-DIC 2026") << "hoy cae entre su primera y su última fecha";
    EXPECT_EQ(periodosDe(nombres, fechas, "2026-07-10").vigente, "AGO-DIC 2026")
        << "entre periodos: el próximo en empezar";
    EXPECT_EQ(periodosDe(nombres, fechas, "2028-01-01").vigente, "ENE-JUN 2027")
        << "después de todos: el que terminó más recientemente";
    EXPECT_EQ(periodosDe({"SIN FECHAS"}, fechas, "2026-11-28").vigente, "SIN FECHAS");
    EXPECT_TRUE(periodosDe({}, fechas, "2026-11-28").lista.empty());
    EXPECT_EQ(periodosDe({}, fechas, "2026-11-28").vigente, "");
}

TEST(Config, CargaElIniDeEjemploYDetectaErrores) {
    const auto ruta = std::filesystem::temp_directory_path() / "sr_config_prueba.ini";
    auto escribir = [&](const std::string& texto) {
        std::ofstream(ruta, std::ios::binary) << texto;
    };
    escribir(
        "\xEF\xBB\xBF; comentario\n[backend]\nmodo = MySQL\n\n[mysql]\nhost=servidor\n"
        "puerto=3307\ncontrasena=a;b=c\n[documentos]\ncarpeta=C:\\Datos\\docs\r\n");
    auto c = cargarConfig(rutaAUtf8(ruta));
    ASSERT_TRUE(c.ok) << c.mensaje;
    EXPECT_EQ(c.valor.modo, Config::Modo::MySql);
    EXPECT_EQ(c.valor.host, "servidor");
    EXPECT_EQ(c.valor.puerto, 3307);
    EXPECT_EQ(c.valor.base, "sistema_residentes") << "lo que falta se queda por omisión";
    EXPECT_EQ(c.valor.contrasena, "a;b=c");
    EXPECT_EQ(c.valor.carpetaDocumentos, "C:\\Datos\\docs");

    escribir("[backend]\nmodo=otro\n");
    EXPECT_EQ(cargarConfig(rutaAUtf8(ruta)).codigo, codigo::kDatosInvalidos);
    escribir("[mysql]\npuerto=70000\n");
    EXPECT_EQ(cargarConfig(rutaAUtf8(ruta)).codigo, codigo::kDatosInvalidos);
    std::filesystem::remove(ruta);
    EXPECT_EQ(cargarConfig(rutaAUtf8(ruta)).codigo, codigo::kArchivo);
}

TEST(Config, ElArchivoDeEjemploDelRepoSeLee) {
#ifdef SR_RAIZ_REPO
    auto c = cargarConfig(std::string(SR_RAIZ_REPO) + "/config.ejemplo.ini");
    ASSERT_TRUE(c.ok) << c.mensaje;
    EXPECT_EQ(c.valor.modo, Config::Modo::Mock);
#else
    GTEST_SKIP() << "sin SR_RAIZ_REPO";
#endif
}
