#pragma once
// Prueba de flujos de punta a punta (`SistemaResidentes.exe --prueba`).
// Maneja los widgets reales con el backend simulado mediante eventos sintéticos: llena formularios,
// pulsa botones por su texto, manda Esc y clics al velo del panel lateral. Escribe una línea
// "OK ..." o "FALLA ..." por comprobación en la salida estándar y regresa 0 solo si todas pasan.
#include <functional>
#include <memory>

#include "sr/api.h"

// `crearBackend` debe regresar un backend simulado nuevo (cada grupo de pruebas arranca limpio).
int correrPruebaFlujos(const std::function<std::shared_ptr<sr::Backend>()>& crearBackend);
