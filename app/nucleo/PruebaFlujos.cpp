#include "nucleo/PruebaFlujos.h"

#include <QApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDir>
#include <QDoubleSpinBox>
#include <QEventLoop>
#include <QFile>
#include <QKeyEvent>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTextStream>
#include <QTimer>
#include <cstdio>
#include <cstdlib>

#include "Conversion.h"
#include "nucleo/Contexto.h"
#include "nucleo/VentanaPrincipal.h"
#include "pantallas/login/PantallaLogin.h"
#include "widgets/Buscador.h"
#include "widgets/Formulario.h"

namespace {

int g_fallas = 0;
int g_total = 0;

void escribir(const QString& linea) {
    std::fputs(linea.toUtf8().constData(), stdout);
    std::fputs("\n", stdout);
    std::fflush(stdout);
}

void comprobar(const QString& nombre, bool ok, const QString& detalle = {}) {
    ++g_total;
    if (!ok) ++g_fallas;
    escribir((ok ? "OK " : "FALLA ") + nombre + (!ok && !detalle.isEmpty() ? "  [" + detalle + "]" : QString()));
}

void esperar(int ms) {
    QEventLoop bucle;
    QTimer::singleShot(ms, &bucle, &QEventLoop::quit);
    bucle.exec();
}

// ---- Búsqueda de widgets ----

QPushButton* boton(QWidget* raiz, const QString& texto, bool prefijo = false) {
    for (auto* b : raiz->findChildren<QPushButton*>()) {
        if (!b->isVisible()) continue;
        const QString t = b->text().trimmed();
        if (prefijo ? t.startsWith(texto) : t == texto) return b;
    }
    return nullptr;
}

QPushButton* botonPorNombre(QWidget* raiz, const QString& nombre) {
    for (auto* b : raiz->findChildren<QPushButton*>())
        if (b->accessibleName() == nombre) return b;
    return nullptr;
}

QList<QPushButton*> botones(QWidget* raiz, const QString& texto, bool prefijo = false) {
    QList<QPushButton*> r;
    for (auto* b : raiz->findChildren<QPushButton*>()) {
        if (!b->isVisible()) continue;
        const QString t = b->text().trimmed();
        if (prefijo ? t.startsWith(texto) : t == texto) r << b;
    }
    return r;
}

bool hayTexto(QWidget* raiz, const QString& sub) {
    for (auto* l : raiz->findChildren<QLabel*>())
        if (l->isVisible() && l->text().contains(sub)) return true;
    return false;
}

QLabel* etiquetaPorRol(QWidget* raiz, const char* rol) {
    for (auto* l : raiz->findChildren<QLabel*>())
        if (l->property("rol").toString() == rol) return l;
    return nullptr;
}

// ---- Panel lateral ----

Formulario* panelAbierto(QWidget* ventana) {
    for (auto* f : ventana->findChildren<Formulario*>())
        if (f->isVisible()) return f;
    return nullptr;
}

QList<QWidget*> campos(Formulario* f) {
    QList<QWidget*> r;
    for (auto* w : f->findChildren<QWidget*>())
        if (w->property("rol").toString() == "campo") r << w;
    return r;
}

void poner(QWidget* w, const QString& valor) {
    if (auto* cb = qobject_cast<QComboBox*>(w)) {
        int i = cb->findData(valor);
        if (i < 0) i = cb->findText(valor, Qt::MatchContains);
        if (i >= 0) cb->setCurrentIndex(i);
    } else if (auto* sp = qobject_cast<QDoubleSpinBox*>(w)) {
        sp->setValue(valor.toDouble());
    } else if (auto* te = qobject_cast<QPlainTextEdit*>(w)) {
        te->setPlainText(valor);
    } else if (auto* de = qobject_cast<QDateEdit*>(w)) {
        de->setDate(QDate::fromString(valor, Qt::ISODate));
    } else if (auto* le = qobject_cast<QLineEdit*>(w)) {
        le->setText(valor);
    }
}

int erroresVisibles(Formulario* f) {
    int n = 0;
    for (auto* l : f->findChildren<QLabel*>()) {
        const QString rol = l->property("rol").toString();
        if ((rol == "error" || rol == "errorCaja") && !l->isHidden()) ++n;
    }
    return n;
}

QString textoErrorCaja(Formulario* f) {
    for (auto* l : f->findChildren<QLabel*>())
        if (l->property("rol").toString() == "errorCaja" && !l->isHidden()) return l->text();
    return {};
}

void tecla(QWidget* destino, int k, Qt::KeyboardModifiers mod = Qt::NoModifier, const QString& texto = {}) {
    QKeyEvent pulsa(QEvent::KeyPress, k, mod, texto);
    QCoreApplication::sendEvent(destino, &pulsa);
    QKeyEvent suelta(QEvent::KeyRelease, k, mod, texto);
    QCoreApplication::sendEvent(destino, &suelta);
}

void escribirTexto(QWidget* destino, const QString& texto) {
    for (const QChar c : texto) tecla(destino, c.toUpper().unicode(), Qt::NoModifier, QString(c));
}

void clicVelo(Formulario* f) {
    QMouseEvent ev(QEvent::MouseButtonPress, QPointF(10, 10), QPointF(10, 10), Qt::LeftButton, Qt::LeftButton,
                   Qt::NoModifier);
    QCoreApplication::sendEvent(f, &ev);
}

// Cierra lo que haya quedado abierto para que una falla no deje la prueba colgada.
void cerrarTodo() {
    for (auto* w : QApplication::topLevelWidgets())
        for (auto* f : w->findChildren<Formulario*>())
            if (f->isVisible()) f->cerrar();
    if (auto* m = QApplication::activeModalWidget()) m->close();
}

// Pulsa `disparar` (que abre un panel y se queda esperando en exec()) y, cuando el panel ya está
// abierto, corre `accion` con él. Regresa si el panel llegó a abrirse.
bool conPanel(QWidget* ventana, const std::function<void(Formulario*)>& accion, const std::function<void()>& disparar) {
    bool abrio = false;
    QTimer actuar;
    actuar.setSingleShot(true);
    QObject::connect(&actuar, &QTimer::timeout, [&] {
        if (auto* f = panelAbierto(ventana)) {
            abrio = true;
            accion(f);
        }
    });
    QTimer guardia;
    guardia.setSingleShot(true);
    QObject::connect(&guardia, &QTimer::timeout, [] { cerrarTodo(); });
    actuar.start(150);
    guardia.start(6000);
    disparar();
    actuar.stop();
    guardia.stop();
    esperar(30);
    return abrio;
}

// ---- Ventana y sesión ----

std::unique_ptr<VentanaPrincipal> abrirVentana(const std::shared_ptr<sr::Backend>& be, const sr::Sesion& sesion) {
    Contexto ctx;
    ctx.backend = be;
    ctx.sesion = sesion;
    if (auto p = be->panel->periodos(sesion); p.ok && !p.valor.vigente.empty())
        ctx.periodo = QString::fromStdString(p.valor.vigente);
    auto v = std::make_unique<VentanaPrincipal>(std::move(ctx));
    v->show();
    esperar(150);
    return v;
}

bool entrar(const std::shared_ptr<sr::Backend>& be, const QString& u, const QString& c, sr::Sesion& s) {
    auto r = be->auth->iniciarSesion(u.toStdString(), c.toStdString());
    if (r.ok) s = r.valor;
    return r.ok;
}

std::unique_ptr<VentanaPrincipal> ventanaDe(const std::shared_ptr<sr::Backend>& be, const QString& u, const QString& c,
                                            sr::Sesion* sesionOut = nullptr) {
    sr::Sesion s;
    if (!entrar(be, u, c, s)) return nullptr;
    if (sesionOut) *sesionOut = s;
    return abrirVentana(be, s);
}

void irA(VentanaPrincipal& v, const QString& modulo) {
    if (auto* b = boton(&v, modulo)) {
        b->click();
        esperar(120);
    }
}

QString periodoDe(const std::shared_ptr<sr::Backend>& be, const sr::Sesion& s) {
    auto p = be->panel->periodos(s);
    return p.ok ? QString::fromStdString(p.valor.vigente) : QString();
}

std::vector<sr::ResumenResidencia> residencias(const std::shared_ptr<sr::Backend>& be, const sr::Sesion& s,
                                               sr::EstadoSeguimiento estado) {
    sr::FiltroSeguimiento f;
    f.base.porPagina = 500;
    f.periodo = periodoDe(be, s).toStdString();
    f.estado = estado;
    auto r = be->residencias->buscar(s, f);
    return r.ok ? r.valor.elementos : std::vector<sr::ResumenResidencia>{};
}

int contarEstado(const std::vector<sr::EntregaDocumento>& v, sr::EstadoDoc e) {
    int n = 0;
    for (const auto& x : v) n += x.estado == e;
    return n;
}

// ---- Login ----

QLineEdit* campoLogin(PantallaLogin& l, const QString& nombre) {
    for (auto* le : l.findChildren<QLineEdit*>())
        if (le->accessibleName() == nombre) return le;
    return nullptr;
}

// Intenta entrar por el formulario real. Regresa el texto del error si lo hay.
QString intentarLogin(PantallaLogin& l, const QString& u, const QString& c) {
    campoLogin(l, "Usuario")->setText(u);
    campoLogin(l, "Contraseña")->setText(c);
    if (auto* b = boton(&l, "Entrar")) b->click();
    esperar(30);
    if (auto* e = etiquetaPorRol(&l, "errorCaja"); e && !e->isHidden()) return e->text();
    return {};
}

void pruebaLogin(const std::function<std::shared_ptr<sr::Backend>()>& nuevo) {
    escribir("--- 1. Login ---");
    auto be = nuevo();
    {
        PantallaLogin login(be->auth.get(), true);
        login.show();
        esperar(100);
        auto* boEntrar = boton(&login, "Entrar");
        comprobar("login: Entrar deshabilitado con campos vacíos", boEntrar && !boEntrar->isEnabled());
        const QString err = intentarLogin(login, "coordinacion", "mala");
        comprobar("login: contraseña incorrecta muestra la caja de error", !err.isEmpty(), err);
        comprobar("login: contraseña incorrecta conserva el usuario", campoLogin(login, "Usuario")->text() == "coordinacion");
        comprobar("login: contraseña incorrecta vacía la contraseña", campoLogin(login, "Contraseña")->text().isEmpty());
        comprobar("login: contraseña incorrecta no acepta el diálogo", login.result() != QDialog::Accepted);
        comprobar("login: la caja de error es visible", etiquetaPorRol(&login, "errorCaja") &&
                                                           etiquetaPorRol(&login, "errorCaja")->isVisible());
    }
    {
        PantallaLogin login(be->auth.get(), true);
        login.show();
        QString err;
        for (int i = 0; i < 5; ++i) err = intentarLogin(login, "rsalinas", "incorrecta" + QString::number(i));
        QString err6 = intentarLogin(login, "rsalinas", "asesor2026");  // la correcta, ya bloqueada
        const bool bloqueo = err.contains("bloque", Qt::CaseInsensitive) || err6.contains("bloque", Qt::CaseInsensitive);
        comprobar("login: 5 contraseñas incorrectas bloquean la cuenta con mensaje", bloqueo, err + " | " + err6);
        comprobar("login: cuenta bloqueada no deja entrar ni con la contraseña correcta", login.result() != QDialog::Accepted);
    }
    {
        PantallaLogin login(be->auth.get(), true);
        login.show();
        const QString err = intentarLogin(login, "coordinacion", "coord2026");
        comprobar("login: coordinacion/coord2026 acepta el diálogo", err.isEmpty() && login.result() == QDialog::Accepted, err);
        comprobar("login: la sesión es de coordinación", login.sesion().usuario == "coordinacion" &&
                                                            login.sesion().rol == sr::Rol::Coordinacion);
        auto v = abrirVentana(be, login.sesion());
        comprobar("login: abre la ventana principal", v->isVisible() && boton(v.get(), "Seguimiento"));
        bool cerro = false;
        QObject::connect(v.get(), &VentanaPrincipal::cerrarSesion, v.get(), [&] {
            cerro = true;
            v->close();
        });
        auto* salir = botonPorNombre(v.get(), "Cerrar sesión");
        comprobar("login: existe el botón Cerrar sesión", salir != nullptr);
        if (salir) salir->click();
        esperar(50);
        comprobar("logout: pulsar Cerrar sesión cierra la ventana principal", cerro && !v->isVisible());
        PantallaLogin otra(be->auth.get(), true);
        otra.show();
        esperar(50);
        comprobar("logout: vuelve el login vacío", otra.isVisible() && campoLogin(otra, "Usuario")->text().isEmpty());
        const QString err2 = intentarLogin(otra, "lgarza", "asesor2026");
        comprobar("login: lgarza/asesor2026 entra", err2.isEmpty() && otra.result() == QDialog::Accepted &&
                                                       otra.sesion().rol == sr::Rol::AsesorInterno, err2);
    }
    {
        PantallaLogin login(be->auth.get(), false);
        login.show();
        bool aviso = false;
        for (auto* l : login.findChildren<QLabel*>()) aviso |= l->property("rol").toString() == "avisoModo";
        comprobar("login: sin modo demostración no muestra el aviso", !aviso);
        PantallaLogin demo(be->auth.get(), true);
        bool avisoDemo = false;
        for (auto* l : demo.findChildren<QLabel*>()) avisoDemo |= l->property("rol").toString() == "avisoModo";
        comprobar("login: en modo demostración muestra el aviso", avisoDemo);
    }
}

// ---- Cambiar contraseña ----

void pruebaContrasena(const std::function<std::shared_ptr<sr::Backend>()>& nuevo) {
    escribir("--- 2. Cambiar contraseña ---");
    auto be = nuevo();
    auto v = ventanaDe(be, "coordinacion", "coord2026");
    if (!v) return comprobar("contraseña: abrir sesión", false);
    auto* llave = botonPorNombre(v.get(), "Cambiar contraseña");
    comprobar("contraseña: existe el botón de la llave", llave != nullptr);
    if (!llave) return;
    bool mismatch = false, cerroOk = false, sigueAbierto = false;
    const bool abrio = conPanel(v.get(), [&](Formulario* f) {
        auto c = campos(f);
        if (c.size() != 3) return;
        poner(c[0], "coord2026");
        poner(c[1], "NuevaClave2026");
        poner(c[2], "OtraDistinta");
        boton(f, "Cambiar contraseña")->click();
        mismatch = textoErrorCaja(f).contains("coinciden");
        sigueAbierto = f->isVisible();
        poner(c[2], "NuevaClave2026");
        boton(f, "Cambiar contraseña")->click();
        esperar(400);
        cerroOk = !f->isVisible();
    }, [&] { llave->click(); });
    comprobar("contraseña: el panel se abre", abrio);
    comprobar("contraseña: confirmación distinta muestra error", mismatch);
    comprobar("contraseña: con error el panel sigue abierto", sigueAbierto);
    comprobar("contraseña: cambio correcto cierra el panel", cerroOk);
    v.reset();
    sr::Sesion s;
    comprobar("contraseña: la anterior ya no entra", !entrar(be, "coordinacion", "coord2026", s));
    comprobar("contraseña: la nueva entra", entrar(be, "coordinacion", "NuevaClave2026", s));

    // Contraseña actual incorrecta: error del backend dentro del panel
    auto v2 = ventanaDe(be, "coordinacion", "NuevaClave2026");
    QString msg;
    conPanel(v2.get(), [&](Formulario* f) {
        auto c = campos(f);
        poner(c[0], "no es esta");
        poner(c[1], "OtraClave2027");
        poner(c[2], "OtraClave2027");
        boton(f, "Cambiar contraseña")->click();
        msg = textoErrorCaja(f);
        f->cerrar();
    }, [&] { botonPorNombre(v2.get(), "Cambiar contraseña")->click(); });
    comprobar("contraseña: actual incorrecta muestra el error del sistema", !msg.isEmpty(), msg);
}

// ---- Seguimiento ----

void pruebaSeguimiento(const std::function<std::shared_ptr<sr::Backend>()>& nuevo) {
    escribir("--- 3. Seguimiento como coordinación ---");
    auto be = nuevo();
    sr::Sesion s;
    auto v = ventanaDe(be, "coordinacion", "coord2026", &s);
    if (!v) return comprobar("seguimiento: abrir sesión", false);
    const auto porRevisar = residencias(be, s, sr::EstadoSeguimiento::PorRevisar);
    comprobar("seguimiento: hay al menos 2 residencias por revisar", porRevisar.size() >= 2,
              QString::number(porRevisar.size()));
    if (porRevisar.size() < 2) return;
    const int64_t r1 = porRevisar[0].residenciaId;
    const int64_t r2 = porRevisar[1].residenciaId;

    // Documentos: exactamente un separador entre filas visibles y ninguna fila vacía
    {
        v->abrirSeguimiento({sr::EstadoSeguimiento::PorRevisar, r1, false});
        esperar(200);
        QWidget* tarjeta = nullptr;
        for (auto* l : v->findChildren<QLabel*>())
            if (l->isVisible() && l->text().startsWith("Documentos de")) tarjeta = l->parentWidget();
        int filas = 0, lineas = 0, vacias = 0;
        if (tarjeta) {
            for (auto* w : tarjeta->findChildren<QFrame*>()) {
                const QString rol = w->property("rol").toString();
                if (rol == "doc" || rol == "docSel") {
                    ++filas;
                    bool hayTextoFila = false;
                    for (auto* l : w->findChildren<QLabel*>()) hayTextoFila |= !l->text().trimmed().isEmpty();
                    vacias += hayTextoFila ? 0 : 1;
                } else if (rol == "linea" && w->isVisible()) {
                    ++lineas;
                }
            }
        }
        comprobar("documentos: hay tarjeta con filas", tarjeta && filas > 0);
        comprobar("documentos: un separador entre filas y ninguno de más", lineas == filas - 1,
                  QString("%1 filas, %2 separadores").arg(filas).arg(lineas));
        comprobar("documentos: ninguna fila vacía", vacias == 0);
    }

    // Aprobar
    {
        auto antes = be->documentos->entregas(s, r1);
        auto resAntes = be->panel->resumen(s, periodoDe(be, s).toStdString());
        v->abrirSeguimiento({sr::EstadoSeguimiento::PorRevisar, r1, false});
        esperar(150);
        auto* aprobar = boton(v.get(), "Aprobar", true);
        comprobar("aprobar: aparece el botón Aprobar", aprobar != nullptr);
        if (aprobar) {
            aprobar->click();
            esperar(150);
            auto despues = be->documentos->entregas(s, r1);
            auto resDespues = be->panel->resumen(s, periodoDe(be, s).toStdString());
            comprobar("aprobar: un documento pasa a Aprobado",
                      contarEstado(despues.valor, sr::EstadoDoc::Completado) ==
                          contarEstado(antes.valor, sr::EstadoDoc::Completado) + 1);
            comprobar("aprobar: baja el contador de documentos por revisar",
                      resDespues.valor.documentosPorRevisar == resAntes.valor.documentosPorRevisar - 1,
                      QString("%1 -> %2").arg(resAntes.valor.documentosPorRevisar).arg(resDespues.valor.documentosPorRevisar));
            // contador del menú
            QString contador;
            bool visible = false;
            for (auto* l : v->findChildren<QLabel*>())
                if (l->property("rol").toString() == "contadorSide") {
                    contador = l->text();
                    visible = l->isVisible();
                }
            const bool esperado = resDespues.valor.porRevisar > 0;
            comprobar("aprobar: el contador del menú se actualiza",
                      (esperado && visible && contador == QString::number(resDespues.valor.porRevisar)) ||
                          (!esperado && !visible),
                      contador);
            comprobar("aprobar: el historial muestra Aprobado", hayTexto(v.get(), "Aprobado"));
        }
    }

    // Pedir correcciones
    {
        v->abrirSeguimiento({sr::EstadoSeguimiento::PorRevisar, r2, false});
        esperar(150);
        auto* pedir = boton(v.get(), "Pedir correcciones");
        comprobar("correcciones: aparece el botón Pedir correcciones", pedir != nullptr);
        if (pedir) {
            const QString cita = "Falta el cronograma firmado por el asesor externo";
            auto antes = be->documentos->entregas(s, r2);
            bool vacioRechazado = false, cerrado = false, errorVisible = false;
            const bool abrio = conPanel(v.get(), [&](Formulario* f) {
                auto c = campos(f);
                boton(f, "Pedir correcciones")->click();
                vacioRechazado = f->isVisible();
                errorVisible = erroresVisibles(f) > 0;
                esperar(300);
                vacioRechazado = vacioRechazado && f->isVisible();
                poner(c[0], cita);
                boton(f, "Pedir correcciones")->click();
                esperar(400);
                cerrado = !f->isVisible();
            }, [&] { pedir->click(); });
            esperar(150);
            comprobar("correcciones: el panel se abre", abrio);
            comprobar("correcciones: sin texto se rechaza y el panel sigue abierto", vacioRechazado);
            comprobar("correcciones: sin texto sale el mensaje bajo el campo", errorVisible);
            comprobar("correcciones: con texto el panel se cierra", cerrado);
            auto despues = be->documentos->entregas(s, r2);
            comprobar("correcciones: el documento queda Con correcciones",
                      contarEstado(despues.valor, sr::EstadoDoc::ConCorrecciones) >
                          contarEstado(antes.valor, sr::EstadoDoc::ConCorrecciones));
            // Con la pestaña "Por revisar" el residente sale de la lista; se reabre en Todos para ver su historial.
            v->abrirSeguimiento({sr::EstadoSeguimiento::Todos, r2, false});
            esperar(200);
            comprobar("correcciones: el historial muestra la cita", hayTexto(v.get(), cita));
            comprobar("correcciones: el historial dice Se pidieron correcciones", hayTexto(v.get(), "Se pidieron correcciones"));
        }
    }

    // Subir documento (el selector de archivos del sistema se sustituye por un archivo temporal)
    {
        const QString ruta = QDir::temp().filePath("prueba-flujos.pdf");
        QFile arch(ruta);
        if (arch.open(QIODevice::WriteOnly)) {
            arch.write("%PDF-1.4 prueba\n");
            arch.close();
        }
        qApp->setProperty("sr_archivo_prueba", ruta);
        v->abrirSeguimiento({sr::EstadoSeguimiento::Todos, r2, false});
        esperar(150);
        auto* subir = boton(v.get(), "Subir documento");
        comprobar("subir: existe el botón Subir documento", subir != nullptr);
        if (subir) {
            auto antes = be->documentos->entregas(s, r2);
            int opciones = 0;
            const bool abrio = conPanel(v.get(), [&](Formulario* f) {
                auto c = campos(f);
                if (auto* cb = qobject_cast<QComboBox*>(c.value(0))) {
                    opciones = cb->count();
                    cb->setCurrentIndex(cb->count() - 1);
                }
                boton(f, "Elegir archivo")->click();
                esperar(300);
            }, [&] { subir->click(); });
            comprobar("subir: el selector de formato abre en el panel lateral", abrio);
            comprobar("subir: el selector lista los formatos", opciones > 1, QString::number(opciones));
            auto despues = be->documentos->entregas(s, r2);
            bool nuevaEntrega = false;
            for (const auto& e : despues.valor) nuevaEntrega |= e.nombreArchivo == "prueba-flujos.pdf";
            comprobar("subir: elegir el formato sube el archivo", nuevaEntrega,
                      QString("%1 -> %2 entregas").arg(antes.valor.size()).arg(despues.valor.size()));
        }
        qApp->setProperty("sr_archivo_prueba", QVariant());
        // Cancelar el selector de formato no sube nada
        auto* subir2 = boton(v.get(), "Subir documento");
        if (subir2) {
            auto antes = be->documentos->entregas(s, r2).valor.size();
            conPanel(v.get(), [&](Formulario* f) { tecla(campos(f).value(0), Qt::Key_Escape); }, [&] { subir2->click(); });
            comprobar("subir: Esc en el selector no sube nada", be->documentos->entregas(s, r2).valor.size() == antes);
        }
    }
    v.reset();

    escribir("--- 4. Calificar como asesor interno ---");
    sr::Sesion sa;
    auto va = ventanaDe(be, "lgarza", "asesor2026", &sa);
    if (!va) return comprobar("calificar: abrir sesión como lgarza", false);
    const auto todas = residencias(be, sa, sr::EstadoSeguimiento::Todos);
    comprobar("calificar: lgarza ve al menos una residencia", !todas.empty());
    QPushButton* captura = nullptr;
    int64_t elegida = 0;
    for (const auto& r : todas) {
        va->abrirSeguimiento({sr::EstadoSeguimiento::Todos, r.residenciaId, false});
        esperar(120);
        captura = boton(va.get(), "Capturar calificación");
        if (captura) {
            elegida = r.residenciaId;
            break;
        }
    }
    comprobar("calificar: alguna residencia ofrece Capturar calificación", captura != nullptr);
    if (captura) {
        bool cerrado = false;
        const bool abrio = conPanel(va.get(), [&](Formulario* f) {
            auto c = campos(f);
            if (c.size() >= 1) poner(c[0], "95");
            boton(f, "Guardar calificación")->click();
            esperar(400);
            cerrado = !f->isVisible();
        }, [&] { captura->click(); });
        comprobar("calificar: el panel se abre", abrio);
        comprobar("calificar: guardar cierra el panel", cerrado);
        auto ev = be->evaluaciones->porResidencia(sa, elegida);
        bool guardada = false;
        for (const auto& e : ev.valor) guardada |= e.calificacion == 95.0;
        comprobar("calificar: la calificación 95 queda en el sistema", guardada);
        comprobar("calificar: la tarjeta muestra 95", hayTexto(va.get(), "95"));
    }
}

// ---- Formularios ----

void abrirYCerrar(VentanaPrincipal& v, const QString& nombre, const QString& botonTexto,
                  const std::function<void(Formulario*)>& cerrarCon, bool& aceptado) {
    auto* b = boton(&v, botonTexto);
    if (!b) {
        comprobar(nombre + ": existe el botón " + botonTexto, false);
        return;
    }
    bool cerrado = false;
    const bool abrio = conPanel(&v, [&](Formulario* f) {
        const bool fondo = v.property("panelAbierto").toBool();
        comprobar(nombre + ": el fondo queda bloqueado mientras el panel está abierto", fondo);
        cerrarCon(f);
        esperar(400);
        cerrado = !f->isVisible();
    }, [&] { b->click(); });
    aceptado = abrio;
    comprobar(nombre + ": el panel se abre y se cierra", abrio && cerrado);
    comprobar(nombre + ": el fondo se desbloquea al cerrar", !v.property("panelAbierto").toBool());
}

bool existeAlumno(const std::shared_ptr<sr::Backend>& be, const sr::Sesion& s, const std::string& matricula) {
    return be->alumnos->obtener(s, matricula).ok;
}

void pruebaFormularios(const std::function<std::shared_ptr<sr::Backend>()>& nuevo) {
    escribir("--- 5. Formularios en panel lateral ---");
    auto be = nuevo();
    sr::Sesion s;
    auto v = ventanaDe(be, "coordinacion", "coord2026", &s);
    if (!v) return comprobar("formularios: abrir sesión", false);

    // Estudiantes
    irA(*v, "Estudiantes");
    {
        bool ok = false;
        abrirYCerrar(*v, "estudiante Esc", "Registrar estudiante", [&](Formulario* f) {
            poner(campos(f).value(0), "21589999");
            tecla(campos(f).value(0), Qt::Key_Escape);
        }, ok);
        comprobar("estudiante Esc: no guarda nada", !existeAlumno(be, s, "21589999"));
        abrirYCerrar(*v, "estudiante clic en el velo", "Registrar estudiante", [&](Formulario* f) {
            poner(campos(f).value(0), "21589999");
            clicVelo(f);
        }, ok);
        comprobar("estudiante clic en el velo: no guarda nada", !existeAlumno(be, s, "21589999"));
        abrirYCerrar(*v, "estudiante Cancelar", "Registrar estudiante", [&](Formulario* f) { boton(f, "Cancelar")->click(); }, ok);

        int errores = 0;
        bool sigue = false;
        abrirYCerrar(*v, "estudiante obligatorios", "Registrar estudiante", [&](Formulario* f) {
            boton(f, "Registrar")->click();
            errores = erroresVisibles(f);
            sigue = f->isVisible();
            f->cerrar();
        }, ok);
        comprobar("estudiante obligatorios: submit vacío no cierra", sigue);
        comprobar("estudiante obligatorios: marca los campos vacíos", errores >= 2, QString::number(errores));

        abrirYCerrar(*v, "estudiante alta", "Registrar estudiante", [&](Formulario* f) {
            auto c = campos(f);
            poner(c[0], "21589999");
            poner(c[1], "Zoe Prueba Integral");
            poner(c[3], "l21589999@reynosa.tecnm.mx");
            tecla(c[1], Qt::Key_Return);  // Enter envía el formulario
        }, ok);
        comprobar("estudiante alta: el alumno existe en el sistema", existeAlumno(be, s, "21589999"));
        comprobar("estudiante alta: aparece en la lista", hayTexto(v.get(), "Zoe Prueba Integral"));
    }

    // Asesores: editar
    irA(*v, "Asesores");
    {
        auto editar = botones(v.get(), "Editar");
        comprobar("asesor: hay botones Editar", !editar.isEmpty());
        if (!editar.isEmpty()) {
            bool ok = false;
            abrirYCerrar(*v, "asesor editar", "Editar", [&](Formulario* f) {
                poner(campos(f).value(0), "Asesor Editado Prueba");
                boton(f, "Guardar cambios")->click();
            }, ok);
            comprobar("asesor editar: la lista muestra el nombre nuevo", hayTexto(v.get(), "Asesor Editado Prueba"));
            abrirYCerrar(*v, "asesor registrar vacío", "Registrar asesor", [&](Formulario* f) {
                boton(f, "Registrar")->click();
                comprobar("asesor registrar vacío: bloquea el envío", f->isVisible() && erroresVisibles(f) > 0);
                f->cerrar();
            }, ok);
        }
    }

    // Banco de proyectos: registrar y asignar
    irA(*v, "Banco de proyectos");
    {
        bool ok = false;
        abrirYCerrar(*v, "proyecto registrar", "Registrar proyecto", [&](Formulario* f) {
            auto c = campos(f);
            poner(c[0], "P-2099-001");
            poner(c[1], "Proyecto de prueba integral");
            poner(c[2], "Empresa Prueba SA");
            boton(f, "Registrar")->click();
        }, ok);
        comprobar("proyecto registrar: aparece en la lista", hayTexto(v.get(), "Proyecto de prueba integral"));
        bool asignado = false;
        for (auto* b : botones(v.get(), "Asignar residente")) {
            conPanel(v.get(), [&](Formulario* f) {
                auto c = campos(f);
                auto* cb = qobject_cast<QComboBox*>(c.value(0));
                if (cb && cb->findText("Zoe Prueba Integral", Qt::MatchContains) >= 0) {
                    poner(cb, "Zoe Prueba Integral");
                    boton(f, "Asignar")->click();
                    esperar(300);
                    asignado = !f->isVisible();
                } else {
                    f->cerrar();
                }
            }, [&] { b->click(); });
            if (asignado) break;
        }
        comprobar("proyecto asignar: se asigna un residente desde el panel", asignado);
        auto res = be->residencias->porAlumno(s, "21589999");
        comprobar("proyecto asignar: la residencia existe en el sistema", res.ok && !res.valor.empty());
    }

    // Fechas
    irA(*v, "Fechas");
    {
        bool ok = false;
        abrirYCerrar(*v, "fecha agregar", "Agregar fecha", [&](Formulario* f) {
            boton(f, "Agregar")->click();
            comprobar("fecha agregar: sin descripción bloquea el envío", f->isVisible() && erroresVisibles(f) > 0);
            auto c = campos(f);
            poner(c[0], "Entrega especial de prueba integral");
            poner(c[1], QDate::currentDate().addDays(3).toString(Qt::ISODate));
            boton(f, "Agregar")->click();
        }, ok);
        comprobar("fecha agregar: aparece en la lista", hayTexto(v.get(), "Entrega especial de prueba integral"));
    }
}

void pruebaAdmin(const std::function<std::shared_ptr<sr::Backend>()>& nuevo) {
    escribir("--- 5b. Formularios de administración ---");
    auto be = nuevo();
    sr::Sesion s;
    auto v = ventanaDe(be, "admin", "admin2026", &s);
    if (!v) return comprobar("admin: abrir sesión", false);
    irA(*v, "Usuarios");
    bool ok = false;
    abrirYCerrar(*v, "usuario crear", "Crear usuario", [&](Formulario* f) {
        boton(f, "Crear")->click();
        comprobar("usuario crear: sin datos bloquea el envío", f->isVisible() && erroresVisibles(f) > 0);
        auto c = campos(f);
        poner(c[0], "nuevo.prueba");
        poner(c[1], "Usuario Nuevo Prueba");
        poner(c[2], "Coordinaci");
        poner(c[3], "Clave2026Nueva");
        boton(f, "Crear")->click();
    }, ok);
    comprobar("usuario crear: aparece en la lista", hayTexto(v.get(), "Usuario Nuevo Prueba"));
    sr::Sesion s2;
    comprobar("usuario crear: el usuario nuevo puede entrar", entrar(be, "nuevo.prueba", "Clave2026Nueva", s2));

    // Restablecer: se busca el botón de la fila del usuario nuevo (la última fila) y se usa el último botón
    auto rest = botones(v.get(), "Restablecer contraseña");
    comprobar("usuario restablecer: hay botones Restablecer contraseña", !rest.isEmpty());
    if (!rest.isEmpty()) {
        const bool abrio = conPanel(v.get(), [&](Formulario* f) {
            boton(f, "Restablecer")->click();
            comprobar("usuario restablecer: vacío bloquea el envío", f->isVisible() && erroresVisibles(f) > 0);
            poner(campos(f).value(0), "Restablecida2026");
            boton(f, "Restablecer")->click();
            esperar(300);
        }, [&] { rest.last()->click(); });
        comprobar("usuario restablecer: el panel abre y guarda", abrio);
        // La última fila de la lista no es necesariamente el usuario nuevo: se prueba con cualquiera
        sr::Sesion s3;
        const bool algunaNueva = entrar(be, "nuevo.prueba", "Restablecida2026", s3) ||
                                 entrar(be, "admin", "Restablecida2026", s3) ||
                                 entrar(be, "coordinacion", "Restablecida2026", s3) ||
                                 entrar(be, "lgarza", "Restablecida2026", s3) ||
                                 entrar(be, "rsalinas", "Restablecida2026", s3) ||
                                 entrar(be, "21580123", "Restablecida2026", s3);
        comprobar("usuario restablecer: alguna cuenta entra con la contraseña nueva", algunaNueva);
    }
    // Esc cancela
    bool ok2 = false;
    abrirYCerrar(*v, "usuario Esc", "Crear usuario", [&](Formulario* f) { tecla(campos(f).value(0), Qt::Key_Escape); }, ok2);
}

// ---- Navegación y búsqueda ----

QString moduloActivo(VentanaPrincipal& v) {
    for (auto* b : v.findChildren<QPushButton*>())
        if (b->property("rol").toString() == "nav" && b->isChecked()) return b->text();
    return {};
}

void pruebaNavegacion(const std::function<std::shared_ptr<sr::Backend>()>& nuevo) {
    escribir("--- 6. Navegación ---");
    auto be = nuevo();
    struct U { const char* usuario; const char* clave; };
    for (const U u : {U{"coordinacion", "coord2026"}, U{"lgarza", "asesor2026"}, U{"admin", "admin2026"},
                      U{"rsalinas", "asesor2026"}, U{"21580123", "alumno2026"}}) {
        auto v = ventanaDe(be, u.usuario, u.clave);
        if (!v) {
            comprobar(QString("navegación %1: abrir sesión").arg(u.usuario), false);
            continue;
        }
        QStringList modulos;
        bool todoBien = true;
        for (auto* b : v->findChildren<QPushButton*>()) {
            if (b->property("rol").toString() != "nav") continue;
            b->click();
            esperar(100);
            modulos << b->text();
            auto* pila = v->findChild<QStackedWidget*>();
            const bool visible = pila && pila->currentWidget() && pila->currentWidget()->isVisible() && b->isChecked();
            const QPixmap p = v->grab();  // fuerza el pintado de la pantalla
            if (!visible || p.isNull()) {
                todoBien = false;
                escribir("  módulo con problema: " + b->text());
            }
        }
        comprobar(QString("navegación %1: abre %2 módulos sin falla (%3)").arg(u.usuario).arg(modulos.size()).arg(modulos.join(", ")),
                  todoBien && !modulos.isEmpty());
    }

    // Ctrl+K y búsqueda
    auto v = ventanaDe(be, "coordinacion", "coord2026");
    if (!v) return comprobar("búsqueda: abrir sesión", false);
    irA(*v, "Inicio");
    Buscador* bus = nullptr;
    for (auto* b : v->findChildren<Buscador*>())
        if (b->isVisible()) bus = b;
    comprobar("búsqueda: Inicio tiene el buscador", bus != nullptr);
    if (!bus) return;
    v->activateWindow();
    esperar(100);
    bus->clearFocus();
    tecla(v.get(), Qt::Key_K, Qt::ControlModifier, "\x0b");
    esperar(60);
    comprobar("búsqueda: Ctrl+K da el foco al buscador", bus->hasFocus(),
              "si falla solo aquí, puede ser que la ventana no esté activa en este equipo");
    bus->setFocus();
    escribirTexto(bus, "Ana");
    esperar(500);
    QListWidget* popup = nullptr;
    for (auto* w : QApplication::topLevelWidgets())
        if (auto* l = qobject_cast<QListWidget*>(w); l && l->isVisible() && l->property("rol").toString() == "popupBusqueda") popup = l;
    const bool hay = popup && popup->isVisible() && popup->count() > 0 && !popup->item(0)->text().startsWith("Sin resultados");
    comprobar("búsqueda: 'Ana' devuelve resultados", hay, popup ? QString::number(popup->count()) : "sin popup");
    if (hay) {
        const QString antes = moduloActivo(*v);
        tecla(bus, Qt::Key_Return);
        esperar(250);
        const QString despues = moduloActivo(*v);
        comprobar("búsqueda: elegir un resultado navega", despues != antes && !despues.isEmpty(), antes + " -> " + despues);
    }
}

// ---- Retroalimentación de coordinación ----

// Texto visible de una ventana: etiquetas, botones y marcadores de los campos.
QString textoVisible(QWidget* raiz) {
    QStringList t;
    for (auto* l : raiz->findChildren<QLabel*>())
        if (l->isVisible()) t << l->text();
    for (auto* b : raiz->findChildren<QPushButton*>())
        if (b->isVisible()) t << b->text() << b->toolTip();
    for (auto* e : raiz->findChildren<QLineEdit*>())
        if (e->isVisible()) t << e->placeholderText();
    return t.join(QChar(0x0A));
}

void pruebaRetroalimentacion(const std::function<std::shared_ptr<sr::Backend>()>& nuevo) {
    escribir("--- 7. Retroalimentación: asesor ve y abre documentos, sin número de empleado, número de control ---");
    auto be = nuevo();

    // El asesor ve y puede abrir cada documento de su residente.
    sr::Sesion sa;
    auto va = ventanaDe(be, "lgarza", "asesor2026", &sa);
    if (!va) return comprobar("asesor documentos: abrir sesión como lgarza", false);
    const auto suyas = residencias(be, sa, sr::EstadoSeguimiento::Todos);
    int abrirTotal = 0, entregados = 0;
    bool pasoDeRevision = false, pasoAbrirArchivo = false;
    for (const auto& r : suyas) {
        va->abrirSeguimiento({sr::EstadoSeguimiento::Todos, r.residenciaId, false});
        esperar(150);
        auto ent = be->documentos->entregas(sa, r.residenciaId);
        if (ent.ok) entregados += static_cast<int>(ent.valor.size());
        const auto abrir = botones(va.get(), "Abrir");
        abrirTotal += abrir.size();
        for (auto* b : abrir) b->click();  // en la prueba no abre programas: solo no debe fallar
        pasoDeRevision |= hayTexto(va.get(), "que subió la coordinación");
        pasoAbrirArchivo |= boton(va.get(), "Abrir archivo") != nullptr;
    }
    comprobar("asesor documentos: lgarza ve residencias", !suyas.empty());
    comprobar("asesor documentos: cada documento entregado tiene su botón Abrir", entregados > 0 && abrirTotal >= entregados,
              QString("%1 documentos, %2 botones").arg(entregados).arg(abrirTotal));
    comprobar("asesor siguiente paso: dice que revise lo que subió la coordinación", pasoDeRevision);
    comprobar("asesor siguiente paso: ofrece Abrir archivo", pasoAbrirArchivo);
    va.reset();

    // Coordinación conserva su paso: aprobar o pedir correcciones.
    auto vc = ventanaDe(be, "coordinacion", "coord2026");
    if (vc) {
        vc->abrirSeguimiento({sr::EstadoSeguimiento::PorRevisar, 0, false});
        esperar(150);
        comprobar("coordinación siguiente paso: sigue ofreciendo Aprobar", boton(vc.get(), "Aprobar", true) != nullptr);
        comprobar("coordinación siguiente paso: los documentos también tienen Abrir", !botones(vc.get(), "Abrir").isEmpty());
    }
    vc.reset();

    // Formulario de asesores sin número de empleado; ningún "Matrícula" a la vista.
    auto vad = ventanaDe(be, "admin", "admin2026");
    if (!vad) return comprobar("asesor formulario: abrir sesión como admin", false);
    irA(*vad, "Asesores");
    if (auto* reg = boton(vad.get(), "Registrar asesor")) {
        bool sinNumero = false, conNombre = false;
        const bool abrio = conPanel(vad.get(), [&](Formulario* f) {
            const QString t = textoVisible(f);
            sinNumero = !t.contains("empleado", Qt::CaseInsensitive);
            conNombre = t.contains("Nombre completo");
            f->cerrar();
        }, [&] { reg->click(); });
        comprobar("asesor formulario: se abre", abrio && conNombre);
        comprobar("asesor formulario: no pide número de empleado", sinNumero);
    } else {
        comprobar("asesor formulario: existe Registrar asesor", false);
    }
    comprobar("asesores lista: no muestra número de empleado", !textoVisible(vad.get()).contains("empleado", Qt::CaseInsensitive));
    vad.reset();

    struct U { const char* usuario; const char* clave; };
    for (const U u : {U{"coordinacion", "coord2026"}, U{"admin", "admin2026"}, U{"lgarza", "asesor2026"}}) {
        auto v = ventanaDe(be, u.usuario, u.clave);
        if (!v) {
            comprobar(QString("número de control %1: abrir sesión").arg(u.usuario), false);
            continue;
        }
        QString malos;
        for (auto* b : v->findChildren<QPushButton*>()) {
            if (b->property("rol").toString() != "nav") continue;
            b->click();
            esperar(120);
            if (textoVisible(v.get()).contains("matr", Qt::CaseInsensitive)) malos += b->text() + " ";
        }
        comprobar(QString("número de control %1: ninguna pantalla dice matrícula").arg(u.usuario), malos.isEmpty(), malos);
    }
    auto ve = ventanaDe(be, "admin", "admin2026");
    if (ve) {
        irA(*ve, "Estudiantes");
        if (auto* reg = boton(ve.get(), "Registrar estudiante")) {
            bool limpio = false;
            conPanel(ve.get(), [&](Formulario* f) {
                const QString t = textoVisible(f);
                limpio = t.contains("Número de control") && !t.contains("matr", Qt::CaseInsensitive);
                f->cerrar();
            }, [&] { reg->click(); });
            comprobar("número de control: el formulario de estudiantes dice Número de control", limpio);
        }
    }
}

}  // namespace

int correrPruebaFlujos(const std::function<std::shared_ptr<sr::Backend>()>& crearBackend) {
    // Red de seguridad: si algo se cuelga, la prueba termina con falla en vez de quedarse esperando.
    QTimer guardia;
    guardia.setSingleShot(true);
    QObject::connect(&guardia, &QTimer::timeout, [] {
        escribir("FALLA la prueba tardó más de 4 minutos y se detuvo");
        std::_Exit(2);
    });
    guardia.start(240000);
    qApp->setProperty("sr_prueba", true);  // las pantallas no abren programas externos

    pruebaLogin(crearBackend);
    pruebaContrasena(crearBackend);
    pruebaSeguimiento(crearBackend);
    pruebaFormularios(crearBackend);
    pruebaAdmin(crearBackend);
    pruebaNavegacion(crearBackend);
    pruebaRetroalimentacion(crearBackend);

    escribir(QString("Resultado: %1 comprobaciones, %2 fallas").arg(g_total).arg(g_fallas));
    return g_fallas == 0 ? 0 : 1;
}
