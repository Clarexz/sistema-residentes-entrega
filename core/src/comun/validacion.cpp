#include "comun/validacion.h"

#include <algorithm>
#include <cctype>

#include "comun/texto.h"

namespace sr::comun {
namespace {

bool vacio(const std::string& s) { return recortar(s).empty(); }

bool soloAlfanumerico(const std::string& s) {
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c) != 0; });
}

}  // namespace

std::string validarContrasena(const std::string& contrasena) {
    if (static_cast<int>(contrasena.size()) < kLargoMinimoContrasena) {
        return "La contraseña debe tener al menos 8 caracteres.";
    }
    return {};
}

std::string validarUsuario(const Usuario& u) {
    if (vacio(u.usuario)) return "Escribe el nombre de usuario.";
    if (u.usuario.find_first_of(" \t") != std::string::npos) {
        return "El nombre de usuario no puede tener espacios.";
    }
    if (u.usuario.size() > 50) return "El nombre de usuario es demasiado largo (máximo 50).";
    if (vacio(u.nombre)) return "Escribe el nombre de la persona.";
    return {};
}

std::string validarAlumno(const Alumno& a) {
    // Número de control del TecNM: 8 dígitos, a veces con una letra al inicio (p. ej. C, B).
    const std::string m = recortar(a.matricula);
    if (m.empty()) return "Escribe el número de control.";
    if (m.size() < 8 || m.size() > 10 || !soloAlfanumerico(m)) {
        return "El número de control debe tener de 8 a 10 letras o números, sin espacios.";
    }
    if (vacio(a.nombre)) return "Escribe el nombre del estudiante.";
    if (vacio(a.carrera)) return "Selecciona la carrera.";
    if (!vacio(a.correo) && !esCorreo(a.correo)) return "El correo no tiene un formato válido.";
    return {};
}

std::string validarAsesor(const Asesor& a) {
    if (vacio(a.nombre)) return "Escribe el nombre del asesor.";
    if (a.tipo == TipoAsesor::Interno && vacio(a.numEmpleado)) {
        return "Escribe el número de empleado del asesor interno.";
    }
    if (a.tipo == TipoAsesor::Externo && vacio(a.departamento)) {
        return "Escribe la empresa del asesor externo.";
    }
    if (!vacio(a.correo) && !esCorreo(a.correo)) return "El correo no tiene un formato válido.";
    return {};
}

std::string validarProyecto(const Proyecto& p) {
    if (vacio(p.clave)) return "Escribe la clave del proyecto.";
    if (vacio(p.titulo)) return "Escribe el título del proyecto.";
    if (vacio(p.periodo)) return "Selecciona el periodo.";
    return {};
}

std::string validarResidencia(const Residencia& r) {
    if (vacio(r.matricula)) return "Selecciona al estudiante.";
    if (r.proyectoId <= 0) return "Selecciona el proyecto.";
    if (vacio(r.periodo)) return "Selecciona el periodo.";
    return {};
}

std::string validarFecha(const FechaActividad& f) {
    if (vacio(f.tipo)) return "Selecciona el tipo de fecha (entrega, evaluación, actividad...).";
    if (!esFechaIso(f.fecha)) return "La fecha no es válida (formato AAAA-MM-DD).";
    if (f.residenciaId == 0 && vacio(f.periodo)) {
        return "Una fecha general necesita el periodo al que pertenece.";
    }
    if (vacio(f.descripcion)) return "Escribe una descripción de la fecha.";
    if (f.numeroEvaluacion < 0 || f.numeroEvaluacion > 3) {
        return "La evaluación que cierra debe ser la 1.ª, 2.ª o 3.ª.";
    }
    if (f.tipoDocumentoId < 0) return "El formato de la fecha no es válido.";
    return {};
}

std::string validarCuentaDeAsesor(TipoAsesor tipo, Rol rol) {
    const Rol esperado = tipo == TipoAsesor::Interno ? Rol::AsesorInterno : Rol::AsesorExterno;
    if (rol != esperado) {
        return tipo == TipoAsesor::Interno
                   ? "La cuenta de un asesor interno debe tener el rol Asesor interno."
                   : "La cuenta de un asesor externo debe tener el rol Asesor externo.";
    }
    return {};
}

std::string validarEvaluacion(const Evaluacion& e) {
    if (e.residenciaId <= 0) return "Selecciona la residencia a evaluar.";
    if (e.numero < 1 || e.numero > 3) return "La evaluación debe ser la 1.ª, 2.ª o 3.ª.";
    if (e.asesorId <= 0) return "Selecciona el asesor que califica.";
    if (e.calificacion < kCalificacionMinima || e.calificacion > kCalificacionMaxima) {
        return "La calificación debe estar entre 0 y 100.";
    }
    return {};
}

std::string validarCambioEstado(EstadoDoc actual, EstadoDoc nuevo,
                                const std::string& observaciones) {
    if (actual == EstadoDoc::Completado) {
        return "El documento ya está completado y no puede cambiar de estado.";
    }
    if (nuevo == EstadoDoc::Pendiente) {
        return "Un documento entregado no puede regresar a pendiente.";
    }
    if (nuevo == actual) return "El documento ya está en ese estado.";
    if (nuevo == EstadoDoc::Entregado) {
        return "El estado Entregado se asigna solo al subir el archivo.";
    }
    if (actual == EstadoDoc::ConCorrecciones) {
        return "El documento tiene correcciones: se debe subir una versión nueva.";
    }
    if (nuevo == EstadoDoc::ConCorrecciones && vacio(observaciones)) {
        return "Escribe qué debe corregirse en el documento.";
    }
    return {};
}

Filtro normalizarFiltro(const Filtro& f) {
    Filtro r = f;
    r.texto = recortar(f.texto);
    r.pagina = std::max(1, f.pagina);
    r.porPagina = std::clamp(f.porPagina, 1, 200);
    return r;
}

const char* nombreEstado(EstadoDoc e) {
    switch (e) {
        case EstadoDoc::Pendiente:
            return "Pendiente";
        case EstadoDoc::Entregado:
            return "Entregado";
        case EstadoDoc::EnRevision:
            return "En revisión";
        case EstadoDoc::ConCorrecciones:
            return "Con correcciones";
        case EstadoDoc::Completado:
            return "Completado";
    }
    return "";
}

const char* nombreRol(Rol r) {
    switch (r) {
        case Rol::Administrador:
            return "Administrador";
        case Rol::Coordinacion:
            return "Coordinación";
        case Rol::AsesorInterno:
            return "Asesor interno";
        case Rol::AsesorExterno:
            return "Asesor externo";
        case Rol::Alumno:
            return "Alumno";
    }
    return "";
}

}  // namespace sr::comun
