// Mock* de búsqueda global y reportes (RF-14, RF-17), y armado del backend simulado.
#include <cstdio>

#include "comun/texto.h"
#include "comun/validacion.h"
#include "mock/servicios_mock.h"

namespace sr::mock {

using namespace sr::comun;

namespace {

constexpr size_t kMaxPorTipo = 50;

std::string nombreAsesor(DatosMock& d, int64_t id) {
    Asesor* a = d.asesor(id);
    return a ? a->nombre : "";
}

std::string unDecimal(double v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%.1f", v);
    return buf;
}

}  // namespace

// --- RF-14 -----------------------------------------------------------------

Result<std::vector<ResultadoBusqueda>> MockBusqueda::buscar(const Sesion& s,
                                                            const std::string& texto) {
    using R = ResultadoBusqueda;
    if (s.usuarioId == 0) return sinPermiso<std::vector<R>>();
    const std::string t = recortar(texto);
    if (t.size() < 2)
        return datosInvalidos<std::vector<R>>("Escribe al menos 2 letras para buscar.");

    // Cada tipo de resultado aparece solo si el rol puede verlo (RF-18).
    std::vector<R> r;
    if (permitido(s.rol, Accion::VerAlumnos)) {
        size_t n = 0;
        for (const auto& a : d_->alumnos) {
            if (n < kMaxPorTipo && (contiene(a.matricula, t) || contiene(a.nombre, t))) {
                r.push_back(
                    {R::Tipo::Alumno, a.matricula, a.nombre, a.matricula + " · " + a.carrera});
                ++n;
            }
        }
    }
    if (permitido(s.rol, Accion::VerProyectos)) {
        size_t n = 0;
        for (const auto& p : d_->proyectos) {
            if (n < kMaxPorTipo &&
                (contiene(p.clave, t) || contiene(p.titulo, t) || contiene(p.empresa, t))) {
                r.push_back({R::Tipo::Proyecto, std::to_string(p.id), p.titulo,
                             p.clave + " · " + p.empresa});
                ++n;
            }
        }
    }
    if (permitido(s.rol, Accion::VerAsesores)) {
        size_t n = 0;
        for (const auto& a : d_->asesores) {
            if (n < kMaxPorTipo && (contiene(a.nombre, t) || contiene(a.departamento, t))) {
                r.push_back({R::Tipo::Asesor, std::to_string(a.id), a.nombre,
                             (a.tipo == TipoAsesor::Interno ? "Interno · " : "Externo · ") +
                                 a.departamento});
                ++n;
            }
        }
    }
    if (permitido(s.rol, Accion::VerDocumentos)) {
        size_t n = 0;
        for (const auto& e : d_->entregas) {
            TipoDocumento* tipo = d_->tipo(e.tipoDocumentoId);
            Residencia* res = d_->residencia(e.residenciaId);
            Alumno* al = res ? d_->alumno(res->matricula) : nullptr;
            const std::string alumno = al ? al->nombre : "";
            if (n < kMaxPorTipo &&
                (contiene(e.nombreArchivo, t) || contiene(alumno, t) ||
                 (tipo && (contiene(tipo->clave, t) || contiene(tipo->nombre, t))))) {
                r.push_back({R::Tipo::Documento, std::to_string(e.id),
                             (tipo ? tipo->clave + " · " : "") + e.nombreArchivo,
                             alumno + " · versión " + std::to_string(e.version) + " · " +
                                 nombreEstado(e.estado)});
                ++n;
            }
        }
    }
    return Result<std::vector<R>>::exito(std::move(r));
}

// --- RF-17 -----------------------------------------------------------------

Result<TablaReporte> MockReportes::generar(const Sesion& s, TipoReporte tipo,
                                           const std::string& periodo) {
    if (!permitido(s.rol, Accion::GenerarReportes)) return sinPermiso<TablaReporte>();
    const std::string p = recortar(periodo);
    const std::string sufijo = p.empty() ? "" : " · " + p;
    auto delPeriodo = [&](const std::string& x) { return p.empty() || x == p; };

    TablaReporte t;
    switch (tipo) {
        case TipoReporte::Alumnos:
            t.titulo = "Estudiantes residentes" + sufijo;
            t.columnas = {"Número de control", "Nombre",         "Carrera", "Proyecto",
                          "Asesor interno",    "Asesor externo", "Etapa"};
            for (const auto& r : d_->residencias) {
                if (!delPeriodo(r.periodo)) continue;
                Alumno* a = d_->alumno(r.matricula);
                Proyecto* pr = d_->proyecto(r.proyectoId);
                t.filas.push_back({r.matricula, a ? a->nombre : "", a ? a->carrera : "",
                                   pr ? pr->titulo : "", nombreAsesor(*d_, r.asesorInternoId),
                                   nombreAsesor(*d_, r.asesorExternoId), r.etapaActual});
            }
            break;

        case TipoReporte::Proyectos:
            t.titulo = "Proyectos" + sufijo;
            t.columnas = {"Clave",     "Título", "Empresa",
                          "Carrera",   "Asesor", "Banco de Proyectos",
                          "Residentes"};
            for (const auto& pr : d_->proyectos) {
                if (!delPeriodo(pr.periodo)) continue;
                int residentes = 0;
                for (const auto& r : d_->residencias) residentes += r.proyectoId == pr.id;
                t.filas.push_back({pr.clave, pr.titulo, pr.empresa, pr.carreraRequerida,
                                   nombreAsesor(*d_, pr.asesorId), pr.enBanco ? "Sí" : "No",
                                   std::to_string(residentes)});
            }
            break;

        case TipoReporte::Documentos:
            t.titulo = "Documentos entregados" + sufijo;
            t.columnas = {"Número de control", "Nombre", "Formato",
                          "Versión",           "Estado", "Fecha de entrega"};
            for (const auto& e : d_->entregas) {
                Residencia* r = d_->residencia(e.residenciaId);
                if (!r || !delPeriodo(r->periodo)) continue;
                Alumno* a = d_->alumno(r->matricula);
                TipoDocumento* td = d_->tipo(e.tipoDocumentoId);
                t.filas.push_back({r->matricula, a ? a->nombre : "", td ? td->clave : "",
                                   std::to_string(e.version), nombreEstado(e.estado),
                                   e.fechaEntrega});
            }
            break;

        case TipoReporte::Avances: {
            t.titulo = "Avance por estudiante" + sufijo;
            t.columnas = {
                "Número de control",       "Nombre",       "Etapa",   "Documentos completados",
                "Documentos obligatorios", "Evaluaciones", "Promedio"};
            int obligatorios = 0;
            for (const auto& td : d_->tiposDocumento) obligatorios += td.obligatorio;
            for (const auto& r : d_->residencias) {
                if (!delPeriodo(r.periodo)) continue;
                Alumno* a = d_->alumno(r.matricula);
                int completados = 0;
                for (const auto& td : d_->tiposDocumento) {
                    if (!td.obligatorio) continue;
                    for (const auto& e : d_->entregas) {
                        if (e.residenciaId == r.id && e.tipoDocumentoId == td.id &&
                            e.estado == EstadoDoc::Completado) {
                            ++completados;
                            break;
                        }
                    }
                }
                int evaluaciones = 0;
                double suma = 0;
                for (const auto& ev : d_->evaluaciones) {
                    if (ev.residenciaId == r.id) {
                        ++evaluaciones;
                        suma += ev.calificacion;
                    }
                }
                t.filas.push_back({r.matricula, a ? a->nombre : "", r.etapaActual,
                                   std::to_string(completados), std::to_string(obligatorios),
                                   std::to_string(evaluaciones),
                                   evaluaciones ? unDecimal(suma / evaluaciones) : ""});
            }
            break;
        }
    }
    return Result<TablaReporte>::exito(std::move(t));
}

// --- Fábrica ---------------------------------------------------------------

std::shared_ptr<Backend> crearBackendMock(std::shared_ptr<DatosMock> d) {
    auto b = std::make_shared<Backend>();
    b->auth = std::make_unique<MockAuth>(d);
    b->usuarios = std::make_unique<MockUsuarios>(d);
    b->alumnos = std::make_unique<MockAlumnos>(d);
    b->asesores = std::make_unique<MockAsesores>(d);
    b->proyectos = std::make_unique<MockProyectos>(d);
    b->residencias = std::make_unique<MockResidencias>(d);
    b->documentos = std::make_unique<MockDocumentos>(d);
    b->evaluaciones = std::make_unique<MockEvaluaciones>(d);
    b->busqueda = std::make_unique<MockBusqueda>(d);
    b->reportes = std::make_unique<MockReportes>(d);
    b->panel = std::make_unique<MockPanel>(d);
    return b;
}

}  // namespace sr::mock
