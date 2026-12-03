// Mock* de residencias, fechas, documentos y evaluaciones (RF-05 a RF-13, RF-16, RF-19).
#include <algorithm>
#include <filesystem>

#include "comun/seguimiento.h"
#include "comun/sha256.h"
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mock/servicios_mock.h"

namespace sr::mock {

using namespace sr::comun;

namespace {

// Las residencias las consulta quien ve alumnos o documentos.
bool puedeVerResidencias(Rol rol) {
    return permitido(rol, Accion::VerAlumnos) || permitido(rol, Accion::VerDocumentos);
}

// Última versión de un formato en una residencia, o nullptr.
EntregaDocumento* ultimaVersion(DatosMock& d, int64_t residenciaId, int64_t tipoId) {
    EntregaDocumento* r = nullptr;
    for (auto& e : d.entregas) {
        if (e.residenciaId == residenciaId && e.tipoDocumentoId == tipoId &&
            (!r || e.version > r->version)) {
            r = &e;
        }
    }
    return r;
}

}  // namespace

// --- RF-05, RF-07 ----------------------------------------------------------

Result<std::vector<Residencia>> MockResidencias::porAlumno(const Sesion& s,
                                                           const std::string& matricula) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<std::vector<Residencia>>();
    const std::string m = recortar(matricula);
    if (!d_->alumno(m)) {
        return noEncontrado<std::vector<Residencia>>(
            "No existe un estudiante con ese número de control.");
    }
    std::vector<Residencia> r;
    for (const auto& res : d_->residencias) {
        if (res.matricula == m) r.push_back(res);
    }
    return Result<std::vector<Residencia>>::exito(std::move(r));
}

Result<Residencia> MockResidencias::obtener(const Sesion& s, int64_t residenciaId) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<Residencia>();
    Residencia* r = d_->residencia(residenciaId);
    if (!r) return noEncontrado<Residencia>("No se encontró la residencia.");
    return Result<Residencia>::exito(*r);
}

Result<int64_t> MockResidencias::guardar(const Sesion& s, const Residencia& entrada) {
    if (!permitido(s.rol, Accion::AsignarAsesores)) return sinPermiso<int64_t>();
    Residencia r = entrada;
    r.matricula = recortar(r.matricula);
    r.periodo = recortar(r.periodo);
    r.etapaActual = recortar(r.etapaActual);
    if (auto m = validarResidencia(r); !m.empty()) return datosInvalidos<int64_t>(m);
    if (!d_->alumno(r.matricula)) return noEncontrado<int64_t>("El estudiante no existe.");
    if (!d_->proyecto(r.proyectoId)) return noEncontrado<int64_t>("El proyecto no existe.");
    if (r.asesorInternoId != 0) {
        Asesor* a = d_->asesor(r.asesorInternoId);
        if (!a) return noEncontrado<int64_t>("El asesor interno no existe.");
        if (a->tipo != TipoAsesor::Interno) {
            return datosInvalidos<int64_t>("El asesor seleccionado como interno es externo.");
        }
    }
    if (r.asesorExternoId != 0) {
        Asesor* a = d_->asesor(r.asesorExternoId);
        if (!a) return noEncontrado<int64_t>("El asesor externo no existe.");
        if (a->tipo != TipoAsesor::Externo) {
            return datosInvalidos<int64_t>("El asesor seleccionado como externo es interno.");
        }
    }
    for (const auto& otra : d_->residencias) {
        if (otra.matricula == r.matricula && otra.periodo == r.periodo && otra.id != r.id) {
            return Result<int64_t>::error(codigo::kDuplicado,
                                          "El estudiante ya tiene una residencia en ese periodo.");
        }
    }
    if (r.id == 0) {
        if (r.etapaActual.empty()) r.etapaActual = "Asignación";
        r.id = d_->nuevoId();
        d_->residencias.push_back(r);
        return Result<int64_t>::exito(r.id);
    }
    Residencia* actual = d_->residencia(r.id);
    if (!actual) return noEncontrado<int64_t>("No se encontró la residencia.");
    if (r.etapaActual.empty()) r.etapaActual = actual->etapaActual;
    *actual = r;
    return Result<int64_t>::exito(r.id);
}

