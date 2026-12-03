#include "nucleo/VentanaPrincipal.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTextStream>
#include <QButtonGroup>
#include <QDesktopServices>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "nucleo/Estilo.h"
#include "nucleo/Iconos.h"
#include "pantallas/catalogos/PantallaAsesores.h"
#include "pantallas/catalogos/PantallaBanco.h"
#include "pantallas/catalogos/PantallaEstudiantes.h"
#include "pantallas/catalogos/PantallaUsuarios.h"
#include "pantallas/fechas/PantallaFechas.h"
#include "pantallas/inicio/PantallaInicio.h"
#include "pantallas/reportes/PantallaReportes.h"
#include "pantallas/seguimiento/PantallaSeguimiento.h"
#include "widgets/Formulario.h"
#include "widgets/Widgets.h"

using namespace estilo;

namespace {
// Etiqueta de una sola línea que recorta con "…" en vez de ensanchar o cortar su tarjeta.
class EtiquetaElidida : public QLabel {
public:
    EtiquetaElidida(const QString& texto, QWidget* padre) : QLabel(padre), completo_(texto) {
        setToolTip(texto);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        setText(texto);
    }
    QSize minimumSizeHint() const override { return {0, QLabel::minimumSizeHint().height()}; }

protected:
    void resizeEvent(QResizeEvent* e) override {
        QLabel::resizeEvent(e);
        ajustar();
    }
    void changeEvent(QEvent* e) override {
        QLabel::changeEvent(e);
        if (e->type() == QEvent::FontChange || e->type() == QEvent::StyleChange) ajustar();
    }

private:
    void ajustar() {
        const QString t = fontMetrics().elidedText(completo_, Qt::ElideRight, qMax(0, width()));
        if (t != text()) setText(t);
    }
    QString completo_;
};
}  // namespace

VentanaPrincipal::VentanaPrincipal(Contexto ctx, QWidget* parent)
    : QMainWindow(parent), ctx_(std::move(ctx)) {
    setWindowTitle("Residencias ITR");
    // 700 de alto: pantallas de 768 px de alto (con barra de tareas) caben. Si el menú lateral ya no cabe,
    // se desplaza dentro de su tarjeta en vez de aplastarse.
    setMinimumSize(1180, 700);
    resize(1440, 900);

    auto* central = new QWidget(this);
    central->setProperty("rol", "fondo");
    auto* raiz = new QHBoxLayout(central);
    raiz->setContentsMargins(20, 20, 20, 20);
    raiz->setSpacing(24);

    pila_ = new QStackedWidget(central);
    raiz->addWidget(armarSidebar());
    raiz->addWidget(pila_, 1);
    setCentralWidget(central);

    agregar(Pantalla::Inicio, new PantallaInicio(&ctx_));
    seguimiento_ = new PantallaSeguimiento(&ctx_);
    agregar(Pantalla::Seguimiento, seguimiento_);
    agregar(Pantalla::Fechas, new PantallaFechas(&ctx_));
    agregar(Pantalla::Estudiantes, new PantallaEstudiantes(&ctx_));
    agregar(Pantalla::Banco, new PantallaBanco(&ctx_));
    agregar(Pantalla::Asesores, new PantallaAsesores(&ctx_));
    agregar(Pantalla::Reportes, new PantallaReportes(&ctx_));
    agregar(Pantalla::Usuarios, new PantallaUsuarios(&ctx_));

    statusBar()->setSizeGripEnabled(false);
    statusBar()->hide();

    actualizarContadores();
    ir(Pantalla::Inicio);
}

void VentanaPrincipal::agregar(Pantalla p, PantallaBase* w) {
    pantallas_[p] = w;
    pila_->addWidget(w);
    connect(w, &PantallaBase::irA, this, &VentanaPrincipal::ir);
    connect(w, &PantallaBase::abrirSeguimiento, this, &VentanaPrincipal::abrirSeguimiento);
    connect(w, &PantallaBase::datosCambiaron, this, &VentanaPrincipal::actualizarContadores);
    connect(w, &PantallaBase::aviso, this, [this](const QString& t) {
        statusBar()->show();
        statusBar()->showMessage(t, 4000);
        QTimer::singleShot(4000, statusBar(), &QWidget::hide);
    });
}

