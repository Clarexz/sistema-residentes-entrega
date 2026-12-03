// Mock* de inicio de sesión, usuarios, alumnos, asesores y proyectos (RF-01 a RF-05, RF-15).
#include <algorithm>

#include "comun/texto.h"
#include "comun/validacion.h"
#include "mock/servicios_mock.h"

namespace sr::mock {

using namespace sr::comun;

// --- RF-01 -----------------------------------------------------------------

Result<Sesion> MockAuth::iniciarSesion(const std::string& usuario, const std::string& contrasena) {
    const std::string nombre = recortar(usuario);
    auto it = std::find_if(d_->usuarios.begin(), d_->usuarios.end(),
                           [&](const UsuarioMock& u) { return u.datos.usuario == nombre; });
    // Mismo mensaje si no existe el usuario o la contraseña está mal: no revelar cuál fue.
    if (it == d_->usuarios.end()) {
        return Result<Sesion>::error(codigo::kCredenciales, "Usuario o contraseña incorrectos.");
    }
    if (it->intentosFallidos >= kIntentosAntesDeBloquear) {
        return Result<Sesion>::error(codigo::kCuentaBloqueada,
                                     "La cuenta está bloqueada por demasiados intentos fallidos. "
                                     "Pide al administrador que restablezca tu contraseña.");
    }
    if (it->contrasena != contrasena) {
        ++it->intentosFallidos;
        if (it->intentosFallidos >= kIntentosAntesDeBloquear) {
            return Result<Sesion>::error(codigo::kCuentaBloqueada,
                                         "La cuenta se bloqueó por demasiados intentos fallidos. "
                                         "Pide al administrador que restablezca tu contraseña.");
        }
        return Result<Sesion>::error(codigo::kCredenciales, "Usuario o contraseña incorrectos.");
    }
    if (!it->datos.activo) {
        return Result<Sesion>::error(codigo::kCredenciales,
                                     "La cuenta está desactivada. Habla con el administrador.");
    }
    it->intentosFallidos = 0;
    return Result<Sesion>::exito({it->datos.id, it->datos.usuario, it->datos.nombre, it->datos.rol,
                                  d_->asesorDeUsuario(it->datos.id)});
}

Result<Vacio> MockAuth::cambiarContrasena(const Sesion& s, const std::string& actual,
                                          const std::string& nueva) {
    UsuarioMock* u = d_->usuario(s.usuarioId);
    if (!u) return noEncontrado<Vacio>("No se encontró tu usuario.");
    if (u->contrasena != actual) {
        return Result<Vacio>::error(codigo::kCredenciales, "La contraseña actual no es correcta.");
    }
    if (auto m = validarContrasena(nueva); !m.empty()) return datosInvalidos<Vacio>(m);
    u->contrasena = nueva;
    return Result<Vacio>::exito({});
}

// --- RF-02 -----------------------------------------------------------------

Result<Pagina<Usuario>> MockUsuarios::buscar(const Sesion& s, const Filtro& filtro) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<Pagina<Usuario>>();
    const Filtro f = normalizarFiltro(filtro);
    std::vector<Usuario> r;
    for (const auto& u : d_->usuarios) {
        if (contiene(u.datos.usuario, f.texto) || contiene(u.datos.nombre, f.texto)) {
            r.push_back(u.datos);
        }
    }
    std::sort(r.begin(), r.end(), [](const Usuario& a, const Usuario& b) {
        return normalizar(a.nombre) < normalizar(b.nombre);
    });
    return Result<Pagina<Usuario>>::exito(paginar(r, f));
}

Result<int64_t> MockUsuarios::guardar(const Sesion& s, const Usuario& entrada,
                                      const std::string& contrasenaInicial) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<int64_t>();
    Usuario u = entrada;
    u.usuario = recortar(u.usuario);
    u.nombre = recortar(u.nombre);
    if (auto m = validarUsuario(u); !m.empty()) return datosInvalidos<int64_t>(m);
    for (const auto& otro : d_->usuarios) {
        if (otro.datos.usuario == u.usuario && otro.datos.id != u.id) {
            return Result<int64_t>::error(codigo::kDuplicado, "Ese nombre de usuario ya existe.");
        }
    }
    if (u.id == 0) {
        if (auto m = validarContrasena(contrasenaInicial); !m.empty()) {
            return datosInvalidos<int64_t>(m);
        }
        u.id = d_->nuevoId();
        d_->usuarios.push_back({u, contrasenaInicial, 0});
        return Result<int64_t>::exito(u.id);
    }
    UsuarioMock* actual = d_->usuario(u.id);
    if (!actual) return noEncontrado<int64_t>("No se encontró el usuario.");
    if (u.id == s.usuarioId && (!u.activo || u.rol != Rol::Administrador)) {
        return datosInvalidos<int64_t>("No puedes quitarte tu propio acceso de administrador.");
    }
    actual->datos = u;  // la contraseña no cambia aquí
    return Result<int64_t>::exito(u.id);
}

