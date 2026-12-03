#include "widgets/Buscador.h"

#include <QAction>
#include <QKeyEvent>
#include <QListWidget>
#include <QShortcut>
#include <QTimer>

#include "nucleo/Estilo.h"
#include "nucleo/Iconos.h"

Buscador::Buscador(Contexto* ctx, const QString& placeholder, QWidget* padre)
    : QLineEdit(padre), ctx_(ctx) {
    setProperty("rol", "buscador");
    setPlaceholderText(placeholder + "     Ctrl+K");
    setMinimumWidth(340);
    addAction(iconos::icono("search", estilo::kTexto2, 17), QLineEdit::LeadingPosition);
    setClearButtonEnabled(true);

    popup_ = new QListWidget;
    popup_->setWindowFlags(Qt::ToolTip);
    popup_->setProperty("rol", "popupBusqueda");
    popup_->setFocusPolicy(Qt::NoFocus);
    popup_->setMouseTracking(true);
    connect(popup_, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* it) { elegir(popup_->row(it)); });

    auto* espera = new QTimer(this);
    espera->setSingleShot(true);
    espera->setInterval(220);
    connect(this, &QLineEdit::textEdited, espera, qOverload<>(&QTimer::start));
    connect(espera, &QTimer::timeout, this, &Buscador::buscar);

    auto* atajo = new QShortcut(QKeySequence("Ctrl+K"), this);
    atajo->setContext(Qt::WindowShortcut);
    connect(atajo, &QShortcut::activated, this, [this] {
        if (isVisible() && !window()->property("panelAbierto").toBool()) {
            setFocus();
            selectAll();
        }
    });
}

void Buscador::buscar() {
    popup_->clear();
    resultados_.clear();
    if (text().trimmed().size() < 2) {
        popup_->hide();
        return;
    }
    auto r = ctx_->backend->busqueda->buscar(ctx_->sesion, conv::s(text()));
    if (!r.ok) {
        popup_->addItem(conv::q(r.mensaje));
    } else if (r.valor.empty()) {
        popup_->addItem("Sin resultados para “" + text().trimmed() + "”");
    } else {
        resultados_ = r.valor;
        for (const auto& x : resultados_) {
            QString tipo;
            QString ico;
            switch (x.tipo) {
                case sr::ResultadoBusqueda::Tipo::Alumno: tipo = "Estudiante"; ico = "user"; break;
                case sr::ResultadoBusqueda::Tipo::Proyecto: tipo = "Proyecto"; ico = "briefcase"; break;
                case sr::ResultadoBusqueda::Tipo::Asesor: tipo = "Asesor"; ico = "users"; break;
                case sr::ResultadoBusqueda::Tipo::Documento: tipo = "Documento"; ico = "file-text"; break;
            }
            auto* it = new QListWidgetItem(iconos::icono(ico, estilo::kMarino, 16),
                                           conv::q(x.titulo) + "\n" + tipo + " · " + conv::q(x.detalle));
            popup_->addItem(it);
        }
    }
    const int filas = qMin(popup_->count(), 7);
    popup_->setFixedSize(width(), filas * 46 + 10);
    popup_->move(mapToGlobal(QPoint(0, height() + 6)));
    popup_->show();
}

void Buscador::elegir(int fila) {
    if (fila < 0 || fila >= static_cast<int>(resultados_.size())) return;
    popup_->hide();
    const auto r = resultados_[static_cast<size_t>(fila)];
    clear();
    emit elegido(r);
}

void Buscador::keyPressEvent(QKeyEvent* e) {
    if (popup_->isVisible()) {
        const int n = popup_->count();
        switch (e->key()) {
            case Qt::Key_Down: popup_->setCurrentRow(qMin(n - 1, popup_->currentRow() + 1)); return;
            case Qt::Key_Up: popup_->setCurrentRow(qMax(0, popup_->currentRow() - 1)); return;
            case Qt::Key_Return:
            case Qt::Key_Enter: elegir(qMax(0, popup_->currentRow())); return;
            case Qt::Key_Escape: popup_->hide(); return;
            default: break;
        }
    }
    QLineEdit::keyPressEvent(e);
}

void Buscador::focusOutEvent(QFocusEvent* e) {
    QTimer::singleShot(150, popup_, &QWidget::hide);
    QLineEdit::focusOutEvent(e);
}