Result<Vacio> MockResidencias::cambiarEtapa(const Sesion& s, int64_t residenciaId,
                                            const std::string& etapa) {
    if (!permitido(s.rol, Accion::EditarFechasYEtapas)) return sinPermiso<Vacio>();
    Residencia* r = d_->residencia(residenciaId);
    if (!r) return noEncontrado<Vacio>("No se encontró la residencia.");
    const std::string e = recortar(etapa);
    if (e.empty()) return datosInvalidos<Vacio>("Selecciona la etapa.");
    r->etapaActual = e;
    return Result<Vacio>::exito({});
}

// --- v2: Seguimiento e Inicio ---------------------------------------------

namespace {

std::vector<DatosSeguimiento> datosDeSeguimiento(DatosMock& d, const Sesion& s,
                                                 const std::string& periodo) {
    std::vector<DatosSeguimiento> r;
    for (const auto& res : d.residencias) {
        if (!puedeVerResidencia(s, res) || (!periodo.empty() && res.periodo != periodo)) continue;
        DatosSeguimiento x;
        x.residencia = res;
        if (Alumno* a = d.alumno(res.matricula)) {
            x.nombre = a->nombre;
            x.carrera = a->carrera;
        }
        for (const auto& t : d.tiposDocumento) {
            if (EntregaDocumento* e = ultimaVersion(d, res.id, t.id)) x.ultimas.push_back(*e);
        }
        for (const auto& f : d.fechas) {
            if ((f.residenciaId == 0 && f.periodo == res.periodo) || f.residenciaId == res.id) {
                x.fechas.push_back(f);
            }
        }
        r.push_back(std::move(x));
    }
    return r;
}

}  // namespace

Result<Pagina<ResumenResidencia>> MockResidencias::buscar(const Sesion& s,
                                                          const FiltroSeguimiento& filtro) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<Pagina<ResumenResidencia>>();
    FiltroSeguimiento f = filtro;
    f.base = normalizarFiltro(f.base);
    const std::string hoy = ahora().substr(0, 10);
    std::vector<ResumenResidencia> filas;
    for (const auto& x : datosDeSeguimiento(*d_, s, recortar(f.periodo))) {
        ResumenResidencia r = resumir(x, d_->tiposDocumento, hoy);
        if (cumpleFiltro(r, f)) filas.push_back(std::move(r));
    }
    ordenarSeguimiento(filas);
    return Result<Pagina<ResumenResidencia>>::exito(paginar(filas, f.base));
}

Result<ResumenPanel> MockPanel::resumen(const Sesion& s, const std::string& periodo) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<ResumenPanel>();
    const std::string hoy = ahora().substr(0, 10);
    const auto datos = datosDeSeguimiento(*d_, s, recortar(periodo));
    std::vector<ResumenResidencia> filas;
    for (const auto& x : datos) filas.push_back(resumir(x, d_->tiposDocumento, hoy));
    ResumenPanel p =
        resumirPanel(filas, evaluacionesProximas(datos, d_->evaluaciones, s.asesorId, hoy));
    p.documentosPorRevisar = documentosPorRevisar(datos);
    return Result<ResumenPanel>::exito(p);
}

Result<Periodos> MockPanel::periodos(const Sesion& s) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<Periodos>();
    std::vector<std::string> nombres;
    for (const auto& r : d_->residencias) {
        if (puedeVerResidencia(s, r)) nombres.push_back(r.periodo);
    }
    std::vector<FechaDePeriodo> fechas;
    for (const auto& f : d_->fechas) {
        if (f.residenciaId == 0 && veTodasLasResidencias(s.rol)) nombres.push_back(f.periodo);
        fechas.push_back({f.periodo, f.fecha});
    }
    return Result<Periodos>::exito(periodosDe(nombres, fechas, ahora().substr(0, 10)));
}

Result<std::vector<AvanceMes>> MockPanel::avancePorMes(const Sesion& s,
                                                       const std::string& periodo) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<std::vector<AvanceMes>>();
    const std::string p = recortar(periodo);
    if (p.empty()) return datosInvalidos<std::vector<AvanceMes>>("Selecciona el periodo.");
    std::vector<FechaActividad> generales;
    for (const auto& f : d_->fechas) {
        if (f.residenciaId == 0 && f.periodo == p) generales.push_back(f);
    }
    return Result<std::vector<AvanceMes>>::exito(
        comun::avancePorMes(datosDeSeguimiento(*d_, s, p), generales, ahora().substr(0, 10)));
}

