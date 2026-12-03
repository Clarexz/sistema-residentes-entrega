#pragma once
// Componentes reutilizables del diseño (docs/diseno-interfaz.md). Lo que QSS no puede
// dibujar (barras, iniciales) se pinta con QPainter; lo demás se estiliza con la propiedad "rol".
#include <QColor>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QVector>
#include <functional>
#include <utility>

class QVBoxLayout;
class QHBoxLayout;
class QLayout;

namespace ui {

QLabel* etiqueta(const QString& texto, const char* rol, QWidget* padre = nullptr);
// rol: "prim" (acento), "osc" (marino), "sec" (blanco con borde), "lnk" (texto con flecha).
QPushButton* boton(const QString& texto, const char* rol, const QString& icono = {},
                   QWidget* padre = nullptr);
// Borra todos los elementos de un layout (y sus widgets).
void limpiar(QLayout* layout);
// Sombra suave de las tarjetas de primer nivel (nunca en filas de listas).
void sombra(QWidget* w);

// Tarjeta blanca con encabezado opcional (título 18 + subtítulo) y una acción a la derecha.
class Tarjeta : public QFrame {
    Q_OBJECT
public:
    explicit Tarjeta(const QString& titulo = {}, const QString& sub = {}, QWidget* padre = nullptr);
    QVBoxLayout* cuerpo() const { return cuerpo_; }
    void setAccion(QWidget* w);
    void setTitulo(const QString& titulo, const QString& sub = {});

private:
    QVBoxLayout* cuerpo_;
    QHBoxLayout* cab_;
    QLabel* titulo_;
    QLabel* sub_;
};

// Estado como etiqueta con texto y relleno sólido. clase: ok, rev, obs, pend.
class EtiquetaEstado : public QLabel {
    Q_OBJECT
public:
    EtiquetaEstado(const QString& texto, const QString& clase, QWidget* padre = nullptr);
};

// Círculo con iniciales.
class Iniciales : public QWidget {
    Q_OBJECT
public:
    Iniciales(const QString& texto, int lado, QColor fondo, QColor letra, QWidget* padre = nullptr,
              QColor borde = Qt::transparent);
    QSize sizeHint() const override { return {lado_, lado_}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QString texto_;
    int lado_;
    QColor fondo_, letra_, borde_;
};

// Iniciales encimadas ("LH AM JC +3").
class GrupoIniciales : public QWidget {
    Q_OBJECT
public:
    GrupoIniciales(const QStringList& iniciales, int extra, QWidget* padre = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QStringList ini_;
    int extra_;
};

// Barra sólida en segmentos proporcionales con 3 px de separación. Sin datos: pista punteada.
class BarraSegmentada : public QWidget {
    Q_OBJECT
public:
    explicit BarraSegmentada(QVector<std::pair<int, QColor>> segmentos, QWidget* padre = nullptr);
    QSize sizeHint() const override { return {200, 14}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QVector<std::pair<int, QColor>> seg_;
};

// Tramos de etapas: hechos (marino), actual (acento), pendientes (neutro), con nombre debajo.
class BarraEtapas : public QWidget {
    Q_OBJECT
public:
    BarraEtapas(QStringList etapas, int actual, QWidget* padre = nullptr);
    QSize sizeHint() const override { return {400, 40}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QStringList etapas_;
    int actual_;
};

// Pista de 8 px con relleno proporcional (0–100).
class BarraValor : public QWidget {
    Q_OBJECT
public:
    explicit BarraValor(double valor, QWidget* padre = nullptr);
    QSize sizeHint() const override { return {120, 8}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    double valor_;
};

// Marco que responde al clic (tarjetas de tarea, filas de mes). Cambia el cursor a mano.
class Clicable : public QFrame {
    Q_OBJECT
public:
    explicit Clicable(std::function<void()> alPulsar, QWidget* padre = nullptr);

protected:
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    std::function<void()> alPulsar_;
};

// Ícono dentro de un cuadro redondeado. variante: "", "aviso", "error", "acento".
QWidget* cajaIcono(const QString& icono, const QString& variante, int lado, QWidget* padre);

// Encabezado de pantalla: título 30, explicación y un widget opcional a la derecha.
QWidget* encabezado(const QString& titulo, const QString& explicacion, QWidget* derecha,
                    QWidget* padre);

}  // namespace ui
