// Utilidades de texto, fechas y validación compartidas por Mock* y MySql*.
// Así las dos implementaciones rechazan los mismos datos con los mismos mensajes.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace sr::comun {

// Ruta a partir de texto UTF-8. En Windows, construir un path desde std::string
// usa la página de códigos local y rompe nombres con acentos o ñ.
std::filesystem::path rutaDesdeUtf8(const std::string& ruta);
std::string rutaAUtf8(const std::filesystem::path& ruta);

// Quita espacios al inicio y al final.
std::string recortar(std::string_view s);

// Minúsculas y sin acentos (á→a, Ñ→n, ü→u) para comparar búsquedas.
std::string normalizar(std::string_view s);

// true si `aguja` (normalizada) aparece en `pajar` (normalizado). Aguja vacía = true.
bool contiene(std::string_view pajar, std::string_view aguja);

// "AAAA-MM-DD" con mes y día válidos.
bool esFechaIso(std::string_view s);

// Días de `desde` a `hasta` ("AAAA-MM-DD", se ignora una hora que venga después).
// Negativo si `hasta` es anterior; 0 si alguna fecha no es válida.
int diasEntre(std::string_view desde, std::string_view hasta);

// `fecha` ("AAAA-MM-DD") más `dias` días. Vacío si la fecha no es válida.
std::string sumarDias(std::string_view fecha, int dias);

// Validación mínima: algo@algo.algo, sin espacios.
bool esCorreo(std::string_view s);

// Fecha y hora local actual, "AAAA-MM-DD HH:MM:SS".
std::string ahora();

}  // namespace sr::comun
