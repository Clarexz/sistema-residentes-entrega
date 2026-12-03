// Hash de contraseñas (RNF-03): PBKDF2-HMAC-SHA256 con OpenSSL.
// El formato coincide con la tabla usuario (db/migraciones/001_esquema.sql).
#pragma once

#include <string>

namespace sr::mysql {

// Iteraciones para contraseñas nuevas. Cada usuario guarda las suyas, así que subir
// este número solo afecta a las contraseñas que se creen o cambien después.
inline constexpr unsigned int kIteracionesPbkdf2 = 600000;

struct HashContrasena {
    std::string hash;  // 32 bytes en hexadecimal (64 caracteres)
    std::string sal;   // 16 bytes en hexadecimal (32 caracteres)
    unsigned int iteraciones = kIteracionesPbkdf2;
};

// Nueva sal aleatoria y su hash.
HashContrasena generarHash(const std::string& contrasena,
                           unsigned int iteraciones = kIteracionesPbkdf2);

// Compara en tiempo constante contra un hash guardado.
bool verificarContrasena(const std::string& contrasena, const HashContrasena& guardado);

}  // namespace sr::mysql