// --- RF-06 -----------------------------------------------------------------

Result<std::vector<FechaActividad>> MockResidencias::fechas(const Sesion& s, int64_t residenciaId,
                                                            const std::string& periodo) {
    if (s.usuarioId == 0) return sinPermiso<std::vector<FechaActividad>>();
    std::string p = recortar(periodo);
    if (residenciaId != 0) {
        Residencia* r = d_->residencia(residenciaId);
        if (!r) return noEncontrado<std::vector<FechaActividad>>("No se encontró la residencia.");
        if (p.empty()) p = r->periodo;
    }
    // Fechas generales del periodo y, si se pidió una residencia, también las suyas.
    std::vector<FechaActividad> r;
    for (const auto& f : d_->fechas) {
        bool general = f.residenciaId == 0 && (p.empty() || f.periodo == p);
        bool propia = residenciaId != 0 && f.residenciaId == residenciaId;
        if (general || propia) r.push_back(f);
    }
    std::sort(r.begin(), r.end(),
              [](const FechaActividad& a, const FechaActividad& b) { return a.fecha < b.fecha; });
    return Result<std::vector<FechaActividad>>::exito(std::move(r));
}

Result<int64_t> MockResidencias::guardarFecha(const Sesion& s, const FechaActividad& entrada) {
    if (!permitido(s.rol, Accion::EditarFechasYEtapas)) return sinPermiso<int64_t>();
    FechaActividad f = entrada;
    f.periodo = recortar(f.periodo);
    if (f.residenciaId != 0) {
        Residencia* r = d_->residencia(f.residenciaId);
        if (!r) return noEncontrado<int64_t>("No se encontró la residencia.");
        if (f.periodo.empty()) f.periodo = r->periodo;
    }
    if (auto m = validarFecha(f); !m.empty()) return datosInvalidos<int64_t>(m);
    if (f.tipoDocumentoId != 0 && !d_->tipo(f.tipoDocumentoId)) {
        return noEncontrado<int64_t>(kFormatoNoExiste);
    }
    if (f.id == 0) {
        f.id = d_->nuevoId();
        d_->fechas.push_back(f);
        return Result<int64_t>::exito(f.id);
    }
    auto it = std::find_if(d_->fechas.begin(), d_->fechas.end(),
                           [&](const FechaActividad& x) { return x.id == f.id; });
    if (it == d_->fechas.end()) return noEncontrado<int64_t>("No se encontró la fecha.");
    *it = f;
    return Result<int64_t>::exito(f.id);
}

// --- RF-08 a RF-11, RF-13, RF-19 -------------------------------------------

Result<std::vector<TipoDocumento>> MockDocumentos::tipos(const Sesion& s) {
    if (s.usuarioId == 0) return sinPermiso<std::vector<TipoDocumento>>();
    return Result<std::vector<TipoDocumento>>::exito(d_->tiposDocumento);
}