void VentanaPrincipal::ir(Pantalla p) {
    auto* w = pantallas_.value(p);
    if (!w) return;
    if (auto* b = botones_.value(p)) b->setChecked(true);
    w->recargar();
    pila_->setCurrentWidget(w);
}

void VentanaPrincipal::abrirSeguimiento(const DestinoSeguimiento& d) {
    if (auto* b = botones_.value(Pantalla::Seguimiento)) b->setChecked(true);
    seguimiento_->abrir(d);
    pila_->setCurrentWidget(seguimiento_);
}

void VentanaPrincipal::actualizarContadores() {
    if (!contadorSeguimiento_) return;
    auto r = ctx_.backend->panel->resumen(ctx_.sesion, ctx_.periodoStd());
    const int n = r.ok ? r.valor.porRevisar : 0;
    contadorSeguimiento_->setText(QString::number(n));
    contadorSeguimiento_->setVisible(n > 0);
}

QWidget* VentanaPrincipal::armarSidebar() {
    auto* side = new QFrame;
    side->setProperty("rol", "sidebar");
    side->setAttribute(Qt::WA_StyledBackground);
    side->setFixedWidth(244);
    auto* exterior = new QVBoxLayout(side);
    exterior->setContentsMargins(0, 8, 0, 8);
    exterior->setSpacing(0);
    auto* desplazable = new QScrollArea(side);
    desplazable->setProperty("rol", "scrollSide");
    desplazable->setWidgetResizable(true);
    desplazable->setFrameShape(QFrame::NoFrame);
    desplazable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* contenido = new QWidget;
    contenido->setProperty("rol", "sidebarCont");
    desplazable->setWidget(contenido);
    exterior->addWidget(desplazable);
    auto* lay = new QVBoxLayout(contenido);
    lay->setContentsMargins(14, 14, 14, 10);
    lay->setSpacing(6);

    // Marca
    auto* marca = new QHBoxLayout;
    marca->setContentsMargins(8, 0, 0, 0);
    marca->setSpacing(10);
    auto* logo = ui::etiqueta("ITR", "logo", side);
    logo->setFixedSize(34, 34);
    logo->setAlignment(Qt::AlignCenter);
    auto* nm = new QVBoxLayout;
    nm->setSpacing(0);
    nm->addWidget(ui::etiqueta("Residencias", "marcaTitulo", side));
    nm->addWidget(ui::etiqueta("Tecnológico de Reynosa", "marcaSub", side));
    marca->addWidget(logo);
    marca->addLayout(nm, 1);
    lay->addLayout(marca);
    lay->addSpacing(14);

    // Perfil
    auto* perfil = new QFrame(side);
    perfil->setProperty("rol", "perfil");
    perfil->setAttribute(Qt::WA_StyledBackground);
    auto* pv0 = new QVBoxLayout(perfil);
    pv0->setContentsMargins(12, 12, 12, 10);
    pv0->setSpacing(8);
    auto* ph = new QHBoxLayout;
    ph->setSpacing(10);
    const QString nombre = conv::q(ctx_.sesion.nombre);
    ph->addWidget(new ui::Iniciales(conv::iniciales(nombre), 38, Qt::white, kMarino, perfil), 0, Qt::AlignTop);
    auto* pv = new QVBoxLayout;
    pv->setSpacing(0);
    auto* pn = new EtiquetaElidida(conv::nombreCorto(nombre), perfil);
    pn->setProperty("rol", "perfilNombre");
    auto* pr = new EtiquetaElidida(conv::textoRol(ctx_.sesion.rol), perfil);
    pr->setProperty("rol", "perfilRol");
    pv->addWidget(pn);
    pv->addWidget(pr);
    ph->addLayout(pv, 1);
    pv0->addLayout(ph);
    // Acciones de la sesión en su propia fila: botones de 30x30 que no se aprietan ni se recortan.
    auto* acciones = new QHBoxLayout;
    acciones->setContentsMargins(0, 0, 2, 0);
    acciones->setSpacing(8);
    acciones->addStretch(1);
    auto* clave = new QPushButton(perfil);
    clave->setProperty("rol", "icoSide");
    clave->setIcon(iconos::icono("key-round", kMarinoTxt, 17));
    clave->setToolTip("Cambiar contraseña");
    clave->setAccessibleName("Cambiar contraseña");
    clave->setCursor(Qt::PointingHandCursor);
    clave->setFixedSize(30, 30);
    connect(clave, &QPushButton::clicked, this, &VentanaPrincipal::cambiarContrasena);
    acciones->addWidget(clave);
    auto* salir = new QPushButton(perfil);
    salir->setProperty("rol", "icoSide");
    salir->setIcon(iconos::icono("log-out", kMarinoTxt, 17));
    salir->setToolTip("Cerrar sesión");
    salir->setAccessibleName("Cerrar sesión");
    salir->setCursor(Qt::PointingHandCursor);
    salir->setFixedSize(30, 30);
    connect(salir, &QPushButton::clicked, this, &VentanaPrincipal::cerrarSesion);
    acciones->addWidget(salir);
    pv0->addLayout(acciones);
    lay->addWidget(perfil);
    lay->addSpacing(16);

    auto* grupo = new QButtonGroup(this);
    grupo->setExclusive(true);
    struct Mod {
        Pantalla p;
        const char* texto;
        const char* icono;
        bool visible;
    };
    auto seccion = [&](const char* titulo, std::initializer_list<Mod> mods) {
        bool alguno = false;
        for (const auto& m : mods) alguno |= m.visible;
        if (!alguno) return;
        auto* t = ui::etiqueta(titulo, "grupoSide", side);
        t->setContentsMargins(12, 6, 0, 4);
        lay->addWidget(t);
        for (const auto& m : mods) {
            if (!m.visible) continue;
            auto* b = new QPushButton(m.texto, side);
            b->setProperty("rol", "nav");
            b->setCheckable(true);
            b->setCursor(Qt::PointingHandCursor);
            QIcon ico;
            ico.addPixmap(iconos::pixmap(m.icono, kMarinoTxt, 18, 2), QIcon::Normal, QIcon::Off);
            ico.addPixmap(iconos::pixmap(m.icono, kMarino, 18, 2), QIcon::Normal, QIcon::On);
            b->setIcon(ico);
            b->setIconSize({18, 18});
            grupo->addButton(b);
            botones_[m.p] = b;
            const Pantalla p = m.p;
            connect(b, &QPushButton::clicked, this, [this, p] { ir(p); });
            if (p == Pantalla::Seguimiento) {
                auto* bl = new QHBoxLayout(b);
                bl->setContentsMargins(0, 0, 10, 0);
                bl->addStretch(1);
                contadorSeguimiento_ = ui::etiqueta("", "contadorSide", b);
                contadorSeguimiento_->setFixedHeight(20);
                contadorSeguimiento_->setAlignment(Qt::AlignCenter);
                contadorSeguimiento_->setWordWrap(false);
                bl->addWidget(contadorSeguimiento_, 0, Qt::AlignVCenter);
            }
            lay->addWidget(b);
        }
        lay->addSpacing(10);
    };
    using A = sr::Accion;
    seccion("TRABAJO DIARIO",
            {{Pantalla::Inicio, "Inicio", "house", true},
             {Pantalla::Seguimiento, "Seguimiento", "file-check", ctx_.puede(A::VerDocumentos)},
             {Pantalla::Fechas, "Fechas", "calendar", ctx_.sesion.rol != sr::Rol::Alumno}});
    seccion("CATÁLOGOS",
            {{Pantalla::Estudiantes, "Estudiantes", "users", ctx_.puede(A::VerAlumnos)},
             {Pantalla::Banco, "Banco de proyectos", "briefcase", ctx_.puede(A::VerProyectos)},
             {Pantalla::Asesores, "Asesores", "user", ctx_.puede(A::VerAsesores)},
             {Pantalla::Reportes, "Reportes", "chart-column", ctx_.puede(A::GenerarReportes)}});
    seccion("ADMINISTRACIÓN",
            {{Pantalla::Usuarios, "Usuarios", "user", ctx_.puede(A::AdministrarUsuarios)}});

    lay->addStretch(1);

    // Formatos oficiales (RF-08)
    auto* okm = new QFrame(side);
    okm->setProperty("rol", "okm");
    okm->setAttribute(Qt::WA_StyledBackground);
    auto* ov = new QVBoxLayout(okm);
    ov->setContentsMargins(14, 14, 14, 14);
    ov->setSpacing(8);
    ov->addWidget(ui::etiqueta("¿Necesitas un formato?", "okmTitulo", okm));
    ov->addWidget(ui::etiqueta("Descarga el F24, F37 y demás formatos oficiales.", "okmTexto", okm));
    auto* bf = new QPushButton("Abrir formatos en OpenKM", okm);
    bf->setProperty("rol", "okmBoton");
    bf->setIcon(iconos::icono("download", kMarino, 15));
    bf->setCursor(Qt::PointingHandCursor);
    connect(bf, &QPushButton::clicked, this, [this, bf] { abrirFormatos(bf); });
    ov->addWidget(bf);
    lay->addWidget(okm);
    return side;
}

