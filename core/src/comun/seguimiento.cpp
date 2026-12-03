#include "comun/seguimiento.h"

#include <algorithm>
#include <map>
#include <set>

#include "comun/texto.h"

namespace sr::comun {
namespace {

const EntregaDocumento* entregaDe(const std::vector<EntregaDocumento>& ultimas, int64_t tipoId) {
    for (const auto& e : ultimas) {
        if (e.tipoDocumentoId == tipoId) return &e;
    }
    return nullptr;
}

bool esperaRevision(EstadoDoc e) { return e == EstadoDoc::Entregado || e == EstadoDoc::EnRevision; }

bool esLimiteDeEntrega(const FechaActividad& f) { return f.tipoDocumentoId != 0; }

}  // namespace

bool puedeVerResidencia(const Sesion& s, const Residencia& r) {
    switch (s.rol) {
        case Rol::AsesorInterno:
        case Rol::AsesorExterno:
            return s.asesorId != 0 &&
                   (r.asesorInternoId == s.asesorId || r.asesorExternoId == s.asesorId);
        case Rol::Alumno:
            return r.matricula == s.usuario;
        default:
            return true;
    }
}

EstadoSeguimiento estadoAgregado(const std::vector<TipoDocumento>& tipos,
                                 const std::vector<EntregaDocumento>& ultimas) {
    for (const auto& e : ultimas) {
        if (esperaRevision(e.estado)) return EstadoSeguimiento::PorRevisar;
    }
    for (const auto& e : ultimas) {
        if (e.estado == EstadoDoc::ConCorrecciones) return EstadoSeguimiento::ConCorrecciones;
    }
    for (const auto& t : tipos) {
        if (!t.obligatorio) continue;
        const EntregaDocumento* e = entregaDe(ultimas, t.id);
        if (!e) return EstadoSeguimiento::SinEntregar;
    }
    // Ya no hay nada por revisar ni por corregir y todos los obligatorios tienen entrega,
    // así que todos están Completado.
    return EstadoSeguimiento::Terminado;
}

ResumenResidencia resumir(const DatosSeguimiento& d, const std::vector<TipoDocumento>& tipos,
                          const std::string& hoy) {
    ResumenResidencia r;
    r.residenciaId = d.residencia.id;
    r.matricula = d.residencia.matricula;
    r.nombre = d.nombre;
    r.carrera = d.carrera;
    r.periodo = d.residencia.periodo;
    r.etapaActual = d.residencia.etapaActual;
    r.asesorInternoId = d.residencia.asesorInternoId;
    r.asesorExternoId = d.residencia.asesorExternoId;
    r.estado = estadoAgregado(tipos, d.ultimas);

    const EntregaDocumento* espera = nullptr;
    for (const auto& e : d.ultimas) {
        if (esperaRevision(e.estado) && (!espera || e.fechaEntrega < espera->fechaEntrega)) {
            espera = &e;
        }
    }
    if (espera) {
        for (const auto& t : tipos) {
            if (t.id == espera->tipoDocumentoId) r.formatoEnEspera = t.clave;
        }
        r.entregaEnEsperaId = espera->id;
        r.diasEsperando = std::max(0, diasEntre(espera->fechaEntrega, hoy));
    }

    for (const auto& f : d.fechas) {
        if (esLimiteDeEntrega(f) && f.fecha < hoy && !entregaDe(d.ultimas, f.tipoDocumentoId)) {
            r.atrasado = true;
        }
    }
    return r;
}

bool cumpleFiltro(const ResumenResidencia& r, const FiltroSeguimiento& f) {
    const std::string texto = recortar(f.base.texto);
    if (!contiene(r.nombre, texto) && !contiene(r.matricula, texto)) return false;
    if (const auto p = recortar(f.periodo); !p.empty() && r.periodo != p) return false;
    if (f.estado != EstadoSeguimiento::Todos && r.estado != f.estado) return false;
    if (const auto c = recortar(f.carrera); !c.empty() && r.carrera != c) return false;
    if (f.asesorId != 0 && r.asesorInternoId != f.asesorId && r.asesorExternoId != f.asesorId) {
        return false;
    }
    return true;
}

void ordenarSeguimiento(std::vector<ResumenResidencia>& filas) {
    std::sort(filas.begin(), filas.end(),
              [](const ResumenResidencia& a, const ResumenResidencia& b) {
                  if (a.diasEsperando != b.diasEsperando) return a.diasEsperando > b.diasEsperando;
                  return normalizar(a.nombre) < normalizar(b.nombre);
              });
}

int evaluacionesProximas(const std::vector<DatosSeguimiento>& datos,
                         const std::vector<Evaluacion>& evaluaciones, int64_t asesorId,
                         const std::string& hoy) {
    int total = 0;
    for (const auto& d : datos) {
        std::set<int> numeros;  // una misma evaluación puede tener varias fechas
        for (const auto& f : d.fechas) {
            const int faltan = diasEntre(hoy, f.fecha);
            if (f.numeroEvaluacion != 0 && faltan >= 0 && faltan <= 7) {
                numeros.insert(f.numeroEvaluacion);
            }
        }
        for (int n : numeros) {
            for (int64_t a : {d.residencia.asesorInternoId, d.residencia.asesorExternoId}) {
                if (a == 0 || (asesorId != 0 && a != asesorId)) continue;
                bool hecha =
                    std::any_of(evaluaciones.begin(), evaluaciones.end(), [&](const Evaluacion& e) {
                        return e.residenciaId == d.residencia.id && e.numero == n &&
                               e.asesorId == a;
                    });
                if (!hecha) ++total;
            }
        }
    }
    return total;
}

ResumenPanel resumirPanel(const std::vector<ResumenResidencia>& filas, int proximas) {
    ResumenPanel p;
    for (const auto& r : filas) {
        switch (r.estado) {
            case EstadoSeguimiento::PorRevisar:
                ++p.porRevisar;
                break;
            case EstadoSeguimiento::ConCorrecciones:
                ++p.conCorrecciones;
                break;
            case EstadoSeguimiento::SinEntregar:
                ++p.sinEntregar;
                break;
            case EstadoSeguimiento::Terminado:
                ++p.terminados;
                break;
            case EstadoSeguimiento::Todos:
                break;
        }
        if (r.estado != EstadoSeguimiento::Terminado) ++p.activos;
        if (r.atrasado) ++p.atrasados;
    }
    p.evaluacionesProximas = proximas;
    return p;
}

int documentosPorRevisar(const std::vector<DatosSeguimiento>& datos) {
    int total = 0;
    for (const auto& d : datos) {
        for (const auto& e : d.ultimas) {
            if (esperaRevision(e.estado)) ++total;
        }
    }
    return total;
}

bool veTodasLasResidencias(Rol rol) {
    return rol != Rol::AsesorInterno && rol != Rol::AsesorExterno && rol != Rol::Alumno;
}

Periodos periodosDe(const std::vector<std::string>& nombres,
                    const std::vector<FechaDePeriodo>& fechas, const std::string& hoy) {
    struct Rango {
        std::string nombre, primera, ultima;
    };
    std::map<std::string, Rango> rangos;
    for (const auto& n : nombres) {
        const std::string p = recortar(n);
        if (!p.empty()) rangos[p].nombre = p;
    }
    for (const auto& f : fechas) {
        auto it = rangos.find(recortar(f.periodo));
        if (it == rangos.end() || f.fecha.empty()) continue;
        Rango& r = it->second;
        if (r.primera.empty() || f.fecha < r.primera) r.primera = f.fecha;
        if (r.ultima.empty() || f.fecha > r.ultima) r.ultima = f.fecha;
    }

    std::vector<Rango> orden;
    for (auto& [nombre, r] : rangos) orden.push_back(r);
    std::sort(orden.begin(), orden.end(), [](const Rango& a, const Rango& b) {
        if (a.primera.empty() != b.primera.empty()) return b.primera.empty();  // sin fechas al final
        if (a.primera != b.primera) return a.primera > b.primera;  // el más reciente primero
        return normalizar(a.nombre) < normalizar(b.nombre);
    });

    Periodos p;
    for (const auto& r : orden) p.lista.push_back(r.nombre);
    const Rango* enCurso = nullptr;
    const Rango* proximo = nullptr;
    const Rango* anterior = nullptr;
    for (const auto& r : orden) {
        if (r.primera.empty()) continue;
        if (r.primera <= hoy && hoy <= r.ultima) {
            if (!enCurso || r.primera > enCurso->primera) enCurso = &r;
        } else if (r.primera > hoy) {
            if (!proximo || r.primera < proximo->primera) proximo = &r;
        } else if (!anterior || r.ultima > anterior->ultima) {
            anterior = &r;
        }
    }
    if (const Rango* v = enCurso ? enCurso : proximo ? proximo : anterior) {
        p.vigente = v->nombre;
    } else if (!p.lista.empty()) {
        p.vigente = p.lista.front();
    }
    return p;
}

std::vector<AvanceMes> avancePorMes(const std::vector<DatosSeguimiento>& datos,
                                    const std::vector<FechaActividad>& generales,
                                    const std::string& hoy) {
    std::map<std::string, AvanceMes> meses;
    auto anotarMes = [&](const FechaActividad& f) {
        if (esLimiteDeEntrega(f) && f.fecha.size() >= 7) {
            const std::string mes = f.fecha.substr(0, 7);
            meses[mes].mes = mes;
        }
    };
    for (const auto& f : generales) anotarMes(f);
    for (const auto& d : datos) {
        for (const auto& f : d.fechas) anotarMes(f);
    }

    const std::string mesHoy = hoy.substr(0, 7);
    for (auto& [mes, m] : meses) {
        if (mes > mesHoy) {
            m.futuro = true;
            continue;
        }
        for (const auto& d : datos) {
            bool hayVencidas = false, faltaAlguna = false, todasCompletas = true;
            for (const auto& f : d.fechas) {
                if (!esLimiteDeEntrega(f) || f.fecha.substr(0, 7) != mes || !(f.fecha < hoy)) {
                    continue;
                }
                hayVencidas = true;
                const EntregaDocumento* e = entregaDe(d.ultimas, f.tipoDocumentoId);
                if (!e)
                    faltaAlguna = true;
                else if (e->estado != EstadoDoc::Completado)
                    todasCompletas = false;
            }
            if (!hayVencidas) continue;
            if (faltaAlguna) {
                ++m.atrasados;
                m.matriculasAtrasados.push_back(d.residencia.matricula);
                m.nombresAtrasados.push_back(d.nombre);
            } else if (todasCompletas) {
                ++m.alCorriente;
            } else {
                ++m.porRevisar;
            }
        }
    }

    std::vector<AvanceMes> r;
    for (auto& [mes, m] : meses) r.push_back(std::move(m));
    return r;
}

}  // namespace sr::comun