Result<EntregaDocumento> MockDocumentos::subir(const Sesion& s, int64_t residenciaId,
                                               int64_t tipoDocumentoId,
                                               const std::string& rutaArchivoOrigen) {
    if (!permitido(s.rol, Accion::SubirDocumentos)) return sinPermiso<EntregaDocumento>();
    if (!d_->residencia(residenciaId))
        return noEncontrado<EntregaDocumento>("No se encontró la residencia.");
    if (!d_->tipo(tipoDocumentoId))
        return noEncontrado<EntregaDocumento>("No se encontró el formato.");

    std::error_code ec;
    const auto ruta = rutaDesdeUtf8(rutaArchivoOrigen);
    if (rutaArchivoOrigen.empty() || !std::filesystem::is_regular_file(ruta, ec)) {
        return Result<EntregaDocumento>::error(codigo::kArchivo,
                                               "No se encontró el archivo seleccionado.");
    }
    auto huella = sha256Archivo(rutaArchivoOrigen);
    if (!huella) {
        return Result<EntregaDocumento>::error(codigo::kArchivo,
                                               "No se pudo leer el archivo seleccionado.");
    }

    EntregaDocumento* anterior = ultimaVersion(*d_, residenciaId, tipoDocumentoId);
    if (anterior && anterior->estado == EstadoDoc::Completado) {
        return datosInvalidos<EntregaDocumento>(
            "Este formato ya está completado; no hace falta subir otra versión.");
    }

    // El mock no copia el archivo: guarda la ruta original. MySqlDocumentos sí lo copia.
    EntregaDocumento e;
    e.id = d_->nuevoId();
    e.residenciaId = residenciaId;
    e.tipoDocumentoId = tipoDocumentoId;
    e.version = anterior ? anterior->version + 1 : 1;
    e.nombreArchivo = rutaAUtf8(ruta.filename());
    e.sha256 = *huella;
    e.estado = EstadoDoc::Entregado;
    e.fechaEntrega = ahora();
    e.subidoPor = s.usuarioId;
    e.tamanoBytes = static_cast<int64_t>(std::filesystem::file_size(ruta, ec));
    if (ec) e.tamanoBytes = 0;
    d_->entregas.push_back(e);
    d_->rutaDeEntrega[e.id] = rutaArchivoOrigen;
    d_->cambios.push_back({d_->nuevoId(), e.id, EstadoDoc::Pendiente, EstadoDoc::Entregado,
                           "Carga de la versión " + std::to_string(e.version), s.usuarioId,
                           e.fechaEntrega});
    return Result<EntregaDocumento>::exito(e);
}

Result<std::vector<EntregaDocumento>> MockDocumentos::entregas(const Sesion& s,
                                                               int64_t residenciaId) {
    if (!permitido(s.rol, Accion::VerDocumentos))
        return sinPermiso<std::vector<EntregaDocumento>>();
    if (!d_->residencia(residenciaId)) {
        return noEncontrado<std::vector<EntregaDocumento>>("No se encontró la residencia.");
    }
    std::vector<EntregaDocumento> r;
    for (const auto& t : d_->tiposDocumento) {
        if (EntregaDocumento* e = ultimaVersion(*d_, residenciaId, t.id)) r.push_back(*e);
    }
    return Result<std::vector<EntregaDocumento>>::exito(std::move(r));
}

Result<std::vector<TipoDocumento>> MockDocumentos::pendientes(const Sesion& s,
                                                              int64_t residenciaId) {
    if (!permitido(s.rol, Accion::VerDocumentos)) return sinPermiso<std::vector<TipoDocumento>>();
    if (!d_->residencia(residenciaId)) {
        return noEncontrado<std::vector<TipoDocumento>>("No se encontró la residencia.");
    }
    std::vector<TipoDocumento> r;
    for (const auto& t : d_->tiposDocumento) {
        if (t.obligatorio && !ultimaVersion(*d_, residenciaId, t.id)) r.push_back(t);
    }
    return Result<std::vector<TipoDocumento>>::exito(std::move(r));
}

Result<Vacio> MockDocumentos::cambiarEstado(const Sesion& s, int64_t entregaId, EstadoDoc nuevo,
                                            const std::string& observaciones) {
    if (!permitido(s.rol, Accion::RevisarDocumentos)) return sinPermiso<Vacio>();
    EntregaDocumento* e = d_->entrega(entregaId);
    if (!e) return noEncontrado<Vacio>("No se encontró la entrega.");
    if (ultimaVersion(*d_, e->residenciaId, e->tipoDocumentoId) != e) {
        return datosInvalidos<Vacio>("Solo se puede cambiar el estado de la versión más reciente.");
    }
    const std::string obs = recortar(observaciones);
    if (auto m = validarCambioEstado(e->estado, nuevo, obs); !m.empty()) {
        return datosInvalidos<Vacio>(m);
    }
    d_->cambios.push_back({d_->nuevoId(), e->id, e->estado, nuevo, obs, s.usuarioId, ahora()});
    e->estado = nuevo;
    return Result<Vacio>::exito({});
}

Result<std::vector<EntregaDocumento>> MockDocumentos::versiones(const Sesion& s,
                                                                int64_t residenciaId,
                                                                int64_t tipoDocumentoId) {
    if (!permitido(s.rol, Accion::VerDocumentos))
        return sinPermiso<std::vector<EntregaDocumento>>();
    std::vector<EntregaDocumento> r;
    for (const auto& e : d_->entregas) {
        if (e.residenciaId == residenciaId && e.tipoDocumentoId == tipoDocumentoId) r.push_back(e);
    }
    std::sort(r.begin(), r.end(), [](const EntregaDocumento& a, const EntregaDocumento& b) {
        return a.version > b.version;
    });
    return Result<std::vector<EntregaDocumento>>::exito(std::move(r));
}