void VentanaPrincipal::cambiarContrasena() {
    Formulario f("Cambiar contraseña", "Usa la contraseña nueva la próxima vez que entres.",
                 {{"actual", "Contraseña actual", Campo::Tipo::Contrasena, {}, true},
                  {"nueva", "Contraseña nueva", Campo::Tipo::Contrasena, {}, true},
                  {"confirmar", "Confirmar contraseña nueva", Campo::Tipo::Contrasena, {}, true}},
                 "Cambiar contraseña",
                 [this](const Formulario::Valores& v) -> QString {
                     if (v["nueva"] != v["confirmar"]) return "La contraseña nueva y su confirmación no coinciden.";
                     auto r = ctx_.backend->auth->cambiarContrasena(ctx_.sesion, v["actual"].toStdString(),
                                                                    v["nueva"].toStdString());
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (f.exec() == QDialog::Accepted) {
        statusBar()->show();
        statusBar()->showMessage("Contraseña cambiada.", 4000);
        QTimer::singleShot(4000, statusBar(), &QWidget::hide);
    }
}

void VentanaPrincipal::abrirFormatos(QPushButton* origen) {
    auto r = ctx_.backend->documentos->tipos(ctx_.sesion);
    QMenu menu(this);
    menu.setProperty("rol", "menu");
    if (!r.ok) {
        menu.addAction(conv::q(r.mensaje))->setEnabled(false);
    } else {
        for (const auto& t : r.valor) {
            const QString url = conv::q(t.urlOpenKM);
            auto* a = menu.addAction(iconos::icono("file-text", kMarino, 16),
                                     conv::q(t.clave) + "  ·  " + conv::q(t.nombre));
            a->setEnabled(!url.isEmpty());
            connect(a, &QAction::triggered, this, [url] { QDesktopServices::openUrl(QUrl(url)); });
        }
    }
    menu.exec(origen->mapToGlobal(QPoint(0, -menu.sizeHint().height() - 6)));
}

void VentanaPrincipal::capturarTodo(const QString& carpeta) {
    QDir().mkpath(carpeta);
    for (auto it = pantallas_.cbegin(); it != pantallas_.cend(); ++it) {
        if (!botones_.contains(it.key())) continue;
        ir(it.key());
        QCoreApplication::processEvents();
        grab().save(QDir(carpeta).filePath(
            QStringLiteral("%1-%2.png").arg(static_cast<int>(it.key())).arg(botones_[it.key()]->text())));
    }
    // Seguimiento abierto en el primero por revisar
    abrirSeguimiento({sr::EstadoSeguimiento::PorRevisar, 0, false});
    QCoreApplication::processEvents();
    grab().save(QDir(carpeta).filePath("1-Seguimiento-por-revisar.png"));
    // El expediente desplazado hasta el final (Documentos e Historial), que en ventanas bajas queda fuera de vista.
    for (auto* sa : seguimiento_->findChildren<QScrollArea*>()) {
        if (sa->property("rol").toString() != "scroll") continue;
        sa->verticalScrollBar()->setValue(sa->verticalScrollBar()->maximum());
        QCoreApplication::processEvents();
        grab().save(QDir(carpeta).filePath("1-Seguimiento-documentos-e-historial.png"));
        sa->verticalScrollBar()->setValue(0);
    }
    // Paneles laterales de "Registrar estudiante" y "Registrar asesor": se abren con el botón real y un
    // temporizador los fotografía y los cierra, así el modo captura nunca se queda esperando.
    struct Panel { Pantalla pantalla; const char* boton; const char* archivo; };
    for (const Panel& pn : {Panel{Pantalla::Estudiantes, "Registrar estudiante", "formulario.png"},
                            Panel{Pantalla::Asesores, "Registrar asesor", "formulario-asesor.png"}}) {
        if (!botones_.contains(pn.pantalla)) continue;
        ir(pn.pantalla);
        QCoreApplication::processEvents();
        QPushButton* abrir = nullptr;
        for (auto* b : pantallas_[pn.pantalla]->findChildren<QPushButton*>())
            if (b->text() == pn.boton) abrir = b;
        if (abrir) {
            const QString ruta = QDir(carpeta).filePath(pn.archivo);
            QTimer::singleShot(450, this, [this, ruta] {
                grab().save(ruta);
                for (auto* f : findChildren<Formulario*>()) f->cerrar();
            });
            abrir->click();  // regresa cuando el temporizador cierra el panel
        }
    }

    pruebaPanelLateral();
}

// Prueba automática del panel lateral con eventos sintéticos: Esc, clic en el velo, Enter con
// campos llenos y vacíos, y que la ventana de abajo quede bloqueada. Escribe el resultado a stdout.
void VentanaPrincipal::pruebaPanelLateral() {
    QTextStream out(stdout);
    auto crear = [this](const QString& valor) {
        Campo c{"x", "Nombre", Campo::Tipo::Texto, valor};
        return new Formulario("Prueba", "Panel lateral", {c}, "Guardar",
                              [](const Formulario::Valores&) { return QString(); }, this);
    };
    auto tecla = [](int k) {
        QWidget* f = QApplication::focusWidget();
        if (!f) return;
        QKeyEvent ev(QEvent::KeyPress, k, Qt::NoModifier);
        QCoreApplication::sendEvent(f, &ev);
    };
    auto probar = [&](const char* nombre, const QString& valor, const std::function<void(Formulario*)>& accion,
                      int esperado) {
        auto* f = crear(valor);
        bool fondoBloqueado = false;
        QTimer::singleShot(0, f, [&] {
            fondoBloqueado = property("panelAbierto").toBool() && f->isAncestorOf(QApplication::focusWidget());
            accion(f);
        });
        // Red de seguridad: si la acción no cierra el panel, se cierra para no bloquear la captura.
        QTimer::singleShot(1500, f, [f] { f->cerrar(); });
        const int r = f->exec();
        const bool fondoRestaurado = !property("panelAbierto").toBool();
        delete f;
        const bool ok = r == esperado && fondoBloqueado && fondoRestaurado;
        out << "Panel lateral " << nombre << ": " << (ok ? "OK" : "FALLO") << " (resultado " << r
            << ", fondo bloqueado " << fondoBloqueado << ", restaurado " << fondoRestaurado << ")\n";
    };
    probar("Esc", "abc", [&](Formulario*) { tecla(Qt::Key_Escape); }, QDialog::Rejected);
    probar("clic en el velo", "abc", [&](Formulario* f) {
        QMouseEvent ev(QEvent::MouseButtonPress, QPointF(10, 10), QPointF(10, 10), Qt::LeftButton, Qt::LeftButton,
                       Qt::NoModifier);
        QCoreApplication::sendEvent(f, &ev);
    }, QDialog::Rejected);
    probar("Enter con campos llenos", "abc", [&](Formulario*) { tecla(Qt::Key_Return); }, QDialog::Accepted);
    probar("Enter con campo obligatorio vacio (no cierra)", "", [&](Formulario*) { tecla(Qt::Key_Return); },
           QDialog::Rejected);
    out.flush();
}
