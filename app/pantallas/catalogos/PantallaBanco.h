#pragma once
#include "pantallas/catalogos/PantallaCatalogo.h"

// Banco de proyectos (RF-04, RF-15): propuestas F31 y proyectos del periodo, alta y asignación
// de residente con sus asesores (RF-05).
class PantallaBanco : public PantallaCatalogo {
    Q_OBJECT
public:
    explicit PantallaBanco(Contexto* ctx, QWidget* padre = nullptr);

protected:
    void llenar() override;

private:
    void editar(const sr::Proyecto& p, bool nuevo);
    void asignar(const sr::Proyecto& p);
};
