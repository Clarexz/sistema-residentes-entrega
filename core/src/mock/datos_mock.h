// Datos en memoria que comparten todos los servicios Mock*.
// Se pierden al cerrar la aplicación: solo sirven para construir y probar la interfaz.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "sr/api.h"

namespace sr::mock {

struct UsuarioMock {
    Usuario datos;
    std::string contrasena;  // en claro: solo existe en memoria, nunca en disco
    int intentosFallidos = 0;
};

struct DatosMock {
    std::vector<UsuarioMock> usuarios;
    std::vector<Alumno> alumnos;
    std::vector<Asesor> asesores;
    std::vector<Proyecto> proyectos;
    std::vector<Residencia> residencias;
    std::vector<FechaActividad> fechas;
    std::vector<TipoDocumento> tiposDocumento;
    std::vector<EntregaDocumento> entregas;
    std::map<int64_t, std::string> rutaDeEntrega;  // entregaId -> ruta del archivo
    std::vector<CambioEstado> cambios;
    std::vector<Evaluacion> evaluaciones;
    int64_t siguienteId = 1000;  // ids nuevos; los de ejemplo son menores

    int64_t nuevoId() { return siguienteId++; }

    UsuarioMock* usuario(int64_t id);
    Alumno* alumno(const std::string& matricula);
    Asesor* asesor(int64_t id);
    Proyecto* proyecto(int64_t id);
    Residencia* residencia(int64_t id);
    TipoDocumento* tipo(int64_t id);
    EntregaDocumento* entrega(int64_t id);
    // Asesor ligado al usuario de la sesión, 0 si no tiene.
    int64_t asesorDeUsuario(int64_t usuarioId) const;
};

// Datos de ejemplo realistas: 5 usuarios (uno por rol), alumnos de Industrial y TIC,
// asesores internos y externos, proyectos, residencias, fechas y entregas.
std::shared_ptr<DatosMock> crearDatosDeEjemplo();

// Arma un Backend con todos los servicios Mock* sobre los mismos datos.
std::shared_ptr<Backend> crearBackendMock(std::shared_ptr<DatosMock> datos);

// Paginación en memoria.
template <class T>
Pagina<T> paginar(const std::vector<T>& todos, const Filtro& f) {
    Pagina<T> p;
    p.total = static_cast<int64_t>(todos.size());
    size_t ini = static_cast<size_t>(f.pagina - 1) * static_cast<size_t>(f.porPagina);
    for (size_t i = ini; i < todos.size() && i < ini + static_cast<size_t>(f.porPagina); ++i) {
        p.elementos.push_back(todos[i]);
    }
    return p;
}

}  // namespace sr::mock
