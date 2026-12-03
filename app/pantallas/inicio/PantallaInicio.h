#pragma once
#include "pantallas/PantallaBase.h"

class QVBoxLayout;
class QLabel;

// Inicio: qué hay que hacer hoy. Tarjetas de tarea, avance por mes, cola de revisión y
// próximas fechas (docs/diseno-interfaz.md, "Inicio de la Coordinadora").
class PantallaInicio : public PantallaBase {
    Q_OBJECT
public:
    explicit PantallaInicio(Contexto* ctx, QWidget* padre = nullptr);
    void recargar() override;

private:
    QWidget* tarjetaTarea(const QString& icono, const QString& variante, int cifra,
                          const QString& unidad, const QString& frase, const QString& pie,
                          const QString& accion, std::function<void()> alPulsar);
    QWidget* avance(const std::vector<sr::AvanceMes>& meses);
    QWidget* cola(const std::vector<sr::ResumenResidencia>& filas, int64_t total);
    QWidget* fechas(const std::vector<sr::FechaActividad>& proximas);

    QLabel* saludo_;
    QLabel* resumen_;
    QVBoxLayout* contenido_;
};
