// Reglas de negocio que no dependen de dónde se guardan los datos.
// Cada función regresa el mensaje para el usuario, o texto vacío si todo está bien.
// Mock* y MySql* las llaman antes de guardar, para responder igual.
#pragma once

#include <string>

#include "sr/api.h"

namespace sr::comun {

inline constexpr int kLargoMinimoContrasena = 8;
inline constexpr int kIntentosAntesDeBloquear = 5;  // RF-01
inline constexpr double kCalificacionMinima = 0.0;  // escala TecNM de 0 a 100
inline constexpr double kCalificacionMaxima = 100.0;

std::string validarContrasena(const std::string& contrasena);
std::string validarUsuario(const Usuario& u);
std::string validarAlumno(const Alumno& a);
std::string validarAsesor(const Asesor& a);
std::string validarProyecto(const Proyecto& p);
// Solo los datos propios; que existan el alumno, proyecto y asesores lo revisa el servicio.
std::string validarResidencia(const Residencia& r);
std::string validarFecha(const FechaActividad& f);
// v2. La cuenta ligada a un asesor debe tener el rol de su tipo (interno o externo).
std::string validarCuentaDeAsesor(TipoAsesor tipo, Rol rolDeLaCuenta);
inline constexpr const char* kCuentaYaLigada = "Esa cuenta ya está ligada a otro asesor.";
inline constexpr const char* kCuentaNoExiste = "No existe la cuenta de usuario seleccionada.";
inline constexpr const char* kFormatoNoExiste = "No se encontró el formato.";
std::string validarEvaluacion(const Evaluacion& e);

// RF-13. Valida un cambio de estado de una entrega. Las reglas:
//  - Completado es final: ya no cambia.
//  - Nunca se regresa a Pendiente (Pendiente = aún no hay archivo) ni a Entregado
//    (Entregado lo pone la carga del archivo).
//  - ConCorrecciones exige observaciones, para que el alumno sepa qué corregir.
//  - Las correcciones se entregan subiendo una versión nueva, no cambiando el estado.
std::string validarCambioEstado(EstadoDoc actual, EstadoDoc nuevo,
                                const std::string& observaciones);

// Ajusta página y tamaño de página a valores sensatos (1..200 por página).
Filtro normalizarFiltro(const Filtro& f);

// Respuestas comunes.
template <class T>
Result<T> sinPermiso() {
    return Result<T>::error(codigo::kNoAutorizado, "No tienes permiso para realizar esta acción.");
}
template <class T>
Result<T> datosInvalidos(std::string mensaje) {
    return Result<T>::error(codigo::kDatosInvalidos, std::move(mensaje));
}
template <class T>
Result<T> noEncontrado(std::string mensaje) {
    return Result<T>::error(codigo::kNoEncontrado, std::move(mensaje));
}

const char* nombreEstado(EstadoDoc e);
const char* nombreRol(Rol r);

}  // namespace sr::comun
