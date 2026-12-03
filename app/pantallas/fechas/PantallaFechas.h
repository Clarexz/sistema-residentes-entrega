#pragma once
#include "pantallas/catalogos/PantallaCatalogo.h"

// Fechas del periodo (RF-06): entregas, evaluaciones y actividades, agrupadas por mes.
class PantallaFechas : public PantallaCatalogo {
    Q_OBJECT
public:
    explicit PantallaFechas(Contexto* ctx, QWidget* padre = nullptr);

protected:
    void llenar() override;

private:
    void editar(const sr::FechaActividad& f, bool nuevo);
};
