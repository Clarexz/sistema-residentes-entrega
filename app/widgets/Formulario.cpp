#include "widgets/Formulario.h"

#include <QApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "nucleo/Estilo.h"
#include "nucleo/Iconos.h"
#include "widgets/Widgets.h"

namespace {
QWidget* ventanaDe(QWidget* padre) {
    if (padre) return padre->window();
    return QApplication::activeWindow();
}
}  // namespace

Formulario::Formulario(const QString& titulo, const QString& sub, QList<Campo> campos, const QString& textoGuardar,
                       std::function<QString(const Valores&)> guardar, QWidget* padre)
    : QWidget(ventanaDe(padre)), campos_(std::move(campos)), guardar_(std::move(guardar)) {
    setObjectName("formulario");
    hide();

    panel_ = new QFrame(this);
    panel_->setProperty("rol", "panelLateral");
    panel_->setAttribute(Qt::WA_StyledBackground, true);
    auto* sombra = new QGraphicsDropShadowEffect(panel_);
    sombra->setBlurRadius(32);
    sombra->setOffset(-6, 0);
    sombra->setColor(QColor(27, 42, 74, 45));
    panel_->setGraphicsEffect(sombra);

    auto* raiz = new QVBoxLayout(panel_);
    raiz->setContentsMargins(0, 0, 0, 0);
    raiz->setSpacing(0);

    // Encabezado: título, subtítulo y X
    auto* cab = new QHBoxLayout;
    cab->setContentsMargins(24, 22, 16, 12);
    cab->setSpacing(8);
    auto* textos = new QVBoxLayout;
    textos->setSpacing(4);
    auto* tit = ui::etiqueta(titulo, "tituloSeccion", panel_);
    tit->setWordWrap(true);
    textos->addWidget(tit);
    if (!sub.isEmpty()) {
        auto* s = ui::etiqueta(sub, "sub", panel_);
        s->setWordWrap(true);
        textos->addWidget(s);
    }
    cab->addLayout(textos, 1);
    auto* x = new QPushButton(panel_);
    x->setProperty("rol", "cerrarPanel");
    x->setCursor(Qt::PointingHandCursor);
    x->setIcon(iconos::icono("x", estilo::kMarino, 18));
    x->setIconSize({18, 18});
    x->setFixedSize(34, 34);
    x->setToolTip("Cerrar");
    x->setFocusPolicy(Qt::NoFocus);
    cab->addWidget(x, 0, Qt::AlignTop);
    raiz->addLayout(cab);

    // Campos con desplazamiento
    auto* scroll = new QScrollArea(panel_);
    scroll->setProperty("rol", "panelScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* cuerpo = new QWidget;
    scroll->setWidget(cuerpo);
    auto* v = new QVBoxLayout(cuerpo);
    v->setContentsMargins(24, 8, 24, 16);
    v->setSpacing(4);

    for (const auto& c : campos_) {
        v->addWidget(ui::etiqueta(c.etiqueta + (c.obligatorio ? "" : "  (opcional)"), "campoEti", cuerpo));
        QWidget* ed = nullptr;
        switch (c.tipo) {
            case Campo::Tipo::Opciones: {
                auto* cb = new QComboBox(cuerpo);
                for (const auto& [t, val] : c.opciones) cb->addItem(t, val);
                const int i = cb->findData(c.valor);
                if (i >= 0) cb->setCurrentIndex(i);
                ed = cb;
                break;
            }
            case Campo::Tipo::Fecha: {
                auto* de = new QDateEdit(cuerpo);
                de->setCalendarPopup(true);
                de->setDisplayFormat("d 'de' MMMM yyyy");
                const QDate d = QDate::fromString(c.valor, Qt::ISODate);
                de->setDate(d.isValid() ? d : QDate::currentDate());
                ed = de;
                break;
            }
            case Campo::Tipo::TextoLargo: {
                auto* te = new QPlainTextEdit(c.valor, cuerpo);
                te->setPlaceholderText(c.ayuda);
                te->setFixedHeight(110);
                ed = te;
                break;
            }
            case Campo::Tipo::Numero: {
                auto* sp = new QDoubleSpinBox(cuerpo);
                sp->setRange(c.minimo, c.maximo);
                sp->setDecimals(c.decimales);
                sp->setValue(c.valor.isEmpty() ? c.minimo : c.valor.toDouble());
                ed = sp;
                break;
            }
            default: {
                auto* le = new QLineEdit(c.valor, cuerpo);
                le->setPlaceholderText(c.ayuda);
                if (c.tipo == Campo::Tipo::Contrasena) le->setEchoMode(QLineEdit::Password);
                connect(le, &QLineEdit::returnPressed, this, &Formulario::intentar);
                ed = le;
                break;
            }
        }
        ed->setProperty("rol", "campo");
        ed->setEnabled(!c.soloLectura);
        if (!primero_ && !c.soloLectura) primero_ = ed;
        editores_[c.clave] = ed;
        v->addWidget(ed);
        auto* err = ui::etiqueta("", "error", cuerpo);
        err->setWordWrap(true);
        err->hide();
        errores_[c.clave] = err;
        v->addWidget(err);
        v->addSpacing(8);
    }
    v->addStretch(1);
    raiz->addWidget(scroll, 1);

    // Pie fijo: error del backend y botones
    auto* pie = new QVBoxLayout;
    pie->setContentsMargins(24, 12, 24, 20);
    pie->setSpacing(10);
    error_ = ui::etiqueta("", "errorCaja", panel_);
    error_->setWordWrap(true);
    error_->hide();
    pie->addWidget(error_);
    auto* bb = new QHBoxLayout;
    bb->setSpacing(8);
    bb->addStretch(1);
    auto* cancelar = ui::boton("Cancelar", "sec", {}, panel_);
    auto* ok = ui::boton(textoGuardar, "prim", {}, panel_);
    bb->addWidget(cancelar);
    bb->addWidget(ok);
    pie->addLayout(bb);
    raiz->addLayout(pie);

    connect(cancelar, &QPushButton::clicked, this, [this] { terminar(QDialog::Rejected); });
    connect(x, &QPushButton::clicked, this, [this] { terminar(QDialog::Rejected); });
    connect(ok, &QPushButton::clicked, this, &Formulario::intentar);

    if (parentWidget()) parentWidget()->installEventFilter(this);
}

Formulario::~Formulario() {
    bloquearFondo(false);
    if (bucle_) bucle_->quit();
}

void Formulario::acomodar() {
    if (!parentWidget()) return;
    setGeometry(parentWidget()->rect());
    if (anim_ && anim_->state() == QAbstractAnimation::Running) return;
    panel_->setGeometry(width() - kAncho, 0, kAncho, height());
}

void Formulario::bloquearFondo(bool bloquear) {
    if (bloquear) {
        if (!bloqueados_.isEmpty() || !parentWidget()) return;
        parentWidget()->setProperty("panelAbierto", true);
        const auto todos = parentWidget()->findChildren<QWidget*>();
        for (auto* w : todos) {
            if (w == this || isAncestorOf(w) || w->focusPolicy() == Qt::NoFocus) continue;
            bloqueados_.append({w, w->focusPolicy()});
            w->setFocusPolicy(Qt::NoFocus);
        }
        if (auto* f = QApplication::focusWidget(); f && !isAncestorOf(f)) f->clearFocus();
    } else {
        if (parentWidget()) parentWidget()->setProperty("panelAbierto", false);
        for (auto& [w, politica] : bloqueados_)
            if (w) w->setFocusPolicy(politica);
        bloqueados_.clear();
    }
}

void Formulario::abrir(bool animar) {
    if (!parentWidget()) return;
    cerrando_ = false;
    animado_ = animar;
    bloquearFondo(true);
    acomodar();
    show();
    raise();
    if (animar) {
        anim_ = new QPropertyAnimation(panel_, "pos", this);
        anim_->setDuration(180);
        anim_->setEasingCurve(QEasingCurve::OutCubic);
        panel_->setGeometry(width(), 0, kAncho, height());
        anim_->setStartValue(QPoint(width(), 0));
        anim_->setEndValue(QPoint(width() - kAncho, 0));
        anim_->start(QAbstractAnimation::DeleteWhenStopped);
    }
    QWidget* f = primero_ ? primero_ : static_cast<QWidget*>(panel_);
    f->setFocus();
    if (auto* le = qobject_cast<QLineEdit*>(f)) le->selectAll();
}

void Formulario::cerrar() {
    terminar(QDialog::Rejected);
}

int Formulario::exec() {
    if (bucle_ || !parentWidget()) return QDialog::Rejected;
    resultado_ = QDialog::Rejected;
    abrir(true);
    QEventLoop bucle;
    bucle_ = &bucle;
    bucle.exec();
    bucle_ = nullptr;
    hide();
    bloquearFondo(false);
    return resultado_;
}

void Formulario::terminar(int resultado) {
    if (cerrando_ || !isVisible()) {
        if (!isVisible() && bucle_) bucle_->quit();
        return;
    }
    cerrando_ = true;
    resultado_ = resultado;
    bloquearFondo(false);
    auto fin = [this] {
        hide();
        if (bucle_) bucle_->quit();
    };
    if (!animado_) {
        fin();
        return;
    }
    if (anim_) anim_->stop();
    auto* sale = new QPropertyAnimation(panel_, "pos", this);
    sale->setDuration(150);
    sale->setEasingCurve(QEasingCurve::InCubic);
    sale->setStartValue(panel_->pos());
    sale->setEndValue(QPoint(width(), 0));
    connect(sale, &QPropertyAnimation::finished, this, fin);
    sale->start(QAbstractAnimation::DeleteWhenStopped);
}

void Formulario::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(27, 42, 74, 89));  // rgba(27,42,74,0.35)
}

