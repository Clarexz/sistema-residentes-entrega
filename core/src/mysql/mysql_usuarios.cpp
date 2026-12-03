// MySqlAuth y MySqlUsuarios (RF-01, RF-02). Mismas reglas y mensajes que el mock.
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/contrasena.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

const char* rolABase(Rol r) {
    switch (r) {
        case Rol::Administrador:
            return "administrador";
        case Rol::Coordinacion:
            return "coordinacion";
        case Rol::AsesorInterno:
            return "asesor_interno";
        case Rol::AsesorExterno:
            return "asesor_externo";
        case Rol::Alumno:
            return "alumno";
    }
    return "alumno";
}

Rol rolDeBase(const std::string& s) {
    if (s == "administrador") return Rol::Administrador;
    if (s == "coordinacion") return Rol::Coordinacion;
    if (s == "asesor_interno") return Rol::AsesorInterno;
    if (s == "asesor_externo") return Rol::AsesorExterno;
    return Rol::Alumno;  // el rol con menos permisos si llega algo inesperado
}

namespace {

Result<Sesion> credencialesIncorrectas() {
    return Result<Sesion>::error(codigo::kCredenciales, "Usuario o contraseña incorrectos.");
}

Result<Sesion> cuentaBloqueada(bool recien) {
    return Result<Sesion>::error(
        codigo::kCuentaBloqueada,
        std::string(recien ? "La cuenta se bloqueó" : "La cuenta está bloqueada") +
            " por demasiados intentos fallidos. Pide al administrador que restablezca tu "
            "contraseña.");
}

// Hash de relleno para que un usuario inexistente tarde lo mismo que uno real
// y no se pueda adivinar qué usuarios existen midiendo el tiempo.
const HashContrasena& hashDeRelleno() {
    static const HashContrasena h = generarHash("relleno-sin-uso");
    return h;
}

Usuario leerUsuario(sql::ResultSet& rs) {
    Usuario u;
    u.id = rs.getInt64("id");
    u.usuario = texto(rs, "usuario");
    u.nombre = texto(rs, "nombre");
    u.rol = rolDeBase(texto(rs, "rol"));
    u.activo = rs.getBoolean("activo");
    return u;
}

bool existeUsuario(Conexion& c, int64_t id) {
    auto ps = c.preparar("SELECT 1 FROM usuario WHERE id = ?");
    ps->setInt64(1, id);
    std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
    return rs->next();
}

}  // namespace

// --- RF-01 -----------------------------------------------------------------

Result<Sesion> MySqlAuth::iniciarSesion(const std::string& usuario, const std::string& contrasena) {
    return protegido<Sesion>([&]() -> Result<Sesion> {
        auto ps = c_->preparar(
            "SELECT u.id, u.usuario, u.nombre, u.rol, u.activo, u.hash_contrasena, u.sal, "
            "u.iteraciones, u.intentos_fallidos, a.id AS asesor_id FROM usuario u "
            "LEFT JOIN asesor a ON a.usuario_id = u.id WHERE u.usuario = ?");
        ps->setString(1, recortar(usuario));
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) {
            verificarContrasena(contrasena, hashDeRelleno());
            return credencialesIncorrectas();
        }
        // Se leen todas las columnas de una vez, antes de ejecutar otra consulta.
        Sesion sesion{rs->getInt64("id"), texto(*rs, "usuario"), texto(*rs, "nombre"),
                      rolDeBase(texto(*rs, "rol")), id(*rs, "asesor_id")};
        const bool activo = rs->getBoolean("activo");
        HashContrasena guardado{texto(*rs, "hash_contrasena"), texto(*rs, "sal"),
                                rs->getUInt("iteraciones")};
        const auto intentos = static_cast<int>(rs->getUInt("intentos_fallidos"));
        rs.reset();
        if (intentos >= kIntentosAntesDeBloquear) return cuentaBloqueada(false);

        if (!verificarContrasena(contrasena, guardado)) {
            auto up = c_->preparar(
                "UPDATE usuario SET intentos_fallidos = intentos_fallidos + 1 WHERE id = ?");
            up->setInt64(1, sesion.usuarioId);
            up->executeUpdate();
            if (intentos + 1 >= kIntentosAntesDeBloquear) return cuentaBloqueada(true);
            return credencialesIncorrectas();
        }
        if (!activo) {
            return Result<Sesion>::error(codigo::kCredenciales,
                                         "La cuenta está desactivada. Habla con el administrador.");
        }
        if (intentos > 0) {
            auto up = c_->preparar("UPDATE usuario SET intentos_fallidos = 0 WHERE id = ?");
            up->setInt64(1, sesion.usuarioId);
            up->executeUpdate();
        }
        return Result<Sesion>::exito(std::move(sesion));
    });
}

