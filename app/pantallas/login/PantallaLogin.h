#pragma once
// Pantalla de inicio de sesión (RF-01): panel marino con la marca a la izquierda y el
// formulario sobre blanco a la derecha. Ver docs/diseno-interfaz.md.
#include <QDialog>

#include "sr/api.h"

class QLabel;
class QLineEdit;
class QPushButton;

class PantallaLogin : public QDialog {
    Q_OBJECT
public:
    // `modoDemostracion`: backend simulado; muestra el aviso y los usuarios de prueba.
    PantallaLogin(sr::IAuthService* auth, bool modoDemostracion, QWidget* padre = nullptr);

    // Sesión abierta tras aceptar el diálogo.
    const sr::Sesion& sesion() const { return sesion_; }

private:
    void entrar();
    void actualizarBoton();

    sr::IAuthService* auth_;
    sr::Sesion sesion_;
    QLineEdit* usuario_;
    QLineEdit* contrasena_;
    QPushButton* entrar_;
    QLabel* error_;
};
