// MySqlPanel (contrato v2): contadores de Inicio y avance por mes. Mismas reglas que MockPanel:
// los datos se cargan con cargarSeguimiento y se resumen con comun/seguimiento.
#include "comun/texto.h"
#include "comun/validacion.h"
#include "mysql/servicios_mysql.h"

namespace sr::mysql {

using namespace sr::comun;

namespace {

bool puedeVerResidencias(Rol rol) {
    return permitido(rol, Accion::VerAlumnos) || permitido(rol, Accion::VerDocumentos);
}

}  // namespace

Result<ResumenPanel> MySqlPanel::resumen(const Sesion& s, const std::string& periodo) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<ResumenPanel>();
    return protegido<ResumenPanel>([&]() -> Result<ResumenPanel> {
        const std::string hoy = ahora().substr(0, 10);
        const auto tipos = cargarTipos(*c_);
        const auto datos = cargarSeguimiento(*c_, s, recortar(periodo));
        std::vector<ResumenResidencia> filas;
        for (const auto& d : datos) filas.push_back(resumir(d, tipos, hoy));

        std::vector<Evaluacion> evaluaciones;
        auto ps = c_->preparar(
            "SELECT e.residencia_id, e.numero, e.asesor_id FROM evaluacion e "
            "JOIN residencia r ON r.id = e.residencia_id WHERE ? = '' OR r.periodo = ?");
        const std::string p = recortar(periodo);
        ps->setString(1, p);
        ps->setString(2, p);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) {
            Evaluacion e;
            e.residenciaId = rs->getInt64("residencia_id");
            e.numero = static_cast<int>(rs->getInt("numero"));
            e.asesorId = rs->getInt64("asesor_id");
            evaluaciones.push_back(e);
        }
        ResumenPanel r =
            resumirPanel(filas, evaluacionesProximas(datos, evaluaciones, s.asesorId, hoy));
        r.documentosPorRevisar = documentosPorRevisar(datos);
        return Result<ResumenPanel>::exito(r);
    });
}

Result<std::vector<AvanceMes>> MySqlPanel::avancePorMes(const Sesion& s,
                                                        const std::string& periodo) {
    using R = Result<std::vector<AvanceMes>>;
    if (!puedeVerResidencias(s.rol)) return sinPermiso<std::vector<AvanceMes>>();
    const std::string p = recortar(periodo);
    if (p.empty()) return datosInvalidos<std::vector<AvanceMes>>("Selecciona el periodo.");
    return protegido<std::vector<AvanceMes>>([&]() -> R {
        std::vector<FechaActividad> generales;
        auto ps = c_->preparar(
            "SELECT DATE_FORMAT(fecha, '%Y-%m-%d') AS fecha, tipo_documento_id FROM "
            "fecha_actividad WHERE residencia_id IS NULL AND periodo = ?");
        ps->setString(1, p);
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) {
            FechaActividad f;
            f.periodo = p;
            f.fecha = texto(*rs, "fecha");
            f.tipoDocumentoId = id(*rs, "tipo_documento_id");
            generales.push_back(std::move(f));
        }
        rs.reset();
        return R::exito(
            comun::avancePorMes(cargarSeguimiento(*c_, s, p), generales, ahora().substr(0, 10)));
    });
}

Result<Periodos> MySqlPanel::periodos(const Sesion& s) {
    if (!puedeVerResidencias(s.rol)) return sinPermiso<Periodos>();
    return protegido<Periodos>([&]() -> Result<Periodos> {
        // Las residencias que ve la sesión salen de cargarSeguimiento, con la misma regla que
        // Seguimiento (un asesor las suyas, un alumno la propia).
        std::vector<std::string> nombres;
        for (const auto& d : cargarSeguimiento(*c_, s, "")) nombres.push_back(d.residencia.periodo);
        std::vector<FechaDePeriodo> fechas;
        auto ps = c_->preparar(
            "SELECT periodo, residencia_id, DATE_FORMAT(fecha, '%Y-%m-%d') AS fecha "
            "FROM fecha_actividad");
        std::unique_ptr<sql::ResultSet> rs(ps->executeQuery());
        while (rs->next()) {
            const std::string periodo = texto(*rs, "periodo");
            if (id(*rs, "residencia_id") == 0 && veTodasLasResidencias(s.rol)) {
                nombres.push_back(periodo);
            }
            fechas.push_back({periodo, texto(*rs, "fecha")});
        }
        return Result<Periodos>::exito(periodosDe(nombres, fechas, ahora().substr(0, 10)));
    });
}

}  // namespace sr::mysql
