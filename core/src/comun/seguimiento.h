// Estado agregado de las residencias para Seguimiento e Inicio (contrato v2).
// Funciones puras: Mock* y MySql* juntan los datos como pueden y calculan aquí,
// para que las dos respondan igual.
#pragma once

#include <string>
#include <vector>

#include "sr/api.h"

namespace sr::comun {

// Lo que hace falta saber de una residencia para resumirla.
struct DatosSeguimiento {
    Residencia residencia;
    std::string nombre;                     // del alumno
    std::string carrera;                    // del alumno
    std::vector<EntregaDocumento> ultimas;  // última versión de cada formato que tiene alguna
    std::vector<FechaActividad> fechas;     // las generales de su periodo y las propias
};

// Si la sesión puede ver esa residencia: un asesor solo las suyas (Sesion::asesorId) y un
// alumno solo la propia (su usuario es su matrícula). El permiso por rol se revisa aparte.
bool puedeVerResidencia(const Sesion& s, const Residencia& r);

// Regla de EstadoSeguimiento (ver sr/api.h).
EstadoSeguimiento estadoAgregado(const std::vector<TipoDocumento>& tipos,
                                 const std::vector<EntregaDocumento>& ultimas);

// `hoy` es "AAAA-MM-DD"; se pasa para poder probar con fechas fijas.
ResumenResidencia resumir(const DatosSeguimiento& d, const std::vector<TipoDocumento>& tipos,
                          const std::string& hoy);

// Texto (nombre o matrícula), periodo, estado, carrera y asesor. La paginación va aparte.
bool cumpleFiltro(const ResumenResidencia& r, const FiltroSeguimiento& f);

// Más días esperando primero; luego por nombre.
void ordenarSeguimiento(std::vector<ResumenResidencia>& filas);

// Calificaciones que faltan (una por asesor asignado) de evaluaciones que cierran entre hoy
// y dentro de 7 días. Con asesorId != 0 solo cuenta las de ese asesor.
int evaluacionesProximas(const std::vector<DatosSeguimiento>& datos,
                         const std::vector<Evaluacion>& evaluaciones, int64_t asesorId,
                         const std::string& hoy);

ResumenPanel resumirPanel(const std::vector<ResumenResidencia>& filas, int evaluacionesProximas);

// v3. Documentos que esperan revisión (última versión en Entregado o EnRevision).
int documentosPorRevisar(const std::vector<DatosSeguimiento>& datos);

// v3. Una fecha de un periodo (general o de alguna de sus residencias).
struct FechaDePeriodo {
    std::string periodo;
    std::string fecha;  // "AAAA-MM-DD"
};

// v3. Regla de Periodos (ver sr/api.h). `nombres` son todos los periodos que ve la sesión;
// `fechas`, las fechas de esos periodos (las de otros se ignoran).
Periodos periodosDe(const std::vector<std::string>& nombres,
                    const std::vector<FechaDePeriodo>& fechas, const std::string& hoy);

// v3. true si el rol ve todas las residencias (no solo las suyas).
bool veTodasLasResidencias(Rol rol);

// Un renglón por mes con alguna fecha límite de entrega, en orden. `generales` son las fechas
// generales del periodo (para que salgan los meses aunque no haya residencias).
std::vector<AvanceMes> avancePorMes(const std::vector<DatosSeguimiento>& datos,
                                    const std::vector<FechaActividad>& generales,
                                    const std::string& hoy);

}  // namespace sr::comun
