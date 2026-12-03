#include "nucleo/Estilo.h"

#include <QApplication>
#include <QFile>
#include <QFontDatabase>

namespace estilo {

bool aplicar(QApplication& app) {
    bool ok = true;
    for (const char* ruta : {":/fuentes/FiraSans-Regular.ttf", ":/fuentes/FiraSans-Medium.ttf",
                             ":/fuentes/FiraSans-SemiBold.ttf", ":/fuentes/FiraCode.ttf"}) {
        if (QFontDatabase::addApplicationFont(ruta) < 0) ok = false;
    }

    QFont base("Fira Sans");
    base.setPixelSize(14);  // cuerpo de 14 px, como la maqueta
    base.setHintingPreference(QFont::PreferNoHinting);
    app.setFont(base);

    QFile qss(":/estilo/claro.qss");
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
    } else {
        ok = false;
    }
    return ok;
}

}  // namespace estilo
