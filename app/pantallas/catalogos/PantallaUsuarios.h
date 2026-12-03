#pragma once
#include "pantallas/catalogos/PantallaCatalogo.h"

// Usuarios (RF-02, solo Administrador): alta, cambio, desactivar y restablecer contraseña.
class PantallaUsuarios : public PantallaCatalogo {
    Q_OBJECT
public:
    explicit PantallaUsuarios(Contexto* ctx, QWidget* padre = nullptr);

protected:
    void llenar() override;

private:
    void editar(const sr::Usuario& u, bool nuevo);
    void restablecer(const sr::Usuario& u);
};
