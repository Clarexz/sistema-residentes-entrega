#include "mysql/contrasena.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <cstdio>
#include <stdexcept>
#include <vector>

namespace sr::mysql {
namespace {

constexpr int kBytesSal = 16;
constexpr int kBytesHash = 32;

std::string aHex(const unsigned char* p, size_t n) {
    std::string r;
    r.reserve(n * 2);
    char buf[3];
    for (size_t i = 0; i < n; ++i) {
        std::snprintf(buf, sizeof buf, "%02x", p[i]);
        r += buf;
    }
    return r;
}

std::vector<unsigned char> deHex(const std::string& hex) {
    std::vector<unsigned char> r;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        r.push_back(static_cast<unsigned char>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    }
    return r;
}

std::vector<unsigned char> pbkdf2(const std::string& contrasena,
                                  const std::vector<unsigned char>& sal, unsigned int iteraciones) {
    std::vector<unsigned char> salida(kBytesHash);
    if (PKCS5_PBKDF2_HMAC(contrasena.data(), static_cast<int>(contrasena.size()), sal.data(),
                          static_cast<int>(sal.size()), static_cast<int>(iteraciones), EVP_sha256(),
                          kBytesHash, salida.data()) != 1) {
        throw std::runtime_error("PBKDF2 falló");
    }
    return salida;
}

}  // namespace

HashContrasena generarHash(const std::string& contrasena, unsigned int iteraciones) {
    std::vector<unsigned char> sal(kBytesSal);
    if (RAND_bytes(sal.data(), kBytesSal) != 1) throw std::runtime_error("RAND_bytes falló");
    auto h = pbkdf2(contrasena, sal, iteraciones);
    return {aHex(h.data(), h.size()), aHex(sal.data(), sal.size()), iteraciones};
}

bool verificarContrasena(const std::string& contrasena, const HashContrasena& guardado) {
    auto esperado = deHex(guardado.hash);
    if (esperado.size() != kBytesHash || guardado.iteraciones == 0) return false;
    auto calculado = pbkdf2(contrasena, deHex(guardado.sal), guardado.iteraciones);
    return CRYPTO_memcmp(calculado.data(), esperado.data(), kBytesHash) == 0;
}

}  // namespace sr::mysql
