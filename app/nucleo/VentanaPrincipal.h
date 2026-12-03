#pragma once
#include <QMainWindow>
#include <QMap>

#include "nucleo/Contexto.h"

class QStackedWidget;
class QPushButton;
class QLabel;
class PantallaBase;
class PantallaSeguimiento;

// Ventana principal: sidebar marino fijo (perfil, módulos según el rol y acceso a OpenKM) y
// las pantallas en un QStackedWidget. Ver docs/diseno-interfaz.md.
class VentanaPrincipal : public QMainWindow {
    Q_OBJECT
public:
    explicit VentanaPrincipal(Contexto ctx, QWidget* parent = nullptr);

    void ir(Pantalla p);
    void abrirSeguimiento(const DestinoSeguimiento& d);
    // Guarda una captura de cada pantalla en `carpeta` (solo para revisar el diseño).
    void capturarTodo(const QString& carpeta);
    // Prueba del panel lateral con eventos sintéticos (se corre dentro de --captura).
    void pruebaPanelLateral();

signals:
    void cerrarSesion();

private:
    QWidget* armarSidebar();
    void agregar(Pantalla p, PantallaBase* w);
    void actualizarContadores();
    void abrirFormatos(QPushButton* origen);
    void cambiarContrasena();

    Contexto ctx_;
    QStackedWidget* pila_;
    QMap<Pantalla, PantallaBase*> pantallas_;
    QMap<Pantalla, QPushButton*> botones_;
    PantallaSeguimiento* seguimiento_ = nullptr;
    QLabel* contadorSeguimiento_ = nullptr;
};