Result<std::vector<CambioEstado>> MockDocumentos::historial(const Sesion& s, int64_t entregaId) {
    if (!permitido(s.rol, Accion::VerDocumentos)) return sinPermiso<std::vector<CambioEstado>>();
    if (!d_->entrega(entregaId))
        return noEncontrado<std::vector<CambioEstado>>("No se encontró la entrega.");
    std::vector<CambioEstado> r;
    for (const auto& c : d_->cambios) {
        if (c.entregaId == entregaId) r.push_back(c);
    }
    return Result<std::vector<CambioEstado>>::exito(std::move(r));
}

Result<std::string> MockDocumentos::rutaArchivo(const Sesion& s, int64_t entregaId) {
    if (!permitido(s.rol, Accion::VerDocumentos)) return sinPermiso<std::string>();
    if (!d_->entrega(entregaId)) return noEncontrado<std::string>("No se encontró la entrega.");
    const std::string& ruta = d_->rutaDeEntrega[entregaId];
    if (ruta.empty()) {
        return Result<std::string>::error(
            codigo::kArchivo, "Este documento es de ejemplo y no tiene archivo en disco.");
    }
    return Result<std::string>::exito(ruta);
}

// --- RF-12, RF-16 ----------------------------------------------------------

Result<std::vector<Evaluacion>> MockEvaluaciones::porResidencia(const Sesion& s,
                                                                int64_t residenciaId) {
    if (!permitido(s.rol, Accion::VerEvaluaciones)) return sinPermiso<std::vector<Evaluacion>>();
    if (!d_->residencia(residenciaId)) {
        return noEncontrado<std::vector<Evaluacion>>("No se encontró la residencia.");
    }
    std::vector<Evaluacion> r;
    for (const auto& e : d_->evaluaciones) {
        if (e.residenciaId == residenciaId) r.push_back(e);
    }
    std::sort(r.begin(), r.end(), [](const Evaluacion& a, const Evaluacion& b) {
        return a.numero != b.numero ? a.numero < b.numero : a.asesorId < b.asesorId;
    });
    return Result<std::vector<Evaluacion>>::exito(std::move(r));
}

Result<int64_t> MockEvaluaciones::registrar(const Sesion& s, const Evaluacion& entrada) {
    if (!permitido(s.rol, Accion::CalificarEvaluaciones)) return sinPermiso<int64_t>();
    Evaluacion e = entrada;
    if (auto m = validarEvaluacion(e); !m.empty()) return datosInvalidos<int64_t>(m);
    Residencia* r = d_->residencia(e.residenciaId);
    if (!r) return noEncontrado<int64_t>("No se encontró la residencia.");
    if (e.asesorId != r->asesorInternoId && e.asesorId != r->asesorExternoId) {
        return datosInvalidos<int64_t>("El asesor no está asignado a esta residencia.");
    }
    // Un asesor solo califica a nombre propio; el administrador puede capturar por él.
    if ((s.rol == Rol::AsesorInterno || s.rol == Rol::AsesorExterno) &&
        d_->asesorDeUsuario(s.usuarioId) != e.asesorId) {
        return Result<int64_t>::error(codigo::kNoAutorizado,
                                      "Solo el asesor asignado puede registrar esta calificación.");
    }
    for (const auto& otra : d_->evaluaciones) {
        if (otra.residenciaId == e.residenciaId && otra.numero == e.numero &&
            otra.asesorId == e.asesorId) {
            return Result<int64_t>::error(codigo::kDuplicado,
                                          "Esa evaluación ya fue registrada por este asesor.");
        }
    }
    if (e.fecha.empty()) e.fecha = ahora().substr(0, 10);
    if (!esFechaIso(e.fecha))
        return datosInvalidos<int64_t>("La fecha no es válida (formato AAAA-MM-DD).");
    e.observaciones = recortar(e.observaciones);
    e.id = d_->nuevoId();
    d_->evaluaciones.push_back(e);
    return Result<int64_t>::exito(e.id);
}

}  // namespace sr::mock
