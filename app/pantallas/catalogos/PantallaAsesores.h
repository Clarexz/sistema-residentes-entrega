#pragma once
#include "pantallas/catalogos/PantallaCatalogo.h"

// Asesores (RF-05): internos (docentes) y externos (de la empresa).
class PantallaAsesores : public PantallaCatalogo {
    Q_OBJECT
public:
    explicit PantallaAsesores(Contexto* ctx, QWidget* padre = nullptr);

protected:
    void llenar() override;

private:
    void editar(const sr::Asesor& a, bool nuevo);
};
