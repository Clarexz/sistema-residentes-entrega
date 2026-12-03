#pragma once
#include "pantallas/PantallaBase.h"

class QTableWidget;
class QLabel;
class QPushButton;

// Reportes (RF-17): cuatro reportes del periodo, vista en tabla y exportación a CSV.
class PantallaReportes : public PantallaBase {
    Q_OBJECT
public:
    explicit PantallaReportes(Contexto* ctx, QWidget* padre = nullptr);
    void recargar() override;

private:
    void abrir(sr::TipoReporte t);
    void exportar();

    QTableWidget* tabla_;
    QLabel* titulo_;
    QLabel* sub_;
    QPushButton* exportar_;
    QList<QPushButton*> tarjetas_;
    sr::TablaReporte actual_;
    sr::TipoReporte tipo_ = sr::TipoReporte::Avances;
};
