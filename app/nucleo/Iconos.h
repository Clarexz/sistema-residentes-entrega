#pragma once
// Íconos Lucide (recursos/iconos/*.svg, licencia ISC). Única familia de íconos de la app.
#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>

namespace iconos {

// Pinta el ícono `nombre` (p. ej. "house") del color pedido, a `lado` px lógicos.
// Usa caché por nombre, color y tamaño. Si el ícono no existe regresa un pixmap vacío.
QPixmap pixmap(const QString& nombre, const QColor& color, int lado = 18, qreal escala = 1.0);

// Igual que pixmap(), listo para QPushButton/QAction (incluye 1x y 2x).
QIcon icono(const QString& nombre, const QColor& color, int lado = 18);

}  // namespace iconos
