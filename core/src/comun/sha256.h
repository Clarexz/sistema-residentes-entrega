// SHA-256 sin dependencias externas (RNF-11: huella de cada documento cargado).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace sr::comun {

// Huella en hexadecimal (64 caracteres, minúsculas) de un bloque de bytes.
std::string sha256(std::string_view datos);

// Huella de un archivo completo. std::nullopt si no se pudo leer.
std::optional<std::string> sha256Archivo(const std::string& ruta);

}  // namespace sr::comun
