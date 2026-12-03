#include "widgets/Widgets.h"

#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

#include "nucleo/Estilo.h"
#include "nucleo/Iconos.h"

using namespace estilo;

namespace ui {

QLabel* etiqueta(const QString& texto, const char* rol, QWidget* padre) {
    auto* l = new QLabel(texto, padre);
    l->setProperty("rol", rol);
    // Solo los textos largos se parten en renglones; en los cortos (cifras, títulos) el ajuste
    // de línea hace que Qt calcule mal la altura y se encimen.
    static const QStringList largos{"sub", "subSeccion", "subPantalla", "fraseTarea", "pasoTexto", "pasoTitulo",
                                    "cita", "okmTexto", "subLista", "error", "errorCaja", "min", "fuerte",
                                    "tituloSeccion", "queLista", "queListaAtr", "perfilRol", "dato", "turno",
                                    "evAviso", "evTexto", "pasoArchNombre", "pasoArchDato"};
    l->setWordWrap(largos.contains(QString::fromLatin1(rol)));
    l->setTextFormat(Qt::AutoText);
    return l;
}

QPushButton* boton(const QString& texto, const char* rol, const QString& icono, QWidget* padre) {
    auto* b = new QPushButton(texto, padre);
    b->setProperty("rol", rol);
    b->setCursor(Qt::PointingHandCursor);
    const QString r = rol;
    if (!icono.isEmpty()) {
        const QColor c = r == "osc" ? QColor(Qt::white) : kMarino;
        b->setIcon(iconos::icono(icono, c, 16));
        b->setIconSize({16, 16});
    }
    if (r == "lnk") {
        b->setIcon(iconos::icono("arrow-right", kMarino, 15));
        b->setLayoutDirection(Qt::RightToLeft);  // flecha a la derecha del texto
        b->setIconSize({15, 15});
    }
    return b;
}

void limpiar(QLayout* layout) {
    if (!layout) return;
    while (QLayoutItem* it = layout->takeAt(0)) {
        if (QWidget* w = it->widget()) {
            // Se oculta y se saca ya del layout para que no se vea encimado hasta que Qt lo borre.
            w->hide();
            w->setParent(nullptr);
            w->deleteLater();
        }
        if (QLayout* l = it->layout()) {
            limpiar(l);
            l->deleteLater();
        }
        delete it;
    }
}

void sombra(QWidget* w) {
    auto* e = new QGraphicsDropShadowEffect(w);
    e->setBlurRadius(18);
    e->setOffset(0, 4);
    e->setColor(QColor(27, 42, 74, 22));
    w->setGraphicsEffect(e);
}

// ---------------------------------------------------------------------------
Tarjeta::Tarjeta(const QString& titulo, const QString& sub, QWidget* padre) : QFrame(padre) {
    setProperty("rol", "tarjeta");
    setAttribute(Qt::WA_StyledBackground);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(22, 20, 22, 22);
    v->setSpacing(16);

    cab_ = new QHBoxLayout;
    cab_->setSpacing(12);
    auto* t = new QVBoxLayout;
    t->setSpacing(2);
    titulo_ = etiqueta(titulo, "tituloSeccion", this);
    sub_ = etiqueta(sub, "subSeccion", this);
    t->addWidget(titulo_);
    t->addWidget(sub_);
    cab_->addLayout(t, 1);
    v->addLayout(cab_);
    setTitulo(titulo, sub);

    cuerpo_ = new QVBoxLayout;
    cuerpo_->setSpacing(0);
    v->addLayout(cuerpo_, 1);
    sombra(this);
}

void Tarjeta::setTitulo(const QString& titulo, const QString& sub) {
    titulo_->setText(titulo);
    sub_->setText(sub);
    titulo_->setVisible(!titulo.isEmpty());
    sub_->setVisible(!sub.isEmpty());
}

void Tarjeta::setAccion(QWidget* w) { cab_->addWidget(w, 0, Qt::AlignTop); }

// ---------------------------------------------------------------------------
EtiquetaEstado::EtiquetaEstado(const QString& texto, const QString& clase, QWidget* padre)
    : QLabel(texto, padre) {
    setProperty("rol", "estado");
    setProperty("estado", clase);
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
}

// ---------------------------------------------------------------------------
Iniciales::Iniciales(const QString& texto, int lado, QColor fondo, QColor letra, QWidget* padre,
                     QColor borde)
    : QWidget(padre), texto_(texto), lado_(lado), fondo_(fondo), letra_(letra), borde_(borde) {
    setFixedSize(lado, lado);
}

void Iniciales::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(borde_.alpha() ? QPen(borde_, 1) : Qt::NoPen);
    p.setBrush(fondo_);
    p.drawEllipse(QRectF(0.5, 0.5, lado_ - 1, lado_ - 1));
    QFont f = font();
    f.setPixelSize(qMax(10, lado_ * 34 / 100));
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(letra_);
    p.drawText(rect(), Qt::AlignCenter, texto_);
}

// ---------------------------------------------------------------------------
GrupoIniciales::GrupoIniciales(const QStringList& iniciales, int extra, QWidget* padre)
    : QWidget(padre), ini_(iniciales), extra_(extra) {
    setFixedSize(sizeHint());
}

QSize GrupoIniciales::sizeHint() const {
    const int n = ini_.size() + (extra_ > 0 ? 1 : 0);
    return {n == 0 ? 0 : 28 + (n - 1) * 21, 28};
}