void Formulario::mousePressEvent(QMouseEvent* e) {
    if (!panel_->geometry().contains(e->position().toPoint())) terminar(QDialog::Rejected);
    e->accept();
}

void Formulario::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) {
        terminar(QDialog::Rejected);
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}

bool Formulario::eventFilter(QObject* o, QEvent* e) {
    if (o == parentWidget() && e->type() == QEvent::Resize && isVisible()) acomodar();
    return QWidget::eventFilter(o, e);
}

void Formulario::intentar() {
    Valores vals;
    bool faltan = false;
    for (const auto& c : campos_) {
        QWidget* ed = editores_[c.clave];
        QString val;
        if (auto* cb = qobject_cast<QComboBox*>(ed)) val = cb->currentData().toString();
        else if (auto* de = qobject_cast<QDateEdit*>(ed)) val = de->date().toString(Qt::ISODate);
        else if (auto* sp = qobject_cast<QDoubleSpinBox*>(ed)) val = QString::number(sp->value(), 'f', sp->decimals());
        else if (auto* te = qobject_cast<QPlainTextEdit*>(ed)) val = te->toPlainText().trimmed();
        else if (auto* le = qobject_cast<QLineEdit*>(ed)) val = c.tipo == Campo::Tipo::Contrasena ? le->text() : le->text().trimmed();
        vals[c.clave] = val;
        const bool vacio = c.obligatorio && val.isEmpty() && c.tipo != Campo::Tipo::Opciones;
        errores_[c.clave]->setText(c.errorVacio.isEmpty() ? "Escribe " + c.etiqueta.toLower() + "." : c.errorVacio);
        errores_[c.clave]->setVisible(vacio);
        faltan |= vacio;
    }
    if (faltan) return;
    const QString err = guardar_(vals);
    if (!err.isEmpty()) {
        error_->setText(err);
        error_->show();
        return;
    }
    error_->hide();
    terminar(QDialog::Accepted);
}