Result<Vacio> MockUsuarios::desactivar(const Sesion& s, int64_t usuarioId) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<Vacio>();
    if (usuarioId == s.usuarioId)
        return datosInvalidos<Vacio>("No puedes desactivar tu propia cuenta.");
    UsuarioMock* u = d_->usuario(usuarioId);
    if (!u) return noEncontrado<Vacio>("No se encontró el usuario.");
    u->datos.activo = false;
    return Result<Vacio>::exito({});
}

Result<Vacio> MockUsuarios::restablecerContrasena(const Sesion& s, int64_t usuarioId,
                                                  const std::string& nueva) {
    if (!permitido(s.rol, Accion::AdministrarUsuarios)) return sinPermiso<Vacio>();
    UsuarioMock* u = d_->usuario(usuarioId);
    if (!u) return noEncontrado<Vacio>("No se encontró el usuario.");
    if (auto m = validarContrasena(nueva); !m.empty()) return datosInvalidos<Vacio>(m);
    u->contrasena = nueva;
    u->intentosFallidos = 0;  // también desbloquea la cuenta
    return Result<Vacio>::exito({});
}

// --- RF-03 -----------------------------------------------------------------

Result<Pagina<Alumno>> MockAlumnos::buscar(const Sesion& s, const Filtro& filtro) {
    if (!permitido(s.rol, Accion::VerAlumnos)) return sinPermiso<Pagina<Alumno>>();
    const Filtro f = normalizarFiltro(filtro);
    std::vector<Alumno> r;
    for (const auto& a : d_->alumnos) {
        if (contiene(a.matricula, f.texto) || contiene(a.nombre, f.texto) ||
            contiene(a.carrera, f.texto)) {
            r.push_back(a);
        }
    }
    std::sort(r.begin(), r.end(), [](const Alumno& a, const Alumno& b) {
        return normalizar(a.nombre) < normalizar(b.nombre);
    });
    return Result<Pagina<Alumno>>::exito(paginar(r, f));
}

Result<Alumno> MockAlumnos::obtener(const Sesion& s, const std::string& matricula) {
    if (!permitido(s.rol, Accion::VerAlumnos)) return sinPermiso<Alumno>();
    Alumno* a = d_->alumno(recortar(matricula));
    if (!a) return noEncontrado<Alumno>("No existe un estudiante con ese número de control.");
    return Result<Alumno>::exito(*a);
}

Result<Vacio> MockAlumnos::guardar(const Sesion& s, const Alumno& entrada) {
    if (!permitido(s.rol, Accion::EditarAlumnos)) return sinPermiso<Vacio>();
    Alumno a = entrada;
    a.matricula = recortar(a.matricula);
    a.nombre = recortar(a.nombre);
    a.correo = recortar(a.correo);
    if (auto m = validarAlumno(a); !m.empty()) return datosInvalidos<Vacio>(m);
    if (Alumno* actual = d_->alumno(a.matricula)) {
        *actual = a;
    } else {
        d_->alumnos.push_back(a);
    }
    return Result<Vacio>::exito({});
}

// --- RF-05 -----------------------------------------------------------------

Result<Pagina<Asesor>> MockAsesores::buscar(const Sesion& s, const Filtro& filtro) {
    if (!permitido(s.rol, Accion::VerAsesores)) return sinPermiso<Pagina<Asesor>>();
    const Filtro f = normalizarFiltro(filtro);
    std::vector<Asesor> r;
    for (const auto& a : d_->asesores) {
        if (contiene(a.nombre, f.texto) || contiene(a.numEmpleado, f.texto) ||
            contiene(a.departamento, f.texto)) {
            r.push_back(a);
        }
    }
    std::sort(r.begin(), r.end(), [](const Asesor& a, const Asesor& b) {
        return normalizar(a.nombre) < normalizar(b.nombre);
    });
    return Result<Pagina<Asesor>>::exito(paginar(r, f));
}

Result<Asesor> MockAsesores::obtener(const Sesion& s, int64_t asesorId) {
    if (!permitido(s.rol, Accion::VerAsesores)) return sinPermiso<Asesor>();
    Asesor* a = d_->asesor(asesorId);
    if (!a) return noEncontrado<Asesor>("No se encontró el asesor.");
    return Result<Asesor>::exito(*a);
}

