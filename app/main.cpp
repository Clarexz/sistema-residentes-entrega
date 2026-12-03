#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QTimer>

#include "nucleo/Estilo.h"
#include "nucleo/PruebaFlujos.h"
#include "nucleo/VentanaPrincipal.h"
#include "pantallas/login/PantallaLogin.h"
#include "sr/api.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Sistema Residentes");
    QApplication::setOrganizationName("ITR");
    estilo::aplicar(app);
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser args;
    args.addHelpOption();
    args.addOption({"usuario", "Abre la sesión sin pasar por el login (para pruebas).", "usuario"});
    args.addOption({"contrasena", "Contraseña de ese usuario.", "contrasena"});
    args.addOption({"config", "Ruta de config.ini.", "ruta"});
    args.addOption({"captura", "Guarda una imagen de cada pantalla en esta carpeta y sale.", "carpeta"});
    args.addOption({"alto", "Alto de la ventana en --captura (por omisión 900), p. ej. 1400 para ver Inicio completo.", "pixeles"});
    args.addOption({"ancho", "Ancho de la ventana en --captura (por omisión 1440; el mínimo es 1180).", "pixeles"});
    args.addOption({"prueba", "Corre la prueba de flujos de punta a punta con el backend simulado y sale (0 = todo bien)."});
    args.process(app);

    if (args.isSet("prueba")) {
#ifdef _WIN32
        // La app es de ventanas: si nadie redirigió la salida, se usa la consola desde la que se lanzó.
        if (!GetStdHandle(STD_OUTPUT_HANDLE) && AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE* salida = nullptr;
            freopen_s(&salida, "CONOUT$", "w", stdout);
        }
#endif
        return correrPruebaFlujos([] {
            auto b = sr::crearBackend(sr::Config{});
            return b.ok ? b.valor : std::shared_ptr<sr::Backend>();
        });
    }

    // config.ini: --config, si no el del directorio actual y si no el de ProgramData.
    QString rutaConfig;
    if (args.isSet("config")) {
        rutaConfig = args.value("config");
    } else if (QFileInfo::exists("config.ini")) {
        rutaConfig = "config.ini";
    } else {
        const QString pd = qEnvironmentVariable("ProgramData", "C:/ProgramData");
        const QString candidata = QDir(pd).filePath("SistemaResidentes/config.ini");
        if (QFileInfo::exists(candidata)) rutaConfig = candidata;
    }

    sr::Config config;
    if (!rutaConfig.isEmpty() && QFileInfo::exists(rutaConfig)) {
        auto rc = sr::cargarConfig(rutaConfig.toStdString());
        if (!rc.ok) {
            QMessageBox::critical(nullptr, "Sistema Residentes", QString::fromStdString(rc.mensaje));
            return 1;
        }
        config = rc.valor;
    }
    const bool demostracion = config.modo == sr::Config::Modo::Mock;
    auto backend = sr::crearBackend(config);
    if (!backend.ok) {
        QMessageBox::critical(nullptr, "Sistema Residentes", QString::fromStdString(backend.mensaje));
        return 1;
    }

    const bool captura = args.isSet("captura");
    const bool automatico = args.isSet("usuario") || captura;

    if (captura) {
        QDir().mkpath(args.value("captura"));
        PantallaLogin login(backend.valor->auth.get(), demostracion);
        login.resize(1440, 900);
        login.show();
        QCoreApplication::processEvents();
        login.grab().save(QDir(args.value("captura")).filePath("login.png"));
        login.hide();
    }

    // La app se queda en este ciclo: login, ventana principal y, al cerrar sesión, login otra vez.
    bool primera = true;
    for (;;) {
        sr::Sesion sesion;
        if (automatico && primera) {
            const std::string u = args.isSet("usuario") ? args.value("usuario").toStdString() : "coordinacion";
            const std::string c = args.isSet("contrasena") ? args.value("contrasena").toStdString() : "coord2026";
            auto r = backend.valor->auth->iniciarSesion(u, c);
            if (!r.ok) {
                QMessageBox::critical(nullptr, "Iniciar sesión", QString::fromStdString(r.mensaje));
                return 1;
            }
            sesion = r.valor;
        } else {
            PantallaLogin login(backend.valor->auth.get(), demostracion);
            if (login.exec() != QDialog::Accepted) return 0;
            sesion = login.sesion();
        }
        primera = false;

        Contexto ctx;
        ctx.backend = backend.valor;
        ctx.sesion = sesion;
        if (auto p = ctx.backend->panel->periodos(ctx.sesion); p.ok && !p.valor.vigente.empty())
            ctx.periodo = QString::fromStdString(p.valor.vigente);
        VentanaPrincipal ventana(std::move(ctx));
        bool cerro = false;
        QObject::connect(&ventana, &VentanaPrincipal::cerrarSesion, &ventana, [&] {
            cerro = true;
            ventana.close();
        });

        if (captura) {
            const int ancho = args.isSet("ancho") ? qMax(1180, args.value("ancho").toInt()) : 1440;
            const int alto = args.isSet("alto") ? qMax(700, args.value("alto").toInt()) : 900;
            // Con --alto o --ancho la ventana se pinta sin mostrarse: así el sistema no la recorta al tamaño de la pantalla.
            if (args.isSet("alto") || args.isSet("ancho")) ventana.setAttribute(Qt::WA_DontShowOnScreen);
            ventana.resize(ancho, alto);
            ventana.show();
            QTimer::singleShot(300, &ventana, [&] {
                ventana.capturarTodo(args.value("captura"));
                app.quit();
            });
            return app.exec();
        }

        ventana.show();
        auto cierre = QObject::connect(&app, &QGuiApplication::lastWindowClosed, &app, &QApplication::quit);
        app.exec();
        QObject::disconnect(cierre);
        if (!cerro) return 0;
    }
}
