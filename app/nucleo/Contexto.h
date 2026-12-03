#pragma once
// Lo que toda pantalla necesita: el backend, la sesión del usuario y el periodo vigente.
#include <QDate>
#include <QString>
#include <memory>

#include "Conversion.h"
#include "sr/api.h"

struct Contexto {
    std::shared_ptr<sr::Backend> backend;
    sr::Sesion sesion;
    QDate hoy = QDate::currentDate();
    // Periodo vigente: lo da el backend (IPanelService::periodos, contrato v3) al abrir la sesión.
    // Si no hay ninguno registrado, se calcula por la fecha.
    QString periodo = conv::periodoDe(QDate::currentDate());

    std::string periodoStd() const { return conv::s(periodo); }
    bool puede(sr::Accion a) const { return sr::permitido(sesion.rol, a); }
    bool esAsesor() const {
        return sesion.rol == sr::Rol::AsesorInterno || sesion.rol == sr::Rol::AsesorExterno;
    }
};

// Pantallas a las que se puede ir desde cualquier parte (tarjetas, botones "Ver más").
enum class Pantalla { Inicio, Seguimiento, Fechas, Estudiantes, Banco, Asesores, Reportes, Usuarios };

// Filtro con el que se abre Seguimiento desde Inicio.
struct DestinoSeguimiento {
    sr::EstadoSeguimiento estado = sr::EstadoSeguimiento::Todos;
    int64_t residenciaId = 0;  // seleccionar esta residencia al abrir
    bool soloAtrasados = false;
};
