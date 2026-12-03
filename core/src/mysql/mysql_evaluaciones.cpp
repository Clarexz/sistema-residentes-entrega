// MySqlEvaluaciones (RF-12, RF-16). Mismas reglas y mensajes que MockEvaluaciones.
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

Result<std::vector<Evaluacion>> MySqlEvaluaciones::porResidencia(const Sesion& s,
                                                                 int64_t residenciaId) {
    using R = Result<std::vector<Evaluacion>>;
    if (!permitido(s.rol, Accion::VerEvaluaciones)) return sinPermiso<std::vector<Evaluacion>>();
    return protegido<std::vector<Evaluacion>>([&]() -> R {
        auto ex = c_->preparar("SELECT 1 FROM residencia WHERE id = ?");
        ex->setInt64(1, residenciaId);
        std::unique_ptr<sql::ResultSet> re(ex->executeQuery());
        if (!re->next()) {
            return noEncontrado<std::vector<Evaluacion>>("No se encontró la residencia.");
        }
        auto ps = c_->preparar(
            "SELECT id, residencia_id, numero, asesor_id, calificacion, observaciones, "
            "DATE_FORMAT(fecha, '%Y-%m-%d') AS fecha FROM evaluacion WHERE residencia_id = ? "
            "ORDER BY numero, asesor_id");
        ps->setInt64(1, residenciaId);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        std::vector<Evaluacion> r;
        while (rs->next()) {
            r.push_back({rs->getInt64("id"), rs->getInt64("residencia_id"), rs->getInt("numero"),
                         rs->getInt64("asesor_id"),
                         static_cast<double>(rs->getDouble("calificacion")),
                         texto(*rs, "observaciones"), texto(*rs, "fecha")});
        }
        return R::exito(std::move(r));
    });
}

Result<int64_t> MySqlEvaluaciones::registrar(const Sesion& s, const Evaluacion& entrada) {
    if (!permitido(s.rol, Accion::CalificarEvaluaciones)) return sinPermiso<int64_t>();
    Evaluacion e = entrada;
    if (auto m = validarEvaluacion(e); !m.empty()) return datosInvalidos<int64_t>(m);
    e.observaciones = recortar(e.observaciones);

    return protegido<int64_t>([&]() -> Result<int64_t> {
        auto res = c_->preparar(
            "SELECT asesor_interno_id, asesor_externo_id FROM residencia WHERE id = ?");
        res->setInt64(1, e.residenciaId);
        std::unique_ptr<sql::ResultSet> rr(res->executeQuery());
        if (!rr->next()) return noEncontrado<int64_t>("No se encontró la residencia.");
        const int64_t interno = id(*rr, "asesor_interno_id");
        const int64_t externo = id(*rr, "asesor_externo_id");
        rr.reset();
        if (e.asesorId != interno && e.asesorId != externo) {
            return datosInvalidos<int64_t>("El asesor no está asignado a esta residencia.");
        }

        // Un asesor solo califica a nombre propio (asesor.usuario_id = su usuario);
        // el administrador puede capturar por él.
        if (s.rol == Rol::AsesorInterno || s.rol == Rol::AsesorExterno) {
            auto propio = c_->preparar("SELECT 1 FROM asesor WHERE id = ? AND usuario_id = ?");
            propio->setInt64(1, e.asesorId);
            propio->setInt64(2, s.usuarioId);
            std::unique_ptr<sql::ResultSet> rp(propio->executeQuery());
            if (!rp->next()) {
                return Result<int64_t>::error(
                    codigo::kNoAutorizado,
                    "Solo el asesor asignado puede registrar esta calificación.");
            }
        }

        auto dup = c_->preparar(
            "SELECT 1 FROM evaluacion WHERE residencia_id = ? AND numero = ? AND asesor_id = ?");
        dup->setInt64(1, e.residenciaId);
        dup->setInt(2, e.numero);
        dup->setInt64(3, e.asesorId);
        std::unique_ptr<sql::ResultSet> rd(dup->executeQuery());
        if (rd->next()) {
            return Result<int64_t>::error(codigo::kDuplicado,
                                          "Esa evaluación ya fue registrada por este asesor.");
        }

        if (e.fecha.empty()) e.fecha = ahora().substr(0, 10);
        if (!esFechaIso(e.fecha)) {
            return datosInvalidos<int64_t>("La fecha no es válida (formato AAAA-MM-DD).");
        }
        auto ps = c_->preparar(
            "INSERT INTO evaluacion (residencia_id, numero, asesor_id, calificacion, "
            "observaciones, fecha) VALUES (?, ?, ?, ?, ?, ?)");
        ps->setInt64(1, e.residenciaId);
        ps->setInt(2, e.numero);
        ps->setInt64(3, e.asesorId);
        ps->setDouble(4, e.calificacion);
        textoONulo(*ps, 5, e.observaciones);
        ps->setString(6, e.fecha);
        ps->executeUpdate();
        return Result<int64_t>::exito(c_->ultimoId());
    });
}

}  // namespace sr::mysql
