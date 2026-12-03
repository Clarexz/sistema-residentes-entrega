#include "nucleo/Iconos.h"

#include <QFile>
#include <QHash>
#include <QPainter>
#include <QSvgRenderer>

namespace iconos {

namespace {
// Grosor de trazo del diseño: 1.9 (Lucide trae 2).
QByteArray svgConColor(const QString& nombre, const QColor& color) {
    QFile f(QStringLiteral(":/iconos/%1.svg").arg(nombre));
    if (!f.open(QIODevice::ReadOnly)) return {};
    QByteArray svg = f.readAll();
    svg.replace("currentColor", color.name().toUtf8());
    svg.replace("stroke-width=\"2\"", "stroke-width=\"1.9\"");
    return svg;
}
}  // namespace

QPixmap pixmap(const QString& nombre, const QColor& color, int lado, qreal escala) {
    static QHash<QString, QPixmap> cache;
    const QString llave = QStringLiteral("%1|%2|%3|%4").arg(nombre, color.name()).arg(lado).arg(escala);
    if (auto it = cache.constFind(llave); it != cache.constEnd()) return *it;

    QSvgRenderer render(svgConColor(nombre, color));
    if (!render.isValid()) return {};

    const int px = qRound(lado * escala);
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    {
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        render.render(&p);
    }
    pm.setDevicePixelRatio(escala);
    cache.insert(llave, pm);
    return pm;
}

QIcon icono(const QString& nombre, const QColor& color, int lado) {
    QIcon i;
    i.addPixmap(pixmap(nombre, color, lado, 1.0));
    i.addPixmap(pixmap(nombre, color, lado, 2.0));
    return i;
}

}  // namespace iconos
