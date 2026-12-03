#pragma once
// Regla de "Tu siguiente paso" (docs/plan-interfaz-qt.md, sección 6). Función pura: no toca Qt
// ni el backend, para poder probarla con datos fijos.
#include <string>
#include <vector>

#include "sr/api.h"

namespace paso {

enum class Accion { Aprobar, PedirCorrecciones, AbrirArchivo, Subir, Calificar };

struct SiguientePaso {
    std::string titulo;
    std::string texto;
    int64_t entregaId = 0;        // documento al que se refiere (0 = ninguno)
    int64_t tipoDocumentoId = 0;  // formato al que se refiere
    int numeroEvaluacion = 0;     // evaluación a capturar
    std::vector<Accion> acciones;
    bool alDia = false;
};

struct Entrada {
    sr::Sesion sesion;
    sr::Residencia residencia;
    std::string nombreAlumno;  // primer nombre, para los textos
    std::vector<sr::TipoDocumento> tipos;
    std::vector<sr::EntregaDocumento> entregas;  // última versión de cada formato
    std::vector<sr::Evaluacion> evaluaciones;
    std::vector<sr::FechaActividad> fechas;  // generales del periodo y propias
    std::string hoy;                         // "AAAA-MM-DD"
};

// Gana la primera regla que se cumple:
// 1. Documento Entregado/EnRevision y el rol puede revisar -> revisarlo.
// 1b. Rol que ve pero no revisa (asesor) y hay un documento Entregado/EnRevision -> leerlo (Abrir archivo) y, si le toca, calificar.
// 2. Evaluación con cierre en <= 7 días sin calificar y la sesión es del asesor asignado -> capturarla.
// 3. Documento ConCorrecciones -> esperar la corrección (subir la nueva versión cuando llegue).
// 4. Formato obligatorio sin entrega con fecha límite vencida -> subirlo.
// 5. Si nada aplica -> todo al día.
SiguientePaso calcular(const Entrada& e);

// Días entre dos fechas "AAAA-MM-DD" (b - a). Sin dependencias, para las pruebas.
int diasEntre(const std::string& a, const std::string& b);

}  // namespace paso
