#pragma once
#include <QWidget>

#include "nucleo/Contexto.h"

// Base de todas las pantallas: recibe el contexto, se recarga al mostrarse y puede pedir a la
// ventana principal que navegue a otra pantalla.
class PantallaBase : public QWidget {
    Q_OBJECT
public:
    PantallaBase(Contexto* ctx, QWidget* padre = nullptr) : QWidget(padre), ctx_(ctx) {}
    // Vuelve a leer los datos del backend. La ventana la llama cada vez que se muestra.
    virtual void recargar() = 0;

signals:
    void irA(Pantalla p);
    void abrirSeguimiento(DestinoSeguimiento d);
    // Algo cambió (un estado, un alta): la ventana refresca contadores del menú.
    void datosCambiaron();
    // Mensaje corto en la barra inferior ("Documento aprobado").
    void aviso(const QString& texto);

protected:
    // Búsqueda global (RF-14) para el encabezado; al elegir un resultado navega a su pantalla.
    class Buscador* crearBuscador(const QString& placeholder);

    Contexto* ctx_;
};