Result<Vacio> MySqlAuth::cambiarContrasena(const Sesion& s, const std::string& actual,
                                           const std::string& nueva) {
    return protegido<Vacio>([&]() -> Result<Vacio> {
        auto ps = c_->preparar(
            "SELECT hash_contrasena, sal, iteraciones FROM usuario WHERE id = ? AND activo = 1");
        ps->setInt64(1, s.usuarioId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) return noEncontrado<Vacio>("No se encontró tu usuario.");
        HashContrasena guardado{texto(*rs, "hash_contrasena"), texto(*rs, "sal"),
                                rs->getUInt("iteraciones")};
        if (!verificarContrasena(actual, guardado)) {
            return Result<Vacio>::error(codigo::kCredenciales,
                                        "La contraseña actual no es correcta.");
        }
        if (auto m = validarContrasena(nueva); !m.empty()) return datosInvalidos<Vacio>(m);
        auto h = generarHash(nueva);
        auto up = c_->preparar(
            "UPDATE usuario SET hash_contrasena = ?, sal = ?, iteraciones = ? WHERE id = ?");
        up->setString(1, h.hash);
        up->setString(2, h.sal);
        up->setUInt(3, h.iteraciones);
        up->setInt64(4, s.usuarioId);
        up->executeUpdate();
        return Result<Vacio>::exito({});
    });
}

// --- RF-02 -----------------------------------------------------------------

Result<Pagina<Usuario>> MySqlUsuarios::buscar(const Sesion& s, const Filtro& filtro) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<Pagina<Usuario>>();
    const Filtro f = normalizarFiltro(filtro);
    return protegido<Pagina<Usuario>>([&]() -> Result<Pagina<Usuario>> {
        // La intercalación utf8mb4_0900_ai_ci ignora acentos y mayúsculas, igual que el mock.
        const std::string patron = patronLike(f.texto);
        Pagina<Usuario> p;

        auto cuenta =
            c_->preparar("SELECT COUNT(*) FROM usuario WHERE usuario LIKE ? OR nombre LIKE ?");
        cuenta->setString(1, patron);
        cuenta->setString(2, patron);
        std::unique_ptr<sql::ResultSet> rc(cuenta->executeQuery());
        rc->next();
        p.total = rc->getInt64(1);

        auto ps = c_->preparar(
            "SELECT id, usuario, nombre, rol, activo FROM usuario "
            "WHERE usuario LIKE ? OR nombre LIKE ? ORDER BY nombre, id LIMIT ? OFFSET ?");
        ps->setString(1, patron);
        ps->setString(2, patron);
        ps->setInt(3, f.porPagina);
        ps->setInt(4, (f.pagina - 1) * f.porPagina);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) p.elementos.push_back(leerUsuario(*rs));
        return Result<Pagina<Usuario>>::exito(std::move(p));
    });
}

