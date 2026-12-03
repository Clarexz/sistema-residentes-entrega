#include "pantallas/login/PantallaLogin.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "Conversion.h"
#include "widgets/Widgets.h"

PantallaLogin::PantallaLogin(sr::IAuthService* auth, bool modoDemostracion, QWidget* padre)
    : QDialog(padre), auth_(auth) {
    setWindowTitle("Residencias ITR");
    setMinimumSize(900, 600);
    resize(1100, 700);

    auto* raiz = new QHBoxLayout(this);
    raiz->setContentsMargins(0, 0, 0, 0);
    raiz->setSpacing(0);

    // ---- Izquierda: panel marino con la marca ----
    auto* izq = new QFrame(this);
    izq->setProperty("rol", "loginPanel");
    izq->setAttribute(Qt::WA_StyledBackground);
    izq->setMinimumWidth(380);
    auto* il = new QVBoxLayout(izq);
    il->setContentsMargins(56, 56, 56, 56);
    il->setSpacing(0);
    auto* marca = new QHBoxLayout;
    marca->setSpacing(14);
    auto* logo = ui::etiqueta("ITR", "logo", izq);
    logo->setFixedSize(48, 48);
    logo->setAlignment(Qt::AlignCenter);
    auto* nm = new QVBoxLayout;
    nm->setSpacing(0);
    nm->addWidget(ui::etiqueta("Residencias", "loginMarca", izq));
    nm->addWidget(ui::etiqueta("Tecnológico de Reynosa", "loginMarcaSub", izq));
    marca->addWidget(logo);
    marca->addLayout(nm, 1);
    il->addLayout(marca);
    il->addStretch(1);
    auto* frase = ui::etiqueta("Da seguimiento a las residencias profesionales: alumnos, asesores, "
                               "documentos y fechas en un solo lugar.",
                               "loginFrase", izq);
    frase->setWordWrap(true);
    il->addWidget(frase);
    il->addStretch(2);
    raiz->addWidget(izq, 5);

    // ---- Derecha: formulario sobre blanco ----
    auto* der = new QFrame(this);
    der->setProperty("rol", "loginForm");
    der->setAttribute(Qt::WA_StyledBackground);
    auto* dl = new QVBoxLayout(der);
    dl->setContentsMargins(40, 40, 40, 40);
    dl->addStretch(1);

    auto* caja = new QWidget(der);
    caja->setFixedWidth(380);
    auto* v = new QVBoxLayout(caja);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);

    if (modoDemostracion) {
        auto* aviso = ui::etiqueta("Modo de demostración: los cambios no se guardan.", "avisoModo", caja);
        aviso->setWordWrap(true);
        v->addWidget(aviso);
        v->addSpacing(14);
    }

    v->addWidget(ui::etiqueta("Inicia sesión", "tituloPantalla", caja));
    auto* sub = ui::etiqueta("Entra con tu usuario y contraseña del sistema.", "subPantalla", caja);
    sub->setWordWrap(true);
    v->addWidget(sub);
    v->addSpacing(18);

    v->addWidget(ui::etiqueta("Usuario", "campoEti", caja));
    usuario_ = new QLineEdit(caja);
    usuario_->setProperty("rol", "campo");
    usuario_->setAccessibleName("Usuario");
    v->addWidget(usuario_);
    v->addSpacing(8);
    v->addWidget(ui::etiqueta("Contraseña", "campoEti", caja));
    contrasena_ = new QLineEdit(caja);
    contrasena_->setProperty("rol", "campo");
    contrasena_->setEchoMode(QLineEdit::Password);
    contrasena_->setAccessibleName("Contraseña");
    v->addWidget(contrasena_);

    error_ = ui::etiqueta("", "errorCaja", caja);
    error_->setWordWrap(true);
    error_->hide();
    v->addSpacing(8);
    v->addWidget(error_);
    v->addSpacing(12);

    entrar_ = ui::boton("Entrar", "prim", {}, caja);
    entrar_->setDefault(true);
    entrar_->setEnabled(false);
    v->addWidget(entrar_);

    if (modoDemostracion) {
        v->addSpacing(18);
        v->addWidget(ui::etiqueta("Usuarios de prueba\n"
                                  "coordinacion / coord2026\n"
                                  "lgarza / asesor2026\n"
                                  "admin / admin2026",
                                  "min", caja));
    }
    dl->addWidget(caja, 0, Qt::AlignHCenter);
    dl->addStretch(1);
    raiz->addWidget(der, 6);

    connect(usuario_, &QLineEdit::textChanged, this, &PantallaLogin::actualizarBoton);
    connect(contrasena_, &QLineEdit::textChanged, this, &PantallaLogin::actualizarBoton);
    connect(usuario_, &QLineEdit::returnPressed, this, [this] {
        if (contrasena_->text().isEmpty()) contrasena_->setFocus();
        else entrar();
    });
    connect(contrasena_, &QLineEdit::returnPressed, this, &PantallaLogin::entrar);
    connect(entrar_, &QPushButton::clicked, this, &PantallaLogin::entrar);
    usuario_->setFocus();
}

void PantallaLogin::actualizarBoton() {
    entrar_->setEnabled(!usuario_->text().trimmed().isEmpty() && !contrasena_->text().isEmpty());
}

void PantallaLogin::entrar() {
    if (!entrar_->isEnabled()) return;
    // La contraseña va tal cual (conv::s recorta espacios, solo para el usuario).
    auto r = auth_->iniciarSesion(conv::s(usuario_->text()), contrasena_->text().toStdString());
    if (!r.ok) {
        error_->setText(conv::q(r.mensaje));
        error_->show();
        contrasena_->clear();
        contrasena_->setFocus();
        return;
    }
    sesion_ = r.valor;
    accept();
}
