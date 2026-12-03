#include "comun/texto.h"

#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <optional>

namespace sr::comun {

std::filesystem::path rutaDesdeUtf8(const std::string& ruta) {
    return std::filesystem::path(std::u8string(ruta.begin(), ruta.end()));
}

std::string rutaAUtf8(const std::filesystem::path& ruta) {
    auto u8 = ruta.u8string();
    return std::string(u8.begin(), u8.end());
}

std::string recortar(std::string_view s) {
    size_t ini = 0, fin = s.size();
    while (ini < fin && std::isspace(static_cast<unsigned char>(s[ini]))) ++ini;
    while (fin > ini && std::isspace(static_cast<unsigned char>(s[fin - 1]))) --fin;
    return std::string(s.substr(ini, fin - ini));
}

std::string normalizar(std::string_view s) {
    std::string r;
    r.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            // Latin-1 suplementario en UTF-8: C3 80..C3 BF.
            // a minúscula
            auto d = static_cast<unsigned char>(static_cast<unsigned char>(s[i + 1]) | 0x20);
            char base = 0;
            switch (d) {
                case 0xA0:
                case 0xA1:
                case 0xA2:
                case 0xA3:
                case 0xA4:
                    base = 'a';
                    break;
                case 0xA8:
                case 0xA9:
                case 0xAA:
                case 0xAB:
                    base = 'e';
                    break;
                case 0xAC:
                case 0xAD:
                case 0xAE:
                case 0xAF:
                    base = 'i';
                    break;
                case 0xB2:
                case 0xB3:
                case 0xB4:
                case 0xB5:
                case 0xB6:
                    base = 'o';
                    break;
                case 0xB9:
                case 0xBA:
                case 0xBB:
                case 0xBC:
                    base = 'u';
                    break;
                case 0xB1:
                    base = 'n';
                    break;
                default:
                    break;
            }
            if (base) {
                r += base;
                ++i;
                continue;
            }
        }
        r += static_cast<char>(std::tolower(c));
    }
    return r;
}

bool contiene(std::string_view pajar, std::string_view aguja) {
    if (aguja.empty()) return true;
    return normalizar(pajar).find(normalizar(aguja)) != std::string::npos;
}

bool esFechaIso(std::string_view s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9}) {
        if (!std::isdigit(static_cast<unsigned char>(s[static_cast<size_t>(i)]))) return false;
    }
    int anio = std::stoi(std::string(s.substr(0, 4)));
    int mes = std::stoi(std::string(s.substr(5, 2)));
    int dia = std::stoi(std::string(s.substr(8, 2)));
    if (mes < 1 || mes > 12 || dia < 1) return false;
    static constexpr int kDias[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool bisiesto = (anio % 4 == 0 && anio % 100 != 0) || anio % 400 == 0;
    int max = kDias[mes - 1] + (mes == 2 && bisiesto ? 1 : 0);
    return dia <= max;
}

namespace {

std::optional<std::chrono::sys_days> diaDe(std::string_view s) {
    s = s.substr(0, 10);
    if (!esFechaIso(s)) return std::nullopt;
    std::chrono::year_month_day f{
        std::chrono::year{std::stoi(std::string(s.substr(0, 4)))},
        std::chrono::month{static_cast<unsigned>(std::stoi(std::string(s.substr(5, 2))))},
        std::chrono::day{static_cast<unsigned>(std::stoi(std::string(s.substr(8, 2))))}};
    return std::chrono::sys_days{f};
}

}  // namespace

int diasEntre(std::string_view desde, std::string_view hasta) {
    auto a = diaDe(desde), b = diaDe(hasta);
    if (!a || !b) return 0;
    return static_cast<int>((*b - *a).count());
}

std::string sumarDias(std::string_view fecha, int dias) {
    auto d = diaDe(fecha);
    if (!d) return {};
    std::chrono::year_month_day f{*d + std::chrono::days{dias}};
    char buf[11];
    std::snprintf(buf, sizeof buf, "%04d-%02u-%02u", static_cast<int>(f.year()),
                  static_cast<unsigned>(f.month()), static_cast<unsigned>(f.day()));
    return buf;
}

bool esCorreo(std::string_view s) {
    if (s.find_first_of(" \t\r\n") != std::string_view::npos) return false;
    auto arroba = s.find('@');
    if (arroba == 0 || arroba == std::string_view::npos) return false;
    if (s.find('@', arroba + 1) != std::string_view::npos) return false;
    auto punto = s.find('.', arroba + 2);
    return punto != std::string_view::npos && punto + 1 < s.size();
}

std::string ahora() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[20];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &tm);
    return buf;
}

}  // namespace sr::comun
