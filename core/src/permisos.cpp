// Matriz de permisos por rol (RF-18).
//
// PROVISIONAL: se basa en la tabla "Tipos de usuarios y sus funciones" del
// documento de requerimientos, que todavía dice "por confirmar". Cuando se
// confirmen los roles, se ajusta aquí y en sus pruebas (tests/test_permisos.cpp).
#include "sr/api.h"

namespace sr {

bool permitido(Rol rol, Accion accion) {
    switch (rol) {
        case Rol::Administrador:
            return true;

        case Rol::Coordinacion:
            // Consultar estudiantes, revisar entregas y dar seguimiento al proceso.
            return accion != Accion::AdministrarUsuarios &&
                   accion != Accion::CalificarEvaluaciones;

        case Rol::AsesorInterno:
        case Rol::AsesorExterno:
            // Consultar proyectos asignados y dar seguimiento a las evaluaciones.
            switch (accion) {
                case Accion::VerAlumnos:
                case Accion::VerProyectos:
                case Accion::VerAsesores:
                case Accion::VerDocumentos:
                case Accion::VerEvaluaciones:
                case Accion::CalificarEvaluaciones:
                    return true;
                default:
                    return false;
            }

        case Rol::Alumno:
            // Consultar información de su residencia y cargar documentos.
            switch (accion) {
                case Accion::VerProyectos:
                case Accion::VerDocumentos:
                case Accion::SubirDocumentos:
                case Accion::VerEvaluaciones:
                    return true;
                default:
                    return false;
            }
    }
    return false;
}

}  // namespace sr
