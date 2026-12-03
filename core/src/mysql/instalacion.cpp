#include "mysql/instalacion.h"

#include <openssl/rand.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/conexion.h"
#include "mysql/contrasena.h"

namespace sr::mysql {

namespace fs = std::filesystem;

std::unique_ptr<sql::Connection> conectarComoAdmin(const OpcionesInstalacion& o) {
    sql::ConnectOptionsMap op;
    op["hostName"] = sql::SQLString(o.host);
    op["port"] = o.puerto;
    op["userName"] = sql::SQLString(o.usuarioAdminMySql);
    op["password"] = sql::SQLString(o.contrasenaAdminMySql);
    op["OPT_CHARSET_NAME"] = sql::SQLString("utf8mb4");
    op["OPT_CONNECT_TIMEOUT"] = 5;
    std::unique_ptr<sql::Connection> con(sql::mysql::get_mysql_driver_instance()->connect(op));
    std::unique_ptr<sql::Statement> st(con->createStatement());
    st->execute(
        "SET SESSION sql_mode = 'STRICT_ALL_TABLES,NO_ZERO_DATE,ERROR_FOR_DIVISION_BY_ZERO'");
    return con;
}

namespace {

// Archivos NNN_*.sql de una carpeta, ordenados, con su número.
std::vector<std::pair<int, fs::path>> numerados(const fs::path& carpeta) {
    std::vector<std::pair<int, fs::path>> r;
    for (const auto& e : fs::directory_iterator(carpeta)) {
        const std::string nombre = comun::rutaAUtf8(e.path().filename());
        if (e.path().extension() != ".sql" || nombre.size() < 4 || nombre[3] != '_' ||
            !std::all_of(nombre.begin(), nombre.begin() + 3,
                         [](unsigned char c) { return std::isdigit(c); })) {
            continue;
        }
        r.emplace_back(std::stoi(nombre.substr(0, 3)), e.path());
    }
    std::sort(r.begin(), r.end());
    return r;
}

std::string contrasenaAleatoria() {
    unsigned char bytes[24];
    if (RAND_bytes(bytes, sizeof bytes) != 1) throw std::runtime_error("RAND_bytes falló");
    static constexpr char kHex[] = "0123456789abcdef";
    std::string r;
    for (unsigned char b : bytes) {
        r += kHex[b >> 4];
        r += kHex[b & 0x0f];
    }
    return r;
}

std::string validarOpciones(const OpcionesInstalacion& o) {
    if (!esIdentificadorSeguro(o.base)) {
        return "El nombre de la base solo puede tener letras, dígitos y guion bajo.";
    }
    if (!esIdentificadorSeguro(o.usuarioApp)) {
        return "El usuario de la app solo puede tener letras, dígitos y guion bajo.";
    }
    std::error_code ec;
    if (o.carpetaDb.empty() ||
        !fs::is_directory(comun::rutaDesdeUtf8(o.carpetaDb) / "migraciones", ec)) {
        return "No se encontró la carpeta db/ con las migraciones.";
    }
    return {};
}

// Aplica las migraciones que aún no están en la tabla migracion. Regresa sus números.
std::vector<int> aplicarPendientes(sql::Connection& con, const OpcionesInstalacion& o) {
    std::set<int> aplicadas;
    std::unique_ptr<sql::Statement> st(con.createStatement());
    {
        auto ps = std::unique_ptr<sql::PreparedStatement>(con.prepareStatement(
            "SELECT 1 FROM information_schema.tables WHERE table_schema = ? AND "
            "table_name = 'migracion'"));
        ps->setString(1, o.base);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (rs->next()) {
            rs.reset();
            std::unique_ptr<sql::ResultSet> m(st->executeQuery("SELECT numero FROM migracion"));
            while (m->next()) aplicadas.insert(m->getInt(1));
        }
    }
    std::vector<int> nuevas;
    for (const auto& [numero, ruta] :
         numerados(comun::rutaDesdeUtf8(o.carpetaDb) / "migraciones")) {
        if (aplicadas.count(numero)) continue;
        aplicarArchivo(con, comun::rutaAUtf8(ruta));
        nuevas.push_back(numero);
    }
    return nuevas;
}

}  // namespace

bool esIdentificadorSeguro(const std::string& nombre) {
    if (nombre.empty() || nombre.size() > 32) return false;
    return std::all_of(nombre.begin(), nombre.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_';
    });
}

