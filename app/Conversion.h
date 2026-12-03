#pragma once
// Único lugar que convierte entre los tipos del contrato (sr/api.h) y los de Qt.
#include <QDate>
#include <QString>
#include <QStringList>

#include "sr/api.h"

namespace conv {

inline QString q(const std::string& s) { return QString::fromStdString(s); }
inline std::string s(const QString& q) { return q.trimmed().toStdString(); }

// "2026-11-20" o "2026-11-20 10:15:00" -> QDate
inline QDate fecha(const std::string& iso) {
    return QDate::fromString(q(iso).left(10), Qt::ISODate);
}

inline const QStringList& mesesCortos() {
    static const QStringList m{"ene", "feb", "mar", "abr", "may", "jun",
                               "jul", "ago", "sep", "oct", "nov", "dic"};
    return m;
}
inline const QStringList& mesesLargos() {
    static const QStringList m{"Enero", "Febrero", "Marzo",      "Abril",   "Mayo",      "Junio",
                               "Julio", "Agosto",  "Septiembre", "Octubre", "Noviembre", "Diciembre"};
    return m;
}

// "20 nov"
inline QString fechaCorta(const std::string& iso) {
    const QDate d = fecha(iso);
    if (!d.isValid()) return "—";
    return QStringLiteral("%1 %2").arg(d.day()).arg(mesesCortos()[d.month() - 1]);
}

// "AAAA-MM" -> "Noviembre"
inline QString nombreMes(const std::string& aaaamm) {
    const int m = q(aaaamm).mid(5, 2).toInt();
    return (m >= 1 && m <= 12) ? mesesLargos()[m - 1] : q(aaaamm);
}

// Periodo vigente según la fecha: AGO-DIC o ENE-JUN del año. Julio cuenta como ENE-JUN.
inline QString periodoDe(const QDate& d) {
    return d.month() >= 8 ? QStringLiteral("AGO-DIC %1").arg(d.year())
                          : QStringLiteral("ENE-JUN %1").arg(d.year());
}
// "AGO-DIC 2026" -> "Ago–Dic 2026"
inline QString periodoBonito(const QString& p) {
    const QStringList partes = p.split(' ');
    if (partes.size() != 2) return p;
    QStringList ms = partes[0].split('-');
    for (auto& m : ms) m = m.left(1) + m.mid(1).toLower();
    return ms.join(QStringLiteral("–")) + " " + partes[1];
}

// Quita títulos como "Mtra.", "Dr.", "Ing." del inicio.
inline QStringList sinTitulo(const QString& nombre) {
    QStringList p = nombre.split(' ', Qt::SkipEmptyParts);
    while (p.size() > 1 && p.first().endsWith('.')) p.removeFirst();
    return p;
}

// "Ana Sofía Hernández López" -> "AH" (primer nombre y primer apellido)
inline QString iniciales(const QString& nombre) {
    const QStringList p = sinTitulo(nombre);
    if (p.isEmpty()) return "?";
    if (p.size() == 1) return p[0].left(2).toUpper();
    const QString ap = p.size() >= 4 ? p[2] : p[1];
    return (p[0].left(1) + ap.left(1)).toUpper();
}
inline QString primerNombre(const QString& nombre) {
    const QStringList p = sinTitulo(nombre);
    return p.isEmpty() ? nombre : p.first();
}
// "Ana Sofía Hernández López" -> "Ana Hernández" (los títulos se conservan: "Mtra. Laura Garza")
inline QString nombreCorto(const QString& nombre) {
    const QStringList p = nombre.split(' ', Qt::SkipEmptyParts);
    if (!p.isEmpty() && p.first().endsWith('.')) {
        const QStringList r = sinTitulo(nombre);
        return p.first() + " " + (r.size() >= 3 ? r[0] + " " + r[r.size() >= 4 ? 2 : 1] : r.join(' '));
    }
    if (p.size() < 2) return nombre;
    return p[0] + " " + (p.size() >= 4 ? p[2] : p[1]);
}

inline QString carreraCorta(const std::string& carrera) {
    const QString c = q(carrera);
    if (c.contains("Industrial")) return "Ing. Industrial";
    if (c.contains("Tecnolog")) return "Ing. en TIC";
    return c;
}

inline QString textoEstado(sr::EstadoDoc e) {
    switch (e) {
        case sr::EstadoDoc::Pendiente: return "Sin entregar";
        case sr::EstadoDoc::Entregado: return "Por revisar";
        case sr::EstadoDoc::EnRevision: return "Por revisar";
        case sr::EstadoDoc::ConCorrecciones: return "Con correcciones";
        case sr::EstadoDoc::Completado: return "Aprobado";
    }
    return {};
}
// Clave para el QSS de EtiquetaEstado: ok, rev, obs, pend.
inline QString claseEstado(sr::EstadoDoc e) {
    switch (e) {
        case sr::EstadoDoc::Entregado:
        case sr::EstadoDoc::EnRevision: return "rev";
        case sr::EstadoDoc::ConCorrecciones: return "obs";
        case sr::EstadoDoc::Completado: return "ok";
        default: return "pend";
    }
}
inline QString textoSeguimiento(sr::EstadoSeguimiento e) {
    switch (e) {
        case sr::EstadoSeguimiento::PorRevisar: return "Por revisar";
        case sr::EstadoSeguimiento::ConCorrecciones: return "Con correcciones";
        case sr::EstadoSeguimiento::SinEntregar: return "Sin entregar";
        case sr::EstadoSeguimiento::Terminado: return "Terminado";
        default: return "Todos";
    }
}
inline QString claseSeguimiento(sr::EstadoSeguimiento e) {
    switch (e) {
        case sr::EstadoSeguimiento::PorRevisar: return "rev";
        case sr::EstadoSeguimiento::ConCorrecciones: return "obs";
        case sr::EstadoSeguimiento::Terminado: return "ok";
        default: return "pend";
    }
}

inline QString textoRol(sr::Rol r) {
    switch (r) {
        case sr::Rol::Administrador: return "Administrador";
        case sr::Rol::Coordinacion: return "Coordinación de residencias";
        case sr::Rol::AsesorInterno: return "Asesor interno";
        case sr::Rol::AsesorExterno: return "Asesor externo";
        case sr::Rol::Alumno: return "Alumno";
    }
    return {};
}

inline QString tamano(int64_t bytes) {
    if (bytes <= 0) return "—";
    if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg(qRound(bytes / 1024.0));
    return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
}

inline QString plural(int n, const QString& uno, const QString& varios) {
    return QStringLiteral("%1 %2").arg(n).arg(n == 1 ? uno : varios);
}

}  // namespace conv
