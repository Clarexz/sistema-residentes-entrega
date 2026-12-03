// sr_base: crea o pone al día la base del Sistema Residentes (fase 4).
// Lo corre el instalador, o el técnico desde una terminal. Ver docs/manual-tecnico.md.
//
//   sr_base instalar --db <carpeta db> --config <config.ini> --documentos <carpeta>
//                    [--host localhost] [--puerto 3306] [--base sistema_residentes]
//                    [--usuario-mysql root] [--admin admin] [--usuario-app sr_app]
//   sr_base migrar   --db <carpeta db> [--host ...] [--puerto ...] [--base ...]
//                    [--usuario-mysql root]
//   sr_base respaldar --config <config.ini> --destino <carpeta> [--mysqldump <ruta>]
//                    [--conservar 30]
//   sr_base restaurar --config <config.ini> --respaldo <carpeta> [--usuario-mysql root]
//
// Las contraseñas no van en la línea de comandos (quedarían en el historial):
//   SR_MYSQL_CONTRASENA  la de la cuenta de MySQL con permisos (root); respaldar no la
//                        necesita: usa el usuario de la app de config.ini
//   SR_ADMIN_CONTRASENA  la del administrador inicial del sistema (solo instalar)
// Si una no está definida, se lee una línea de la entrada estándar (en la terminal, o en
// orden desde un archivo: así las pasa el instalador, ver installer/setup.iss).
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>

#include "mysql/instalacion.h"
#include "mysql/respaldo.h"

namespace {

int uso() {
    std::cerr << "Uso:\n"
                 "  sr_base instalar --db <carpeta> --config <config.ini> --documentos <carpeta>"
                 " [--host H] [--puerto N] [--base B] [--usuario-mysql U] [--admin U]"
                 " [--usuario-app U]\n"
                 "  sr_base migrar --db <carpeta> [--host H] [--puerto N] [--base B]"
                 " [--usuario-mysql U]\n"
                 "  sr_base respaldar --config <config.ini> --destino <carpeta>"
                 " [--mysqldump <ruta>] [--conservar N]\n"
                 "  sr_base restaurar --config <config.ini> --respaldo <carpeta>"
                 " [--usuario-mysql U]\n"
                 "Contraseñas: SR_MYSQL_CONTRASENA y SR_ADMIN_CONTRASENA (o se piden).\n";
    return 2;
}

std::string secreto(const char* variable, const char* pregunta) {
    if (const char* v = std::getenv(variable)) return v;
    std::cout << pregunta << ": " << std::flush;
    std::string r;
    std::getline(std::cin, r);
    // El instalador manda las contraseñas en un archivo UTF-8 (con BOM y fin de línea CRLF).
    static bool primera = true;
    if (primera && r.rfind("\xEF\xBB\xBF", 0) == 0) r.erase(0, 3);
    primera = false;
    if (!r.empty() && r.back() == '\r') r.pop_back();
    if (!std::cin.good()) std::cout << '\n';
    return r;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return uso();
    const std::string comando = argv[1];
    std::map<std::string, std::string> a;
    for (int i = 2; i < argc; ++i) {
        std::string clave = argv[i];
        if (clave.rfind("--", 0) != 0 || i + 1 >= argc) return uso();
        a[clave.substr(2)] = argv[++i];
    }

    sr::mysql::OpcionesInstalacion o;
    auto leer = [&](const char* clave, std::string& destino) {
        if (auto it = a.find(clave); it != a.end()) destino = it->second;
    };
    leer("db", o.carpetaDb);
    leer("config", o.rutaConfig);
    leer("documentos", o.carpetaDocumentos);
    leer("host", o.host);
    leer("base", o.base);
    leer("usuario-mysql", o.usuarioAdminMySql);
    leer("admin", o.usuarioAdmin);
    leer("usuario-app", o.usuarioApp);
    if (auto it = a.find("puerto"); it != a.end()) {
        try {
            o.puerto = std::stoi(it->second);
        } catch (...) {
            return uso();
        }
    }

    if (comando == "instalar") {
        o.contrasenaAdminMySql = secreto(
            "SR_MYSQL_CONTRASENA", ("Contraseña de MySQL para " + o.usuarioAdminMySql).c_str());
        o.contrasenaAdmin =
            secreto("SR_ADMIN_CONTRASENA",
                    ("Contraseña del administrador '" + o.usuarioAdmin + "'").c_str());
        auto r = sr::mysql::instalar(o);
        if (!r.ok) {
            std::cerr << "Error (" << r.codigo << "): " << r.mensaje << '\n';
            return 1;
        }
        std::cout << "Base " << o.base
                  << " lista. Migraciones aplicadas: " << r.valor.migracionesAplicadas.size()
                  << ". "
                  << (r.valor.adminCreado ? "Administrador creado." : "Ya había administrador.")
                  << "\nconfig.ini escrito en " << o.rutaConfig << '\n';
        return 0;
    }
    if (comando == "migrar") {
        o.contrasenaAdminMySql = secreto(
            "SR_MYSQL_CONTRASENA", ("Contraseña de MySQL para " + o.usuarioAdminMySql).c_str());
        auto r = sr::mysql::migrar(o);
        if (!r.ok) {
            std::cerr << "Error (" << r.codigo << "): " << r.mensaje << '\n';
            return 1;
        }
        std::cout << "Migraciones aplicadas: " << r.valor.size() << '\n';
        return 0;
    }
    if (comando == "respaldar" || comando == "restaurar") {
        std::string rutaConfig;
        leer("config", rutaConfig);
        auto config = sr::cargarConfig(rutaConfig);
        if (!config.ok) {
            std::cerr << "Error (" << config.codigo << "): " << config.mensaje << '\n';
            return 1;
        }
        if (comando == "respaldar") {
            sr::mysql::OpcionesRespaldo r;
            r.config = config.valor;
            leer("destino", r.destino);
            leer("mysqldump", r.mysqldump);
            if (auto it = a.find("conservar"); it != a.end()) {
                try {
                    r.conservar = std::stoi(it->second);
                } catch (...) {
                    return uso();
                }
            }
            auto res = sr::mysql::respaldar(r);
            if (!res.ok) {
                std::cerr << "Error (" << res.codigo << "): " << res.mensaje << '\n';
                return 1;
            }
            std::cout << "Respaldo en " << res.valor.carpeta << " (" << res.valor.bytesBase
                      << " bytes de base, " << res.valor.documentos << " documentos). "
                      << "Respaldos viejos borrados: " << res.valor.borrados << '\n';
            return 0;
        }
        sr::mysql::OpcionesRestauracion r;
        r.config = config.valor;
        leer("respaldo", r.respaldo);
        leer("usuario-mysql", r.usuarioAdminMySql);
        r.contrasenaAdminMySql = secreto(
            "SR_MYSQL_CONTRASENA", ("Contraseña de MySQL para " + r.usuarioAdminMySql).c_str());
        auto res = sr::mysql::restaurar(r);
        if (!res.ok) {
            std::cerr << "Error (" << res.codigo << "): " << res.mensaje << '\n';
            return 1;
        }
        std::cout << "Base restaurada desde " << r.respaldo << ".\n";
        if (!res.valor.documentosAnteriores.empty()) {
            std::cout << "Los documentos que había quedaron en " << res.valor.documentosAnteriores
                      << '\n';
        }
        return 0;
    }
    return uso();
}
