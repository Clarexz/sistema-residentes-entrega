// MySqlAlumnos (RF-03). Mismas reglas y mensajes que MockAlumnos.
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

namespace {

constexpr const char* kColumnas = "matricula, nombre, carrera, correo, telefono";

Alumno leerAlumno(sql::ResultSet& rs) {
    return {texto(rs, "matricula"), texto(rs, "nombre"), texto(rs, "carrera"), texto(rs, "correo"),
            texto(rs, "telefono")};
}

}  // namespace

Result<Pagina<Alumno>> MySqlAlumnos::buscar(const Sesion& s, const Filtro& filtro) {
    if (!permitido(s.rol, Accion::VerAlumnos)) return sinPermiso<Pagina<Alumno>>();
    const Filtro f = normalizarFiltro(filtro);
    return protegido<Pagina<Alumno>>([&]() -> Result<Pagina<Alumno>> {
        const std::string patron = patronLike(f.texto);
        const std::string donde =
            " FROM alumno WHERE matricula LIKE ? OR nombre LIKE ? OR carrera LIKE ?";
        Pagina<Alumno> p;

        auto cuenta = c_->preparar("SELECT COUNT(*)" + donde);
        for (unsigned int i = 1; i <= 3; ++i) cuenta->setString(i, patron);
        std::unique_ptr<sql::ResultSet> rc(cuenta->executeQuery());
        rc->next();
        p.total = rc->getInt64(1);

        auto ps = c_->preparar(std::string("SELECT ") + kColumnas + donde +
                               " ORDER BY nombre, matricula LIMIT ? OFFSET ?");
        for (unsigned int i = 1; i <= 3; ++i) ps->setString(i, patron);
        ps->setInt(4, f.porPagina);
        ps->setInt(5, (f.pagina - 1) * f.porPagina);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) p.elementos.push_back(leerAlumno(*rs));
        return Result<Pagina<Alumno>>::exito(std::move(p));
    });
}

Result<Alumno> MySqlAlumnos::obtener(const Sesion& s, const std::string& matricula) {
    if (!permitido(s.rol, Accion::VerAlumnos)) return sinPermiso<Alumno>();
    return protegido<Alumno>([&]() -> Result<Alumno> {
        auto ps =
            c_->preparar(std::string("SELECT ") + kColumnas + " FROM alumno WHERE matricula = ?");
        ps->setString(1, recortar(matricula));
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        if (!rs->next()) {
            return noEncontrado<Alumno>("No existe un estudiante con ese número de control.");
        }
        return Result<Alumno>::exito(leerAlumno(*rs));
    });
}

Result<Vacio> MySqlAlumnos::guardar(const Sesion& s, const Alumno& entrada) {
    if (!permitido(s.rol, Accion::EditarAlumnos)) return sinPermiso<Vacio>();
    Alumno a = entrada;
    a.matricula = recortar(a.matricula);
    a.nombre = recortar(a.nombre);
    a.carrera = recortar(a.carrera);
    a.correo = recortar(a.correo);
    a.telefono = recortar(a.telefono);
    if (auto m = validarAlumno(a); !m.empty()) return datosInvalidos<Vacio>(m);
    return protegido<Vacio>([&]() -> Result<Vacio> {
        // Alta o cambio según exista la matrícula; usuario_id no se toca aquí.
        auto ps = c_->preparar(
            "INSERT INTO alumno (matricula, nombre, carrera, correo, telefono) "
            "VALUES (?, ?, ?, ?, ?) AS nuevo ON DUPLICATE KEY UPDATE "
            "nombre = nuevo.nombre, carrera = nuevo.carrera, correo = nuevo.correo, "
            "telefono = nuevo.telefono");
        ps->setString(1, a.matricula);
        ps->setString(2, a.nombre);
        ps->setString(3, a.carrera);
        textoONulo(*ps, 4, a.correo);
        textoONulo(*ps, 5, a.telefono);
        ps->executeUpdate();
        return Result<Vacio>::exito({});
    });
}

}  // namespace sr::mysql
