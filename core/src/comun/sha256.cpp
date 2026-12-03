// Implementación directa de FIPS 180-4. Se evita OpenSSL aquí para que el
// backend simulado no dependa de nada y la huella sea idéntica en mock y MySQL.
#include "comun/sha256.h"

#include <array>
#include <cstdio>
#include <fstream>

#include "comun/texto.h"

namespace sr::comun {
namespace {

constexpr std::array<uint32_t, 64> kK = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

constexpr uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

class Sha256 {
public:
    void agregar(const unsigned char* p, size_t n) {
        for (size_t i = 0; i < n; ++i) {
            bloque_[usados_++] = p[i];
            if (usados_ == 64) {
                procesar();
                usados_ = 0;
            }
        }
        bits_ += static_cast<uint64_t>(n) * 8;
    }

    std::string terminar() {
        const uint64_t bits = bits_;
        const unsigned char uno = 0x80;
        const unsigned char cero = 0x00;
        agregar(&uno, 1);
        while (usados_ != 56) agregar(&cero, 1);
        unsigned char largo[8];
        for (int i = 0; i < 8; ++i) largo[i] = static_cast<unsigned char>(bits >> (56 - 8 * i));
        agregar(largo, 8);

        std::string hex;
        hex.reserve(64);
        char buf[9];
        for (uint32_t v : h_) {
            std::snprintf(buf, sizeof buf, "%08x", v);
            hex += buf;
        }
        return hex;
    }

private:
    void procesar() {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t{bloque_[4 * i]} << 24) | (uint32_t{bloque_[4 * i + 1]} << 16) |
                   (uint32_t{bloque_[4 * i + 2]} << 8) | uint32_t{bloque_[4 * i + 3]};
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3];
        uint32_t e = h_[4], f = h_[5], g = h_[6], h = h_[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ (~e & g);
            uint32_t t1 = h + s1 + ch + kK[i] + w[i];
            uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = s0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h_[0] += a;
        h_[1] += b;
        h_[2] += c;
        h_[3] += d;
        h_[4] += e;
        h_[5] += f;
        h_[6] += g;
        h_[7] += h;
    }

    std::array<uint32_t, 8> h_ = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                  0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    unsigned char bloque_[64] = {};
    size_t usados_ = 0;
    uint64_t bits_ = 0;
};

}  // namespace

std::string sha256(std::string_view datos) {
    Sha256 s;
    s.agregar(reinterpret_cast<const unsigned char*>(datos.data()), datos.size());
    return s.terminar();
}

std::optional<std::string> sha256Archivo(const std::string& ruta) {
    std::ifstream in(rutaDesdeUtf8(ruta), std::ios::binary);
    if (!in) return std::nullopt;
    Sha256 s;
    char buf[64 * 1024];
    while (in.read(buf, sizeof buf) || in.gcount() > 0) {
        s.agregar(reinterpret_cast<const unsigned char*>(buf), static_cast<size_t>(in.gcount()));
        if (!in) break;
    }
    if (in.bad()) return std::nullopt;
    return s.terminar();
}

}  // namespace sr::comun
