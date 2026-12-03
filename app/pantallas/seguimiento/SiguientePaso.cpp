#include "pantallas/seguimiento/SiguientePaso.h"

#include <algorithm>
#include <chrono>

namespace paso {

namespace {

std::chrono::sys_days aDias(const std::string& iso) {
    using namespace std::chrono;
    if (iso.size() < 10) return sys_days{};
    const int y = std::stoi(iso.substr(0, 4));
    const unsigned m = static_cast<unsigned>(std::stoi(iso.substr(5, 2)));
    const unsigned d = static_cast<unsigned>(std::stoi(iso.substr(8, 2)));
    return sys_days{year{y} / month{m} / day{d}};
}

const sr::TipoDocumento* tipo(const Entrada& e, int64_t id) {
    for (const auto& t : e.tipos)
        if (t.id == id) return &t;
    return nullptr;
}

std::string nombreFormato(const Entrada& e, int64_t id) {
    const auto* t = tipo(e, id);
    return t ? t->clave + " " + t->nombre : "documento";
}

bool esAsesorAsignado(const Entrada& e) {
    const auto& s = e.sesion;
    if (s.asesorId == 0) return false;
    return s.asesorId == e.residencia.asesorInternoId || s.asesorId == e.residencia.asesorExternoId;
}

}  // namespace

int diasEntre(const std::string& a, const std::string& b) {
    return static_cast<int>((aDias(b) - aDias(a)).count());
}

SiguientePaso calcular(const Entrada& e) {
    SiguientePaso p;
    const auto rol = e.sesion.rol;
    const std::string& quien = e.nombreAlumno;

    // 1. Algo espera revisión (el más antiguo primero).
    if (sr::permitido(rol, sr::Accion::RevisarDocumentos)) {
        const sr::EntregaDocumento* espera = nullptr;
        for (const auto& x : e.entregas) {
            if (x.estado != sr::EstadoDoc::Entregado && x.estado != sr::EstadoDoc::EnRevision) continue;
            if (!espera || x.fechaEntrega < espera->fechaEntrega) espera = &x;
        }
        if (espera) {
            const int dias = std::max(0, diasEntre(espera->fechaEntrega.substr(0, 10), e.hoy));
            p.titulo = "Revisa el " + nombreFormato(e, espera->tipoDocumentoId);
            p.texto = quien + " lo entregó " +
                      (dias == 0 ? std::string("hoy") : "hace " + std::to_string(dias) + (dias == 1 ? " día" : " días")) +
                      ". Ábrelo y, si está correcto, apruébalo; si le falta algo, pide correcciones y "
                      "escribe qué debe cambiar.";
            p.entregaId = espera->id;
            p.tipoDocumentoId = espera->tipoDocumentoId;
            p.acciones = {Accion::Aprobar, Accion::PedirCorrecciones, Accion::AbrirArchivo};
            return p;
        }
    }

    // 1b. El asesor no revisa el documento, pero lo lee para calificar: lo subió la coordinación.
    if (!sr::permitido(rol, sr::Accion::RevisarDocumentos) && sr::permitido(rol, sr::Accion::VerDocumentos)) {
        const sr::EntregaDocumento* espera = nullptr;
        for (const auto& x : e.entregas) {
            if (x.estado != sr::EstadoDoc::Entregado && x.estado != sr::EstadoDoc::EnRevision) continue;
            if (!espera || x.fechaEntrega < espera->fechaEntrega) espera = &x;
        }
        if (espera) {
            const bool puedeCalificar = sr::permitido(rol, sr::Accion::CalificarEvaluaciones) && esAsesorAsignado(e);
            int pendiente = 0;
            if (puedeCalificar) {
                for (int n = 1; n <= 3 && pendiente == 0; ++n) {
                    const bool hecha = std::any_of(e.evaluaciones.begin(), e.evaluaciones.end(), [&](const auto& ev) {
                        return ev.numero == n && ev.asesorId == e.sesion.asesorId;
                    });
                    if (!hecha) pendiente = n;
                }
            }
            p.titulo = "Revisa el " + nombreFormato(e, espera->tipoDocumentoId) + " que subió la coordinación" +
                       (pendiente ? " y captura la evaluación" : "");
            p.texto = "Ábrelo para leerlo" +
                      std::string(pendiente ? " y, cuando lo hayas revisado, captura tu calificación de 0 a 100."
                                            : ". La coordinación se encarga de aprobarlo o pedir correcciones.");
            p.entregaId = espera->id;
            p.tipoDocumentoId = espera->tipoDocumentoId;
            p.acciones = {Accion::AbrirArchivo};
            if (pendiente) {
                p.numeroEvaluacion = pendiente;
                p.acciones.push_back(Accion::Calificar);
            }
            return p;
        }
    }

    // 2. Evaluación por cerrar que le toca a quien tiene la sesión.
    if (sr::permitido(rol, sr::Accion::CalificarEvaluaciones) && esAsesorAsignado(e)) {
        for (const auto& f : e.fechas) {
            if (f.numeroEvaluacion == 0) continue;
            const int faltan = diasEntre(e.hoy, f.fecha);
            if (faltan < 0 || faltan > 7) continue;
            const bool hecha = std::any_of(e.evaluaciones.begin(), e.evaluaciones.end(), [&](const auto& ev) {
                return ev.numero == f.numeroEvaluacion && ev.asesorId == e.sesion.asesorId;
            });
            if (hecha) continue;
            p.titulo = "Captura la " + std::to_string(f.numeroEvaluacion) + "ª evaluación de " + quien;
            p.texto = "Cierra " + (faltan == 0 ? std::string("hoy") : "en " + std::to_string(faltan) + (faltan == 1 ? " día" : " días")) +
                      ". Escribe la calificación de 0 a 100 y, si quieres, tus observaciones.";
            p.numeroEvaluacion = f.numeroEvaluacion;
            p.acciones = {Accion::Calificar};
            return p;
        }
    }

    // 3. Regresó para corregirse.
    for (const auto& x : e.entregas) {
        if (x.estado != sr::EstadoDoc::ConCorrecciones) continue;
        p.titulo = "Espera la corrección del " + nombreFormato(e, x.tipoDocumentoId);
        p.texto = "Le pediste cambios a " + quien +
                  ". Cuando te entregue la nueva versión, súbela aquí para revisarla.";
        p.entregaId = x.id;
        p.tipoDocumentoId = x.tipoDocumentoId;
        if (sr::permitido(rol, sr::Accion::SubirDocumentos)) p.acciones = {Accion::Subir};
        return p;
    }

    // 4. Formato obligatorio vencido sin entrega.
    for (const auto& f : e.fechas) {
        if (f.tipoDocumentoId == 0 || diasEntre(f.fecha, e.hoy) <= 0) continue;
        const auto* t = tipo(e, f.tipoDocumentoId);
        if (!t || !t->obligatorio) continue;
        const bool entregado = std::any_of(e.entregas.begin(), e.entregas.end(),
                                           [&](const auto& x) { return x.tipoDocumentoId == f.tipoDocumentoId; });
        if (entregado) continue;
        p.titulo = quien + " no ha entregado el " + t->clave + " " + t->nombre;
        p.texto = "La fecha límite fue hace " + std::to_string(diasEntre(f.fecha, e.hoy)) +
                  " días. Contacta a " + quien + " y, cuando te lo entregue, súbelo aquí.";
        p.tipoDocumentoId = f.tipoDocumentoId;
        if (sr::permitido(rol, sr::Accion::SubirDocumentos)) p.acciones = {Accion::Subir};
        return p;
    }

    p.titulo = "Todo al día";
    p.texto = quien + " no tiene nada pendiente contigo por ahora.";
    p.alDia = true;
    return p;
}

}  // namespace paso
