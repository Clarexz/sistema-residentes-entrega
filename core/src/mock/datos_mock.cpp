// Datos de ejemplo del backend simulado. Personas y empresas son ficticias.
#include "mock/datos_mock.h"

#include <algorithm>

#include "comun/sha256.h"

namespace sr::mock {
namespace {

template <class V, class Pred>
auto buscarEn(V& v, Pred p) -> decltype(&v.front()) {
    auto it = std::find_if(v.begin(), v.end(), p);
    return it == v.end() ? nullptr : &*it;
}

constexpr const char* kIndustrial = "Ingeniería Industrial";
constexpr const char* kTic = "Ingeniería en Tecnologías de la Información y Comunicaciones";
constexpr const char* kPeriodo = "AGO-DIC 2026";

}  // namespace

UsuarioMock* DatosMock::usuario(int64_t id) {
    return buscarEn(usuarios, [&](const UsuarioMock& u) { return u.datos.id == id; });
}
Alumno* DatosMock::alumno(const std::string& matricula) {
    return buscarEn(alumnos, [&](const Alumno& a) { return a.matricula == matricula; });
}
Asesor* DatosMock::asesor(int64_t id) {
    return buscarEn(asesores, [&](const Asesor& a) { return a.id == id; });
}
Proyecto* DatosMock::proyecto(int64_t id) {
    return buscarEn(proyectos, [&](const Proyecto& p) { return p.id == id; });
}
Residencia* DatosMock::residencia(int64_t id) {
    return buscarEn(residencias, [&](const Residencia& r) { return r.id == id; });
}
TipoDocumento* DatosMock::tipo(int64_t id) {
    return buscarEn(tiposDocumento, [&](const TipoDocumento& t) { return t.id == id; });
}
EntregaDocumento* DatosMock::entrega(int64_t id) {
    return buscarEn(entregas, [&](const EntregaDocumento& e) { return e.id == id; });
}
int64_t DatosMock::asesorDeUsuario(int64_t usuarioId) const {
    if (usuarioId == 0) return 0;
    for (const auto& a : asesores) {
        if (a.usuarioId == usuarioId) return a.id;
    }
    return 0;
}

std::shared_ptr<DatosMock> crearDatosDeEjemplo() {
    auto d = std::make_shared<DatosMock>();

    // Usuarios: uno por rol. Las contraseñas están documentadas en docs/guia-desarrollo.md.
    d->usuarios = {
        {{1, "admin", "Administrador del sistema", Rol::Administrador, true}, "admin2026"},
        {{2, "coordinacion", "Mtra. Claudia Ríos Medina", Rol::Coordinacion, true}, "coord2026"},
        {{3, "lgarza", "Mtra. Laura Garza Treviño", Rol::AsesorInterno, true}, "asesor2026"},
        {{4, "rsalinas", "Ing. Roberto Salinas Peña", Rol::AsesorExterno, true}, "asesor2026"},
        {{5, "21580123", "Ana Sofía Hernández López", Rol::Alumno, true}, "alumno2026"},
        {{6, "jperez", "Juan Pérez (baja)", Rol::Coordinacion, false}, "inactivo2026"},
    };

    d->alumnos = {
        {"21580123", "Ana Sofía Hernández López", kTic, "l21580123@reynosa.tecnm.mx",
         "899 123 4501"},
        {"21580145", "Luis Ángel Martínez Cruz", kIndustrial, "l21580145@reynosa.tecnm.mx",
         "899 123 4502"},
        {"21580167", "María Fernanda Treviño Garza", kTic, "l21580167@reynosa.tecnm.mx", ""},
        {"21580189", "José Eduardo Ramírez Salazar", kIndustrial, "l21580189@reynosa.tecnm.mx",
         "899 123 4504"},
        {"21580201", "Valeria Muñoz Castillo", kTic, "", ""},
        {"20580334", "Diego Alejandro Guerra Ibarra", kIndustrial, "l20580334@reynosa.tecnm.mx",
         ""},
        {"21580223", "Karla Daniela Peña Reyes", kIndustrial, "l21580223@reynosa.tecnm.mx", ""},
        {"21580245", "Óscar Iván Villarreal Ochoa", kTic, "l21580245@reynosa.tecnm.mx",
         "899 123 4508"},
    };

    d->asesores = {
        {1, "1042", "Mtra. Laura Garza Treviño", TipoAsesor::Interno, "Sistemas y Computación",
         "laura.garza@reynosa.tecnm.mx", "899 921 0001", 3},
        {2, "1187", "Dr. Jorge Cantú Leal", TipoAsesor::Interno, "Ingeniería Industrial",
         "jorge.cantu@reynosa.tecnm.mx", "899 921 0002"},
        {3, "", "Ing. Roberto Salinas Peña", TipoAsesor::Externo,
         "Manufacturas del Norte S.A. de C.V.", "rsalinas@manufacturasnorte.example", "", 4},
        {4, "", "Lic. Patricia Ramos Leal", TipoAsesor::Externo, "Soluciones Digitales del Golfo",
         "pramos@solucionesgolfo.example", "899 450 1122"},
    };

    d->proyectos = {
        {1, "TIC-2026-01", "Sistema de control de inventario con código de barras",
         "Reducir las diferencias de inventario del almacén de refacciones.",
         "Soluciones Digitales del Golfo", kTic, kPeriodo, 1, false},
        {2, "IND-2026-01", "Reducción del tiempo de cambio de modelo con SMED",
         "Bajar el tiempo de cambio de modelo de la línea 3 en un 30 %.",
         "Manufacturas del Norte S.A. de C.V.", kIndustrial, kPeriodo, 2, false},
        {3, "TIC-2026-02", "Tablero de indicadores de producción",
         "Mostrar en tiempo real la eficiencia de cada línea.",
         "Manufacturas del Norte S.A. de C.V.", kTic, kPeriodo, 1, false},
        {4, "BP-2026-07", "Aplicación móvil para reportes de mantenimiento",
         "Registrar fallas de maquinaria desde el piso de producción.",
         "Soluciones Digitales del Golfo", kTic, kPeriodo, 0, true},
        {5, "BP-2026-08", "Balanceo de la línea de ensamble final",
         "Equilibrar las cargas de trabajo entre estaciones.",
         "Manufacturas del Norte S.A. de C.V.", kIndustrial, kPeriodo, 2, true},
    };

    d->residencias = {
        {1, "21580123", 1, 1, 4, kPeriodo, "Desarrollo"},
        {2, "21580145", 2, 2, 3, kPeriodo, "Anteproyecto"},
        {3, "21580167", 3, 1, 0, kPeriodo, "Asignación"},
    };

    // Las fechas con formato (tipoDocumentoId) son límites de entrega; con numeroEvaluacion,
    // cierres de evaluación. Los ids de formato son los de tiposDocumento, más abajo.
    d->fechas = {
        {1, 0, kPeriodo, "Entrega", "2026-08-21", "Entrega de la solicitud (SOL)", 1, 0},
        {6, 0, kPeriodo, "Entrega", "2026-08-21", "Entrega de la carta de presentación (CPR)", 2,
         0},
        {7, 0, kPeriodo, "Entrega", "2026-08-28", "Entrega de la carta de aceptación (CAC)", 3, 0},
        {8, 0, kPeriodo, "Entrega", "2026-09-04", "Entrega del reporte preliminar (F37)", 4, 0},
        {2, 0, kPeriodo, "Evaluación", "2026-10-02", "Primera evaluación", 0, 1},
        {9, 0, kPeriodo, "Entrega", "2026-10-30", "Entrega del formato de seguimiento (EVS)", 5, 0},
        {3, 0, kPeriodo, "Evaluación", "2026-11-06", "Segunda evaluación", 0, 2},
        {4, 0, kPeriodo, "Entrega", "2026-12-04", "Entrega del reporte final (F24)", 6, 3},
        {10, 0, kPeriodo, "Entrega", "2026-12-11", "Entrega de la carta de terminación (CTE)", 7,
         0},
        {5, 1, kPeriodo, "Actividad", "2026-10-16", "Visita del asesor interno a la empresa"},
    };

    // URL de ejemplo: la real de OpenKM se captura en la base (tipo_documento.url_openkm).
    const std::string okm = "https://openkm.example/formatos/";
    d->tiposDocumento = {
        {1, "SOL", "Solicitud de residencia profesional", "Asignación", okm + "SOL", true},
        {2, "CPR", "Carta de presentación", "Asignación", okm + "CPR", true},
        {3, "CAC", "Carta de aceptación de la empresa", "Asignación", okm + "CAC", true},
        {4, "F37", "Reporte preliminar de residencia profesional", "Anteproyecto", okm + "F37",
         true},
        {5, "EVS", "Formato de evaluación y seguimiento", "Desarrollo", okm + "EVS", true},
        {6, "F24", "Reporte de residencia profesional", "Final", okm + "F24", true},
        {7, "CTE", "Carta de terminación", "Final", okm + "CTE", true},
        {8, "ANX", "Anexos (opcional)", "Final", okm + "ANX", false},
    };

    auto entrega = [&](int64_t id, int64_t res, int64_t tipo, int version, const char* archivo,
                       EstadoDoc estado, const char* fecha) {
        const int64_t tamano = 180'000 + id * 37'000;  // tamaños de ejemplo
        d->entregas.push_back(
            {id, res, tipo, version, archivo, comun::sha256(archivo), estado, fecha, 2, tamano});
        // Archivos de ejemplo: no existen en disco (rutaArchivo responde con error).
        d->rutaDeEntrega[id] = "";
    };
    entrega(1, 1, 1, 1, "solicitud_21580123.pdf", EstadoDoc::Completado, "2026-08-12 10:15:00");
    entrega(2, 1, 2, 1, "presentacion_21580123.pdf", EstadoDoc::Completado, "2026-08-12 10:16:00");
    entrega(3, 1, 3, 1, "aceptacion_21580123.pdf", EstadoDoc::Completado, "2026-08-20 09:00:00");
    entrega(4, 1, 4, 1, "F37_21580123.docx", EstadoDoc::ConCorrecciones, "2026-09-03 18:40:00");
    entrega(5, 1, 4, 2, "F37_21580123_v2.docx", EstadoDoc::EnRevision, "2026-09-10 12:05:00");
    entrega(6, 2, 1, 1, "solicitud_21580145.pdf", EstadoDoc::Entregado, "2026-08-14 11:30:00");

    auto cambio = [&](int64_t id, int64_t ent, EstadoDoc de, EstadoDoc a, const char* obs,
                      int64_t usuario, const char* fecha) {
        d->cambios.push_back({id, ent, de, a, obs, usuario, fecha});
    };
    using E = EstadoDoc;
    cambio(1, 1, E::Pendiente, E::Entregado, "Carga de la versión 1", 2, "2026-08-12 10:15:00");
    cambio(2, 1, E::Entregado, E::Completado, "", 2, "2026-08-13 09:00:00");
    cambio(3, 2, E::Pendiente, E::Entregado, "Carga de la versión 1", 2, "2026-08-12 10:16:00");
    cambio(4, 2, E::Entregado, E::Completado, "", 2, "2026-08-13 09:01:00");
    cambio(5, 3, E::Pendiente, E::Entregado, "Carga de la versión 1", 2, "2026-08-20 09:00:00");
    cambio(6, 3, E::Entregado, E::Completado, "", 2, "2026-08-21 08:30:00");
    cambio(7, 4, E::Pendiente, E::Entregado, "Carga de la versión 1", 2, "2026-09-03 18:40:00");
    cambio(8, 4, E::Entregado, E::EnRevision, "", 2, "2026-09-04 10:00:00");
    cambio(9, 4, E::EnRevision, E::ConCorrecciones,
           "Falta el cronograma de actividades y la justificación.", 2, "2026-09-05 13:20:00");
    cambio(10, 5, E::Pendiente, E::Entregado, "Carga de la versión 2", 2, "2026-09-10 12:05:00");
    cambio(11, 5, E::Entregado, E::EnRevision, "", 2, "2026-09-11 09:10:00");
    cambio(12, 6, E::Pendiente, E::Entregado, "Carga de la versión 1", 2, "2026-08-14 11:30:00");

    d->evaluaciones = {
        {1, 1, 1, 1, 92.0, "Buen avance en el análisis de requerimientos.", "2026-10-02"},
        {2, 1, 1, 4, 88.0, "Cumple con el plan de trabajo.", "2026-10-02"},
    };

    return d;
}

}  // namespace sr::mock
