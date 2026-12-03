#pragma once
#include <QLineEdit>

#include "nucleo/Contexto.h"

class QListWidget;

// Búsqueda global (RF-14). Escribe y aparece una lista con alumnos, proyectos, asesores y
// documentos; al elegir uno emite `elegido`. Ctrl+K le da el foco desde cualquier pantalla.
class Buscador : public QLineEdit {
    Q_OBJECT
public:
    Buscador(Contexto* ctx, const QString& placeholder, QWidget* padre = nullptr);

signals:
    void elegido(sr::ResultadoBusqueda r);

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;

private:
    void buscar();
    void elegir(int fila);

    Contexto* ctx_;
    QListWidget* popup_;
    std::vector<sr::ResultadoBusqueda> resultados_;
};