Result<int64_t> MySqlUsuarios::guardar(const Sesion& s, const Usuario& entrada,
                                       const std::string& contrasenaInicial) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<int64_t>();
    Usuario u = entrada;
    u.usuario = recortar(u.usuario);
    u.nombre = recortar(u.nombre);
    if (auto m = validarUsuario(u); !m.empty()) return datosInvalidos<int64_t>(m);

    return protegido<int64_t>([&]() -> Result<int64_t> {
        auto dup = c_->preparar("SELECT 1 FROM usuario WHERE usuario = ? AND id <> ?");
        dup->setString(1, u.usuario);
        dup->setInt64(2, u.id);
        std::unique_ptr<sql::ResultSet> rd(dup->executeQuery());
        if (rd->next()) {
            return Result<int64_t>::error(codigo::kDuplicado, "Ese nombre de usuario ya existe.");
        }

        if (u.id == 0) {
            if (auto m = validarContrasena(contrasenaInicial); !m.empty()) {
                return datosInvalidos<int64_t>(m);
            }
            auto h = generarHash(contrasenaInicial);
            auto ps = c_->preparar(
                "INSERT INTO usuario (usuario, hash_contrasena, sal, iteraciones, nombre, rol, "
                "activo) VALUES (?, ?, ?, ?, ?, ?, ?)");
            ps->setString(1, u.usuario);
            ps->setString(2, h.hash);
            ps->setString(3, h.sal);
            ps->setUInt(4, h.iteraciones);
            ps->setString(5, u.nombre);
            ps->setString(6, rolABase(u.rol));
            ps->setBoolean(7, u.activo);
            ps->executeUpdate();
            return Result<int64_t>::exito(c_->ultimoId());
        }

        if (!existeUsuario(*c_, u.id)) return noEncontrado<int64_t>("No se encontró el usuario.");
        if (u.id == s.usuarioId && (!u.activo || u.rol != Rol::Administrador)) {
            return datosInvalidos<int64_t>("No puedes quitarte tu propio acceso de administrador.");
        }
        auto ps = c_->preparar(
            "UPDATE usuario SET usuario = ?, nombre = ?, rol = ?, activo = ? WHERE id = ?");
        ps->setString(1, u.usuario);
        ps->setString(2, u.nombre);
        ps->setString(3, rolABase(u.rol));
        ps->setBoolean(4, u.activo);
        ps->setInt64(5, u.id);
        ps->executeUpdate();
        return Result<int64_t>::exito(u.id);
    });
}

Result<Vacio> MySqlUsuarios::desactivar(const Sesion& s, int64_t usuarioId) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<Vacio>();
    if (usuarioId == s.usuarioId) {
        return datosInvalidos<Vacio>("No puedes desactivar tu propia cuenta.");
    }
    return protegido<Vacio>([&]() -> Result<Vacio> {
        if (!existeUsuario(*c_, usuarioId))
            return noEncontrado<Vacio>("No se encontró el usuario.");
        auto ps = c_->preparar("UPDATE usuario SET activo = 0 WHERE id = ?");
        ps->setInt64(1, usuarioId);
        ps->executeUpdate();
        return Result<Vacio>::exito({});
    });
}

Result<Vacio> MySqlUsuarios::restablecerContrasena(const Sesion& s, int64_t usuarioId,
                                                   const std::string& nueva) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<Vacio>();
    if (auto m = validarContrasena(nueva); !m.empty()) return datosInvalidos<Vacio>(m);
    return protegido<Vacio>([&]() -> Result<Vacio> {
        if (!existeUsuario(*c_, usuarioId))
            return noEncontrado<Vacio>("No se encontró el usuario.");
        auto h = generarHash(nueva);
        // También desbloquea la cuenta.
        auto ps = c_->preparar(
            "UPDATE usuario SET hash_contrasena = ?, sal = ?, iteraciones = ?, "
            "intentos_fallidos = 0 WHERE id = ?");
        ps->setString(1, h.hash);
        ps->setString(2, h.sal);
        ps->setUInt(3, h.iteraciones);
        ps->setInt64(4, usuarioId);
        ps->executeUpdate();
        return Result<Vacio>::exito({});
    });
}

}  // namespace sr::mysql