std::vector<std::string> sentenciasDe(const std::string& script) {
    std::vector<std::string> r;
    std::string sentencia, linea;
    std::istringstream lineas(script);
    while (std::getline(lineas, linea)) {
        if (comun::recortar(linea).rfind("--", 0) == 0) continue;
        sentencia += linea + "\n";
        auto fin = linea.find_last_not_of(" \t\r");
        if (fin != std::string::npos && linea[fin] == ';') {
            r.push_back(std::move(sentencia));
            sentencia.clear();
        }
    }
    if (!comun::recortar(sentencia).empty()) r.push_back(std::move(sentencia));
    return r;
}

void aplicarArchivo(sql::Connection& con, const std::string& rutaUtf8) {
    std::ifstream in(comun::rutaDesdeUtf8(rutaUtf8), std::ios::binary);
    if (!in) throw std::runtime_error("No se pudo leer " + rutaUtf8);
    std::stringstream contenido;
    contenido << in.rdbuf();
    std::unique_ptr<sql::Statement> st(con.createStatement());
    for (const auto& s : sentenciasDe(contenido.str())) st->execute(s);
}

Result<Vacio> escribirConfig(const Config& c, const std::string& rutaUtf8) {
    const fs::path ruta = comun::rutaDesdeUtf8(rutaUtf8);
    std::error_code ec;
    if (ruta.has_parent_path()) fs::create_directories(ruta.parent_path(), ec);
    std::ofstream out(ruta, std::ios::binary | std::ios::trunc);
    if (!out) return Result<Vacio>::error(codigo::kArchivo, "No se pudo escribir config.ini.");
    out << "; Generado por sr_base. Contiene la contraseña de MySQL de la app: no lo compartas.\n"
        << "[backend]\nmodo=" << (c.modo == Config::Modo::MySql ? "mysql" : "mock") << "\n\n"
        << "[mysql]\nhost=" << c.host << "\npuerto=" << c.puerto << "\nbase=" << c.base
        << "\nusuario=" << c.usuario << "\ncontrasena=" << c.contrasena << "\n\n"
        << "[documentos]\ncarpeta=" << c.carpetaDocumentos << "\n";
    out.close();
    if (!out) return Result<Vacio>::error(codigo::kArchivo, "No se pudo escribir config.ini.");
    return Result<Vacio>::exito({});
}

Result<std::vector<int>> migrar(const OpcionesInstalacion& o) {
    using R = Result<std::vector<int>>;
    if (auto m = validarOpciones(o); !m.empty()) return R::error(codigo::kDatosInvalidos, m);
    return protegido<std::vector<int>>([&]() -> R {
        auto con = conectarComoAdmin(o);
        con->setSchema(o.base);
        return R::exito(aplicarPendientes(*con, o));
    });
}

