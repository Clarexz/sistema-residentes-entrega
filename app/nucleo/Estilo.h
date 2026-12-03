#pragma once
// Tokens del diseño (docs/diseno-interfaz.md). Regla 60/30/10, solo modo claro.
// claro.qss usa los mismos valores; si cambias uno aquí, cámbialo allá.
#include <QColor>

class QApplication;

namespace estilo {

// 60 · neutro
inline const QColor kFondo{"#E8EDF4"};
inline const QColor kSup{"#FFFFFF"};
inline const QColor kSup2{"#F5F7FB"};
inline const QColor kBorde{"#D3DBE7"};
// 30 · marino
inline const QColor kMarino{"#1B2A4A"};
inline const QColor kMarino2{"#2A3D66"};
inline const QColor kMarinoTxt{"#C9D3E6"};
// 10 · acento (solo acción principal y progreso)
inline const QColor kAcento{"#CDEB3A"};
// Semánticos
inline const QColor kAviso{"#F0A531"};
inline const QColor kError{"#DE4146"};
// Texto
inline const QColor kTexto{"#1B2A4A"};
inline const QColor kTexto2{"#5A6782"};
inline const QColor kTexto3{"#7A86A0"};

inline constexpr int kRadioTarjeta = 18;
inline constexpr int kRadioInterno = 14;
inline constexpr int kRadioEstado = 6;

// Registra las fuentes Fira, fija la fuente base y carga claro.qss.
// Regresa false si falta algún recurso (la app sigue con la fuente del sistema).
bool aplicar(QApplication& app);

}  // namespace estilo
