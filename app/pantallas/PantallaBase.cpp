#include "pantallas/PantallaBase.h"

#include "widgets/Buscador.h"

Buscador* PantallaBase::crearBuscador(const QString& placeholder) {
    auto* b = new Buscador(ctx_, placeholder, this);
    connect(b, &Buscador::elegido, this, [this](const sr::ResultadoBusqueda& r) {
        using T = sr::ResultadoBusqueda::Tipo;
        switch (r.tipo) {
            case T::Alumno: {
                // Si tiene residencia, se abre su expediente; si no, su ficha de estudiante.
                auto res = ctx_->backend->residencias->porAlumno(ctx_->sesion, r.id);
                if (res.ok && !res.valor.empty()) {
                    emit abrirSeguimiento({sr::EstadoSeguimiento::Todos, res.valor.back().id, false});
                } else {
                    emit irA(Pantalla::Estudiantes);
                }
                break;
            }
            case T::Proyecto: emit irA(Pantalla::Banco); break;
            case T::Asesor: emit irA(Pantalla::Asesores); break;
            case T::Documento: emit irA(Pantalla::Seguimiento); break;
        }
    });
    return b;
}