Result<int64_t> MockAsesores::guardar(const Sesion& s, const Asesor& entrada) {
    if (!permitido(s.rol, Accion::EditarAsesores)) return sinPermiso<int64_t>();
    Asesor a = entrada;
    a.nombre = recortar(a.nombre);
    a.numEmpleado = recortar(a.numEmpleado);
    a.correo = recortar(a.correo);
    if (auto m = validarAsesor(a); !m.empty()) return datosInvalidos<int64_t>(m);
    if (a.id != 0 && !d_->asesor(a.id)) return noEncontrado<int64_t>("No se encontró el asesor.");
    if (!a.numEmpleado.empty()) {
        for (const auto& otro : d_->asesores) {
            if (otro.numEmpleado == a.numEmpleado && otro.id != a.id) {
                return Result<int64_t>::error(codigo::kDuplicado,
                                              "Ya existe un asesor con ese número de empleado.");
            }
        }
    }
    if (a.usuarioId != 0) {
        UsuarioMock* cuenta = d_->usuario(a.usuarioId);
        if (!cuenta) return noEncontrado<int64_t>(kCuentaNoExiste);
        if (auto m = validarCuentaDeAsesor(a.tipo, cuenta->datos.rol); !m.empty()) {
            return datosInvalidos<int64_t>(m);
        }
        const int64_t ligado = d_->asesorDeUsuario(a.usuarioId);
        if (ligado != 0 && ligado != a.id) {
            return Result<int64_t>::error(codigo::kDuplicado, kCuentaYaLigada);
        }
    }
    if (a.id == 0) {
        a.id = d_->nuevoId();
        d_->asesores.push_back(a);
        return Result<int64_t>::exito(a.id);
    }
    Asesor* actual = d_->asesor(a.id);
    if (!actual) return noEncontrado<int64_t>("No se encontró el asesor.");
    *actual = a;
    return Result<int64_t>::exito(a.id);
}

// --- RF-04, RF-15 ----------------------------------------------------------

Result<Pagina<Proyecto>> MockProyectos::buscar(const Sesion& s, const Filtro& filtro,
                                               bool soloBanco) {
    if (!permitido(s.rol, Accion::VerProyectos)) return sinPermiso<Pagina<Proyecto>>();
    const Filtro f = normalizarFiltro(filtro);
    std::vector<Proyecto> r;
    for (const auto& p : d_->proyectos) {
        if (soloBanco && !p.enBanco) continue;
        if (contiene(p.clave, f.texto) || contiene(p.titulo, f.texto) ||
            contiene(p.empresa, f.texto) || contiene(p.carreraRequerida, f.texto) ||
            contiene(p.periodo, f.texto)) {
            r.push_back(p);
        }
    }
    std::sort(r.begin(), r.end(),
              [](const Proyecto& a, const Proyecto& b) { return a.clave < b.clave; });
    return Result<Pagina<Proyecto>>::exito(paginar(r, f));
}

Result<Proyecto> MockProyectos::obtener(const Sesion& s, int64_t proyectoId) {
    if (!permitido(s.rol, Accion::VerProyectos)) return sinPermiso<Proyecto>();
    Proyecto* p = d_->proyecto(proyectoId);
    if (!p) return noEncontrado<Proyecto>("No se encontró el proyecto.");
    return Result<Proyecto>::exito(*p);
}

Result<int64_t> MockProyectos::guardar(const Sesion& s, const Proyecto& entrada) {
    if (!permitido(s.rol, Accion::EditarProyectos)) return sinPermiso<int64_t>();
    Proyecto p = entrada;
    p.clave = recortar(p.clave);
    p.titulo = recortar(p.titulo);
    if (auto m = validarProyecto(p); !m.empty()) return datosInvalidos<int64_t>(m);
    if (p.asesorId != 0 && !d_->asesor(p.asesorId)) {
        return noEncontrado<int64_t>("El asesor seleccionado no existe.");
    }
    for (const auto& otro : d_->proyectos) {
        if (otro.clave == p.clave && otro.id != p.id) {
            return Result<int64_t>::error(codigo::kDuplicado,
                                          "Ya existe un proyecto con esa clave.");
        }
    }
    if (p.id == 0) {
        p.id = d_->nuevoId();
        d_->proyectos.push_back(p);
        return Result<int64_t>::exito(p.id);
    }
    Proyecto* actual = d_->proyecto(p.id);
    if (!actual) return noEncontrado<int64_t>("No se encontró el proyecto.");
    *actual = p;
    return Result<int64_t>::exito(p.id);
}

}  // namespace sr::mock
