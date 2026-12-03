#include "mysql/respaldo.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "comun/sha256.h"
#include "comun/texto.h"
#include "mysql/conexion.h"
#include "mysql/contrasena.h"
#include "mysql/instalacion.h"

namespace sr::mysql {

namespace fs = std::filesystem;

namespace {

constexpr const char* kArchivoBase = "base.sql";
constexpr const char* kManifiesto = "respaldo.txt";
constexpr const char* kFinDeMysqldump = "-- Dump completed";

// "2026-11-28 17:05:09" -> "2026-11-28_170509"
std::string marcaDeTiempo() {
    std::string t = comun::ahora();
    std::string r;
    for (char c : t) {
        if (c == ' ')
            r += '_';
        else if (c != ':')
            r += c;
    }
    return r;
}

bool esCarpetaDeRespaldo(const std::string& n) {
    if (n.size() != 17 || n[4] != '-' || n[7] != '-' || n[10] != '_') return false;
    for (size_t i : {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u, 11u, 12u, 13u, 14u, 15u, 16u}) {
        if (n[i] < '0' || n[i] > '9') return false;
    }
    return true;
}

std::string entreComillas(const fs::path& p) { return "\"" + comun::rutaAUtf8(p) + "\""; }

// Ejecuta un comando y regresa su código de salida. En Windows, cmd /c quita las primeras y
// últimas comillas de la línea, así que la línea completa va entre otro par.
int ejecutar(const std::string& comando) {
#ifdef _WIN32
    return std::system(("\"" + comando + "\"").c_str());
#else
    return std::system(comando.c_str());
#endif
}

// Archivo de opciones temporal para que la contraseña no aparezca en la línea de comandos.
class OpcionesCliente {
public:
    explicit OpcionesCliente(const Config& c) {
        ruta_ = fs::temp_directory_path() / ("sr_cliente_" + marcaDeTiempo() + ".cnf");
        std::ofstream out(ruta_, std::ios::trunc);
        auto escapar = [](const std::string& s) {
            std::string r;
            for (char ch : s) {
                if (ch == '\\' || ch == '"') r += '\\';
                r += ch;
            }
            return r;
        };
        out << "[client]\nhost=\"" << escapar(c.host) << "\"\nport=" << c.puerto << "\nuser=\""
            << escapar(c.usuario) << "\"\npassword=\"" << escapar(c.contrasena) << "\"\n";
        out.close();
        std::error_code ec;
        fs::permissions(ruta_, fs::perms::owner_read | fs::perms::owner_write,
                        fs::perm_options::replace, ec);
    }
    ~OpcionesCliente() {
        std::error_code ec;
        fs::remove(ruta_, ec);
    }
    const fs::path& ruta() const { return ruta_; }

private:
    fs::path ruta_;
};

void darPermisoDeEscritura(const fs::path& carpeta) {
    std::error_code ec;
    for (const auto& e : fs::recursive_directory_iterator(carpeta, ec)) {
        fs::permissions(e.path(), fs::perms::owner_write, fs::perm_options::add, ec);
    }
}

int contarArchivos(const fs::path& carpeta) {
    int n = 0;
    std::error_code ec;
    for (const auto& e : fs::recursive_directory_iterator(carpeta, ec)) {
        if (e.is_regular_file()) ++n;
    }
    return n;
}

bool terminaCon(const fs::path& archivo, const std::string& marca) {
    std::ifstream in(archivo, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const auto tam = static_cast<std::streamoff>(in.tellg());
    const std::streamoff leer = std::min<std::streamoff>(tam, 512);
    in.seekg(tam - leer);
    std::string cola(static_cast<size_t>(leer), '\0');
    in.read(cola.data(), leer);
    return cola.find(marca) != std::string::npos;
}

std::map<std::string, std::string> leerManifiesto(const fs::path& p) {
    std::map<std::string, std::string> r;
    std::ifstream in(p);
    std::string linea;
    while (std::getline(in, linea)) {
        auto igual = linea.find('=');
        if (igual != std::string::npos) {
            r[linea.substr(0, igual)] = comun::recortar(linea.substr(igual + 1));
        }
    }
    return r;
}

// Quita los respaldos más viejos y deja `conservar`. Solo toca carpetas con nombre de
// respaldo y su respaldo.txt, para no borrar nada más que haya en el destino.
int rotar(const fs::path& destino, int conservar) {
    std::vector<fs::path> respaldos;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(destino, ec)) {
        if (e.is_directory() && esCarpetaDeRespaldo(comun::rutaAUtf8(e.path().filename())) &&
            fs::exists(e.path() / kManifiesto)) {
            respaldos.push_back(e.path());
        }
    }
    std::sort(respaldos.begin(), respaldos.end());
    int borrados = 0;
    for (size_t i = 0; conservar > 0 && i + static_cast<size_t>(conservar) < respaldos.size();
         ++i) {
        darPermisoDeEscritura(respaldos[i]);
        fs::remove_all(respaldos[i], ec);
        if (!ec) ++borrados;
    }
    return borrados;
}

}  // namespace

Result<Respaldo> respaldar(const OpcionesRespaldo& o) {
    using R = Result<Respaldo>;
    if (!esIdentificadorSeguro(o.config.base)) {
        return R::error(codigo::kDatosInvalidos,
                        "El nombre de la base en config.ini no es válido.");
    }
    if (o.destino.empty()) {
        return R::error(codigo::kDatosInvalidos, "Indica la carpeta de respaldos.");
    }
    const fs::path destino = comun::rutaDesdeUtf8(o.destino);
    fs::path carpeta = destino / marcaDeTiempo();
    std::error_code ec;
    if (fs::exists(carpeta, ec)) carpeta += "b";  // dos respaldos en el mismo segundo
    fs::create_directories(carpeta, ec);
    if (ec) return R::error(codigo::kArchivo, "No se pudo crear la carpeta del respaldo.");

    Respaldo r;
    r.carpeta = comun::rutaAUtf8(carpeta);
    const fs::path base = carpeta / kArchivoBase;
    int salida = 0;
    {
        OpcionesCliente cliente(o.config);
        // --single-transaction: copia consistente de InnoDB sin bloquear la app.
        // --no-tablespaces y --set-gtid-purged=OFF: no piden privilegios que sr_app no tiene.
        const std::string comando = entreComillas(comun::rutaDesdeUtf8(o.mysqldump)) +
                                    " --defaults-extra-file=" + entreComillas(cliente.ruta()) +
                                    " --single-transaction --no-tablespaces --set-gtid-purged=OFF"
                                    " --default-character-set=utf8mb4 --log-error=" +
                                    entreComillas(carpeta / "mysqldump.log") +
                                    " --result-file=" + entreComillas(base) + " " + o.config.base;
        salida = ejecutar(comando);
    }
    if (salida != 0 || !terminaCon(base, kFinDeMysqldump)) {
        return R::error(codigo::kSinConexion,
                        "mysqldump no pudo respaldar la base. El detalle está en " +
                            comun::rutaAUtf8(carpeta / "mysqldump.log") + ".");
    }
    r.bytesBase = static_cast<int64_t>(fs::file_size(base, ec));

    if (!o.config.carpetaDocumentos.empty()) {
        const fs::path docs = comun::rutaDesdeUtf8(o.config.carpetaDocumentos);
        if (fs::is_directory(docs, ec)) {
            fs::copy(docs, carpeta / "documentos", fs::copy_options::recursive, ec);
            if (ec) {
                return R::error(codigo::kArchivo,
                                "No se pudo copiar la carpeta de documentos al respaldo.");
            }
            r.documentos = contarArchivos(carpeta / "documentos");
        }
    }

    auto huella = comun::sha256Archivo(comun::rutaAUtf8(base));
    std::ofstream m(carpeta / kManifiesto, std::ios::trunc);
    m << "fecha=" << comun::ahora() << "\nbase=" << o.config.base << "\nsha256=" << *huella
      << "\nbytes=" << r.bytesBase << "\ndocumentos=" << r.documentos << "\n";
    m.close();
    if (!m) return R::error(codigo::kArchivo, "No se pudo escribir respaldo.txt.");

    r.borrados = rotar(destino, o.conservar);
    return R::exito(std::move(r));
}

Result<Restauracion> restaurar(const OpcionesRestauracion& o) {
    using R = Result<Restauracion>;
    if (!esIdentificadorSeguro(o.config.base) || o.config.base.size() > 40) {
        return R::error(codigo::kDatosInvalidos,
                        "El nombre de la base en config.ini no es válido.");
    }
    const fs::path carpeta = comun::rutaDesdeUtf8(o.respaldo);
    const fs::path base = carpeta / kArchivoBase;
    std::error_code ec;
    if (!fs::is_regular_file(base, ec) || !fs::is_regular_file(carpeta / kManifiesto, ec)) {
        return R::error(codigo::kArchivo, "Esa carpeta no es un respaldo del sistema.");
    }
    const auto manifiesto = leerManifiesto(carpeta / kManifiesto);
    auto huella = comun::sha256Archivo(comun::rutaAUtf8(base));
    auto it = manifiesto.find("sha256");
    if (!huella || it == manifiesto.end() || it->second != *huella) {
        return R::error(codigo::kArchivo,
                        "El respaldo está dañado: base.sql no coincide con su huella.");
    }

    OpcionesInstalacion admin;
    admin.host = o.config.host;
    admin.puerto = o.config.puerto;
    admin.usuarioAdminMySql = o.usuarioAdminMySql;
    admin.contrasenaAdminMySql = o.contrasenaAdminMySql;

    auto r = protegido<Restauracion>([&]() -> R {
        auto con = conectarComoAdmin(admin);
        std::unique_ptr<sql::Statement> st(con->createStatement());
        const std::string real = "`" + o.config.base + "`";
        const std::string temporal = "`" + o.config.base + "_restaurando`";

        // 1. Cargar en una base aparte: si el archivo falla a medias, la real no se toca.
        st->execute("DROP DATABASE IF EXISTS " + temporal);
        st->execute("CREATE DATABASE " + temporal +
                    " CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_ai_ci");
        con->setSchema(o.config.base + "_restaurando");
        aplicarArchivo(*con, comun::rutaAUtf8(base));

        // 2. Cambiar las tablas de la real por las restauradas (RENAME TABLE es atómico).
        st->execute("CREATE DATABASE IF NOT EXISTS " + real +
                    " CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_ai_ci");
        auto tablas = [&](const std::string& esquema) {
            std::unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
                "SELECT table_name FROM information_schema.tables WHERE table_schema = ?"));
            ps->setString(1, esquema);
            std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
            std::vector<std::string> t;
            while (rs->next()) t.push_back(rs->getString(1).asStdString());
            return t;
        };
        const auto restauradas = tablas(o.config.base + "_restaurando");
        if (restauradas.empty()) {
            return R::error(codigo::kArchivo, "El respaldo no trae ninguna tabla.");
        }
        st->execute("SET FOREIGN_KEY_CHECKS = 0");
        for (const auto& t : tablas(o.config.base)) {
            if (!esIdentificadorSeguro(t)) continue;
            st->execute("DROP TABLE " + real + ".`" + t + "`");
        }
        std::string renombrar;
        for (const auto& t : restauradas) {
            if (!esIdentificadorSeguro(t)) {
                return R::error(codigo::kArchivo, "El respaldo trae una tabla desconocida.");
            }
            renombrar += (renombrar.empty() ? "" : ", ") + temporal + ".`" + t + "` TO " + real +
                         ".`" + t + "`";
        }
        st->execute("RENAME TABLE " + renombrar);
        st->execute("SET FOREIGN_KEY_CHECKS = 1");
        st->execute("DROP DATABASE " + temporal);
        return R::exito({});
    });
    if (!r.ok) return r;

    // 3. Documentos: los actuales se apartan y se copian los del respaldo.
    const fs::path respaldoDocs = carpeta / "documentos";
    if (!o.config.carpetaDocumentos.empty() && fs::is_directory(respaldoDocs, ec)) {
        const fs::path docs = comun::rutaDesdeUtf8(o.config.carpetaDocumentos);
        if (fs::exists(docs, ec)) {
            fs::path aparte = docs;
            aparte += ".antes_" + marcaDeTiempo();
            fs::rename(docs, aparte, ec);
            if (ec) {
                return R::error(
                    codigo::kArchivo,
                    "La base se restauró, pero no se pudo apartar la carpeta de "
                    "documentos actual. Ciérrala en el Explorador y vuelve a intentar.");
            }
            r.valor.documentosAnteriores = comun::rutaAUtf8(aparte);
        }
        fs::copy(respaldoDocs, docs, fs::copy_options::recursive, ec);
        if (ec) {
            return R::error(codigo::kArchivo,
                            "La base se restauró, pero no se pudieron copiar los documentos.");
        }
    }
    return r;
}

}  // namespace sr::mysql
