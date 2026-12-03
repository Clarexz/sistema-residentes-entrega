#pragma once
// Base de las pantallas de catálogo (Estudiantes, Banco, Asesores, Fechas, Reportes, Usuarios):
// encabezado con búsqueda global, una barra con filtro de texto, selectores tipo píldora y la
// acción principal, y debajo una lista de tarjetas horizontales que se desplaza sola.
#include <QList>

#include "pantallas/PantallaBase.h"

class QButtonGroup;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

class PantallaCatalogo : public PantallaBase {
    Q_OBJECT
public:
    PantallaCatalogo(Contexto* ctx, const QString& titulo, const QString& explicacion, QWidget* padre = nullptr);
    void recargar() override;

protected:
    // Cada pantalla llena `lista()` con sus filas. `texto()` es el filtro escrito.
    virtual void llenar() = 0;

    QVBoxLayout* lista() const { return lista_; }
    QString texto() const;
    // Píldoras exclusivas (p. ej. "Todos / Interno / Externo"). Regresa el valor elegido con valorPildora().
    void agregarPildoras(const QList<std::pair<QString, QString>>& opciones);
    QString valorPildora() const { return pildora_; }
    void ponerAccion(QPushButton* b);
    void ponerConteo(const QString& t);
    void filtroVisible(bool v);

    // Fila horizontal: iniciales o ícono, título, detalle, columnas de datos y botones.
    QWidget* fila(QWidget* lado, const QString& titulo, const QString& detalle,
                  const QList<std::pair<QString, QString>>& datos, const QList<QWidget*>& acciones,
                  QWidget* estado = nullptr);
    void vacio(const QString& titulo, const QString& sub);

private:
    QLineEdit* filtro_;
    QHBoxLayout* barra_;
    QButtonGroup* grupo_ = nullptr;
    QString pildora_;
    QLabel* conteo_;
    QVBoxLayout* lista_;
};
