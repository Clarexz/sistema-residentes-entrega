#pragma once
#include "pantallas/catalogos/PantallaCatalogo.h"

// Estudiantes (RF-03): consulta, alta y cambio.
class PantallaEstudiantes : public PantallaCatalogo {
    Q_OBJECT
public:
    explicit PantallaEstudiantes(Contexto* ctx, QWidget* padre = nullptr);

protected:
    void llenar() override;

private:
    void editar(const sr::Alumno& a, bool nuevo);
};