void GrupoIniciales::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = font();
    f.setPixelSize(10);
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    int x = 0;
    auto circulo = [&](const QString& t, QColor fondo) {
        p.setPen(QPen(kSup, 2));
        p.setBrush(fondo);
        p.drawEllipse(QRectF(x + 1, 1, 26, 26));
        p.setPen(Qt::white);
        p.drawText(QRect(x, 0, 28, 28), Qt::AlignCenter, t);
        x += 21;
    };
    for (const auto& i : ini_) circulo(i, kMarino);
    if (extra_ > 0) circulo(QStringLiteral("+%1").arg(extra_), kError);
}

// ---------------------------------------------------------------------------
BarraSegmentada::BarraSegmentada(QVector<std::pair<int, QColor>> segmentos, QWidget* padre)
    : QWidget(padre), seg_(std::move(segmentos)) {
    setFixedHeight(14);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BarraSegmentada::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    int total = 0, n = 0;
    for (const auto& [v, c] : seg_) {
        total += v;
        if (v > 0) ++n;
    }
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    if (total == 0) {
        p.setPen(QPen(kBorde, 1, Qt::DashLine));
        p.setBrush(kSup2);
        p.drawRoundedRect(r, 4, 4);
        return;
    }
    const qreal hueco = 3;
    const qreal util = width() - hueco * (n - 1);
    qreal x = 0;
    p.setPen(Qt::NoPen);
    for (const auto& [v, c] : seg_) {
        if (v <= 0) continue;
        const qreal w = qMax<qreal>(6, util * v / total);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(x, 0, w, height()), 4, 4);
        x += w + hueco;
    }
}

// ---------------------------------------------------------------------------
BarraEtapas::BarraEtapas(QStringList etapas, int actual, QWidget* padre)
    : QWidget(padre), etapas_(std::move(etapas)), actual_(actual) {
    setFixedHeight(40);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BarraEtapas::paintEvent(QPaintEvent*) {
    if (etapas_.isEmpty()) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int n = etapas_.size();
    const qreal hueco = 4;
    const qreal w = (width() - hueco * (n - 1)) / n;
    QFont f = font();
    f.setPixelSize(12);
    for (int i = 0; i < n; ++i) {
        const qreal x = i * (w + hueco);
        const QColor c = i < actual_ ? kMarino : i == actual_ ? kAcento : kSup2;
        p.setPen(i > actual_ ? QPen(kBorde, 1) : Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(x + 0.5, 4.5, w - 1, 5), 2.5, 2.5);
        f.setWeight(i == actual_ ? QFont::DemiBold : QFont::Normal);
        p.setFont(f);
        p.setPen(i <= actual_ ? kTexto : kTexto3);
        p.drawText(QRectF(x, 16, w, 22), Qt::AlignLeft | Qt::AlignVCenter, etapas_[i]);
    }
}

// ---------------------------------------------------------------------------
BarraValor::BarraValor(double valor, QWidget* padre) : QWidget(padre), valor_(valor) {
    setFixedHeight(8);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BarraValor::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(kBorde, 1));
    p.setBrush(kSup2);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
    if (valor_ <= 0) return;
    p.setPen(Qt::NoPen);
    p.setBrush(kMarino);
    p.drawRoundedRect(QRectF(0, 0, width() * qMin(100.0, valor_) / 100.0, height()), 4, 4);
}

// ---------------------------------------------------------------------------
Clicable::Clicable(std::function<void()> alPulsar, QWidget* padre)
    : QFrame(padre), alPulsar_(std::move(alPulsar)) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_StyledBackground);
    setAttribute(Qt::WA_Hover);
}

void Clicable::mouseReleaseEvent(QMouseEvent* e) {
    if (rect().contains(e->position().toPoint()) && alPulsar_) alPulsar_();
    QFrame::mouseReleaseEvent(e);
}

void Clicable::keyPressEvent(QKeyEvent* e) {
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Space) && alPulsar_) {
        alPulsar_();
        return;
    }
    QFrame::keyPressEvent(e);
}

// ---------------------------------------------------------------------------
QWidget* cajaIcono(const QString& icono, const QString& variante, int lado, QWidget* padre) {
    auto* l = new QLabel(padre);
    l->setProperty("rol", "cajaIcono");
    l->setProperty("variante", variante);
    l->setFixedSize(lado, lado);
    l->setAlignment(Qt::AlignCenter);
    const QColor c = variante == "aviso"  ? QColor("#3A2500")
                     : variante == "error" ? QColor(Qt::white)
                                           : kMarino;
    l->setPixmap(iconos::pixmap(icono, c, lado / 2, padre ? padre->devicePixelRatioF() : 1.0));
    return l;
}

QWidget* encabezado(const QString& titulo, const QString& explicacion, QWidget* derecha,
                    QWidget* padre) {
    auto* w = new QWidget(padre);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(16);
    auto* t = new QVBoxLayout;
    t->setSpacing(4);
    t->addWidget(etiqueta(titulo, "tituloPantalla", w));
    t->addWidget(etiqueta(explicacion, "subPantalla", w));
    h->addLayout(t, 1);
    if (derecha) h->addWidget(derecha, 0, Qt::AlignBottom);
    return w;
}

}  // namespace ui
