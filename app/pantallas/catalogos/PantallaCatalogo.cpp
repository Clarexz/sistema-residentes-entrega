#include "pantallas/catalogos/PantallaCatalogo.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

#include "nucleo/Estilo.h"
#include "nucleo/Iconos.h"
#include "widgets/Buscador.h"
#include "widgets/Widgets.h"

PantallaCatalogo::PantallaCatalogo(Contexto* ctx, const QString& titulo, const QString& explicacion, QWidget* padre)
    : PantallaBase(ctx, padre) {
    auto* raiz = new QVBoxLayout(this);
    raiz->setContentsMargins(0, 0, 0, 0);
    raiz->setSpacing(18);
    raiz->addWidget(ui::encabezado(titulo, explicacion, crearBuscador("Buscar alumno, proyecto o documento"), this));

    auto* caja = new QFrame(this);
    caja->setProperty("rol", "barraCatalogo");
    caja->setAttribute(Qt::WA_StyledBackground);
    ui::sombra(caja);
    barra_ = new QHBoxLayout(caja);
    barra_->setContentsMargins(14, 10, 14, 10);
    barra_->setSpacing(12);
    filtro_ = new QLineEdit(caja);
    filtro_->setProperty("rol", "filtro");
    filtro_->setPlaceholderText("Filtrar esta lista");
    filtro_->addAction(iconos::icono("search", estilo::kTexto2, 16), QLineEdit::LeadingPosition);
    filtro_->setClearButtonEnabled(true);
    filtro_->setMinimumWidth(260);
    barra_->addWidget(filtro_);
    barra_->addStretch(1);
    raiz->addWidget(caja);

    auto* espera = new QTimer(this);
    espera->setSingleShot(true);
    espera->setInterval(200);
    connect(filtro_, &QLineEdit::textChanged, espera, qOverload<>(&QTimer::start));
    connect(espera, &QTimer::timeout, this, &PantallaCatalogo::recargar);

    conteo_ = ui::etiqueta("", "conteo", this);
    raiz->addWidget(conteo_);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* cont = new QWidget;
    cont->setProperty("rol", "fondo");
    lista_ = new QVBoxLayout(cont);
    lista_->setContentsMargins(0, 0, 10, 10);
    lista_->setSpacing(12);
    scroll->setWidget(cont);
    raiz->addWidget(scroll, 1);
}

QString PantallaCatalogo::texto() const { return filtro_->text().trimmed(); }

void PantallaCatalogo::filtroVisible(bool v) { filtro_->setVisible(v); }

void PantallaCatalogo::recargar() {
    ui::limpiar(lista_);
    llenar();
    lista_->addStretch(1);
    int ancho = 0;
    QList<QWidget*> columnas;
    for (auto* c : lista_->parentWidget()->findChildren<QWidget*>())
        if (c->property("colAcciones").toBool()) {
            columnas << c;
            ancho = qMax(ancho, c->minimumWidth());
        }
    for (auto* c : columnas) {
        if (ancho > 0) c->setFixedWidth(ancho);
        else c->hide();
    }
}

void PantallaCatalogo::agregarPildoras(const QList<std::pair<QString, QString>>& opciones) {
    auto* marco = new QFrame;
    marco->setProperty("rol", "pildoras");
    marco->setAttribute(Qt::WA_StyledBackground);
    auto* h = new QHBoxLayout(marco);
    h->setContentsMargins(4, 4, 4, 4);
    h->setSpacing(4);
    grupo_ = new QButtonGroup(this);
    bool primera = true;
    for (const auto& [t, v] : opciones) {
        auto* b = new QPushButton(t, marco);
        b->setProperty("rol", "pildora");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        grupo_->addButton(b);
        h->addWidget(b);
        const QString val = v;
        connect(b, &QPushButton::clicked, this, [this, val] {
            pildora_ = val;
            recargar();
        });
        if (primera) {
            b->setChecked(true);
            pildora_ = v;
            primera = false;
        }
    }
    barra_->insertWidget(1, marco);
}

void PantallaCatalogo::ponerAccion(QPushButton* b) { barra_->addWidget(b); }
void PantallaCatalogo::ponerConteo(const QString& t) { conteo_->setText(t); }

QWidget* PantallaCatalogo::fila(QWidget* lado, const QString& titulo, const QString& detalle,
                                const QList<std::pair<QString, QString>>& datos, const QList<QWidget*>& acciones,
                                QWidget* estado) {
    auto* w = new QFrame;
    w->setProperty("rol", "filaCatalogo");
    w->setAttribute(Qt::WA_StyledBackground);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(18, 16, 18, 16);
    h->setSpacing(18);
    if (lado) {
        lado->setParent(w);
        h->addWidget(lado, 0, Qt::AlignVCenter);
    }
    auto* v = new QVBoxLayout;
    v->setSpacing(2);
    v->addWidget(ui::etiqueta(titulo, "fuerte", w));
    if (!detalle.isEmpty()) v->addWidget(ui::etiqueta(detalle, "sub", w));
    auto* tw = new QWidget(w);
    tw->setLayout(v);
    tw->setMinimumWidth(180);
    h->addWidget(tw, 3);
    for (const auto& [eti, val] : datos) {
        auto* d = new QVBoxLayout;
        d->setSpacing(1);
        d->addWidget(ui::etiqueta(eti, "min", w));
        d->addWidget(ui::etiqueta(val.isEmpty() ? QStringLiteral("—") : val, "dato", w));
        auto* dw = new QWidget(w);
        dw->setLayout(d);
        h->addWidget(dw, 2);
    }
    if (estado) {
        estado->setParent(w);
        auto* ew = new QWidget(w);
        ew->setFixedWidth(130);
        auto* el = new QHBoxLayout(ew);
        el->setContentsMargins(0, 0, 0, 0);
        el->addWidget(estado);
        el->addStretch(1);
        h->addWidget(ew);
    }
    // Las acciones van en una columna de ancho común a toda la lista (la iguala recargar()), para que los
    // datos de cada fila queden alineados aunque unas filas tengan más botones que otras.
    auto* aw = new QWidget(w);
    aw->setProperty("colAcciones", true);
    auto* al = new QHBoxLayout(aw);
    al->setContentsMargins(0, 0, 0, 0);
    al->setSpacing(8);
    al->addStretch(1);
    for (auto* a : acciones) {
        a->setParent(aw);
        al->addWidget(a);
    }
    aw->setMinimumWidth(aw->sizeHint().width());
    h->addWidget(aw);
    return w;
}

void PantallaCatalogo::vacio(const QString& titulo, const QString& sub) {
    lista_->addWidget(new ui::Tarjeta(titulo, sub));
}