Result<ResultadoInstalacion> instalar(const OpcionesInstalacion& o) {
    using R = Result<ResultadoInstalacion>;
    if (auto m = validarOpciones(o); !m.empty()) return R::error(codigo::kDatosInvalidos, m);
    if (o.rutaConfig.empty()) {
        return R::error(codigo::kDatosInvalidos, "Indica dónde se escribe config.ini.");
    }
    if (o.carpetaDocumentos.empty()) {
        return R::error(codigo::kDatosInvalidos, "Indica la carpeta de documentos.");
    }
    if (!o.contrasenaAdmin.empty()) {
        if (auto m = comun::validarContrasena(o.contrasenaAdmin); !m.empty()) {
            return R::error(codigo::kDatosInvalidos, "Administrador inicial: " + m);
        }
    }
    std::error_code ec;
    fs::create_directories(comun::rutaDesdeUtf8(o.carpetaDocumentos), ec);
    if (ec) return R::error(codigo::kArchivo, "No se pudo crear la carpeta de documentos.");

    return protegido<ResultadoInstalacion>([&]() -> R {
        ResultadoInstalacion r;
        auto con = conectarComoAdmin(o);
        std::unique_ptr<sql::Statement> st(con->createStatement());

        // Nombres ya validados con esIdentificadorSeguro; la contraseña es hexadecimal
        // generada aquí. Las sentencias de cuentas no admiten parámetros '?'.
        const std::string base = "`" + o.base + "`";
        const std::string cuenta = "'" + o.usuarioApp + "'@'localhost'";
        const std::string contrasenaApp = contrasenaAleatoria();
        st->execute("CREATE DATABASE IF NOT EXISTS " + base +
                    " CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_ai_ci");
        st->execute("CREATE USER IF NOT EXISTS " + cuenta + " IDENTIFIED BY '" + contrasenaApp +
                    "'");
        st->execute("ALTER USER " + cuenta + " IDENTIFIED BY '" + contrasenaApp + "'");
        st->execute("GRANT SELECT, INSERT, UPDATE, DELETE ON " + base + ".* TO " + cuenta);

        // config.ini se escribe en cuanto cambia la contraseña de la app: si algo falla
        // después, la app sigue entrando y basta con volver a correr la instalación.
        r.config.modo = Config::Modo::MySql;
        r.config.host = o.host;
        r.config.puerto = o.puerto;
        r.config.base = o.base;
        r.config.usuario = o.usuarioApp;
        r.config.contrasena = contrasenaApp;
        r.config.carpetaDocumentos = o.carpetaDocumentos;
        if (auto w = escribirConfig(r.config, o.rutaConfig); !w.ok) {
            return R::error(w.codigo, w.mensaje);
        }

        con->setSchema(o.base);
        r.migracionesAplicadas = aplicarPendientes(*con, o);
        const fs::path semillas = comun::rutaDesdeUtf8(o.carpetaDb) / "semillas";
        if (fs::is_directory(semillas, ec)) {
            for (const auto& [numero, ruta] : numerados(semillas)) {
                if (numero < 900) aplicarArchivo(*con, comun::rutaAUtf8(ruta));
            }
        }

        std::unique_ptr<sql::ResultSet> hay(
            st->executeQuery("SELECT 1 FROM usuario WHERE rol = 'administrador' LIMIT 1"));
        const bool hayAdmin = hay->next();
        hay.reset();
        if (!hayAdmin) {
            if (auto m = comun::validarContrasena(o.contrasenaAdmin); !m.empty()) {
                return R::error(codigo::kDatosInvalidos, "Administrador inicial: " + m);
            }
            const std::string usuario = comun::recortar(o.usuarioAdmin);
            if (usuario.empty()) {
                return R::error(codigo::kDatosInvalidos,
                                "Escribe el usuario del administrador inicial.");
            }
            const HashContrasena h = generarHash(o.contrasenaAdmin);
            std::unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
                "INSERT INTO usuario (usuario, hash_contrasena, sal, iteraciones, nombre, rol) "
                "VALUES (?, ?, ?, ?, ?, 'administrador')"));
            ps->setString(1, usuario);
            ps->setString(2, h.hash);
            ps->setString(3, h.sal);
            ps->setUInt(4, h.iteraciones);
            ps->setString(5, comun::recortar(o.nombreAdmin));
            ps->executeUpdate();
            r.adminCreado = true;
        }

        return R::exito(std::move(r));
    });
}

}  // namespace sr::mysql
