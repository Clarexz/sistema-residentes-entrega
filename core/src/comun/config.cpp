// sr::cargarConfig: lee config.ini (contrato v2). Lo usan los dos modos.
#include <fstream>
#include <map>

#include "comun/texto.h"
#include "sr/api.h"

namespace sr {

Result<Config> cargarConfig(const std::string& rutaIni) {
    using R = Result<Config>;
    std::ifstream in(comun::rutaDesdeUtf8(rutaIni));
    if (!in) return R::error(codigo::kArchivo, "No se encontró el archivo de configuración.");

    // "seccion.clave" -> valor
    std::map<std::string, std::string> v;
    std::string linea, seccion;
    bool primera = true;
    while (std::getline(in, linea)) {
        if (primera && linea.rfind("\xEF\xBB\xBF", 0) == 0) linea.erase(0, 3);  // BOM de Notepad
        primera = false;
        const std::string l = comun::recortar(linea);
        if (l.empty() || l[0] == ';' || l[0] == '#') continue;
        if (l.front() == '[' && l.back() == ']') {
            seccion = comun::normalizar(comun::recortar(l.substr(1, l.size() - 2)));
            continue;
        }
        const auto igual = l.find('=');
        if (igual == std::string::npos) continue;
        v[seccion + "." + comun::normalizar(comun::recortar(l.substr(0, igual)))] =
            comun::recortar(l.substr(igual + 1));
    }

    Config c;
    auto leer = [&](const char* clave, std::string& destino) {
        if (auto it = v.find(clave); it != v.end()) destino = it->second;
    };
    if (auto it = v.find("backend.modo"); it != v.end()) {
        const std::string modo = comun::normalizar(it->second);
        if (modo == "mock")
            c.modo = Config::Modo::Mock;
        else if (modo == "mysql")
            c.modo = Config::Modo::MySql;
        else
            return R::error(codigo::kDatosInvalidos, "En config.ini, modo debe ser mock o mysql.");
    }
    leer("mysql.host", c.host);
    leer("mysql.base", c.base);
    leer("mysql.usuario", c.usuario);
    leer("mysql.contrasena", c.contrasena);
    leer("documentos.carpeta", c.carpetaDocumentos);
    if (auto it = v.find("mysql.puerto"); it != v.end()) {
        const std::string& p = it->second;
        int puerto = 0;
        bool valido = !p.empty() && p.size() <= 5;
        for (char ch : p) {
            if (ch < '0' || ch > '9')
                valido = false;
            else
                puerto = puerto * 10 + (ch - '0');
        }
        if (!valido || puerto < 1 || puerto > 65535) {
            return R::error(codigo::kDatosInvalidos,
                            "En config.ini, puerto debe ser un número entre 1 y 65535.");
        }
        c.puerto = puerto;
    }
    return R::exito(std::move(c));
}

}  // namespace sr
