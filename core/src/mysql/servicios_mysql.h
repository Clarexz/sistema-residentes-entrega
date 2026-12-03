// Implementaciones reales del contrato sobre MySQL. Todas comparten una Conexion.
#pragma once

#include <memory>

#include "comun/seguimiento.h"
#include "mysql/conexion.h"
#include "sr/api.h"

namespace sr::mysql {

class BaseMySql {
public:
    explicit BaseMySql(std::shared_ptr<Conexion> c) : c_(std::move(c)) {}

protected:
    std::shared_ptr<Conexion> c_;
};

class MySqlAuth : public IAuthService, BaseMySql {  // RF-01
public:
    using BaseMySql::BaseMySql;
    Result<Sesion> iniciarSesion(const std::string& usuario,
                                 const std::string& contrasena) override;
    Result<Vacio> cambiarContrasena(const Sesion& s, const std::string& actual,
                                    const std::string& nueva) override;
};

class MySqlUsuarios : public IUsuarioService, BaseMySql {  // RF-02
public:
    using BaseMySql::BaseMySql;
    Result<Pagina<Usuario>> buscar(const Sesion& s, const Filtro& f) override;
    Result<int64_t> guardar(const Sesion& s, const Usuario& u,
                            const std::string& contrasenaInicial) override;
    Result<Vacio> desactivar(const Sesion& s, int64_t usuarioId) override;
    Result<Vacio> restablecerContrasena(const Sesion& s, int64_t usuarioId,
                                        const std::string& nueva) override;
};

class MySqlAlumnos : public IAlumnoService, BaseMySql {  // RF-03
public:
    using BaseMySql::BaseMySql;
    Result<Pagina<Alumno>> buscar(const Sesion& s, const Filtro& f) override;
    Result<Alumno> obtener(const Sesion& s, const std::string& matricula) override;
    Result<Vacio> guardar(const Sesion& s, const Alumno& a) override;
};

class MySqlAsesores : public IAsesorService, BaseMySql {  // RF-05
public:
    using BaseMySql::BaseMySql;
    Result<Pagina<Asesor>> buscar(const Sesion& s, const Filtro& f) override;
    Result<Asesor> obtener(const Sesion& s, int64_t asesorId) override;
    Result<int64_t> guardar(const Sesion& s, const Asesor& a) override;
};

class MySqlProyectos : public IProyectoService, BaseMySql {  // RF-04, RF-15
public:
    using BaseMySql::BaseMySql;
    Result<Pagina<Proyecto>> buscar(const Sesion& s, const Filtro& f, bool soloBanco) override;
    Result<Proyecto> obtener(const Sesion& s, int64_t proyectoId) override;
    Result<int64_t> guardar(const Sesion& s, const Proyecto& p) override;
};

class MySqlResidencias : public IResidenciaService, BaseMySql {  // RF-05 a RF-07
public:
    using BaseMySql::BaseMySql;
    Result<std::vector<Residencia>> porAlumno(const Sesion& s,
                                              const std::string& matricula) override;
    Result<Residencia> obtener(const Sesion& s, int64_t residenciaId) override;
    Result<int64_t> guardar(const Sesion& s, const Residencia& r) override;
    Result<Vacio> cambiarEtapa(const Sesion& s, int64_t residenciaId,
                               const std::string& etapa) override;
    Result<std::vector<FechaActividad>> fechas(const Sesion& s, int64_t residenciaId,
                                               const std::string& periodo) override;
    Result<int64_t> guardarFecha(const Sesion& s, const FechaActividad& f) override;
    Result<Pagina<ResumenResidencia>> buscar(const Sesion& s, const FiltroSeguimiento& f) override;
};

class MySqlDocumentos : public IDocumentoService, BaseMySql {  // RF-08 a RF-13, RF-19
public:
    using BaseMySql::BaseMySql;
    Result<std::vector<TipoDocumento>> tipos(const Sesion& s) override;
    Result<EntregaDocumento> subir(const Sesion& s, int64_t residenciaId, int64_t tipoDocumentoId,
                                   const std::string& rutaArchivoOrigen) override;
    Result<std::vector<EntregaDocumento>> entregas(const Sesion& s, int64_t residenciaId) override;
    Result<std::vector<TipoDocumento>> pendientes(const Sesion& s, int64_t residenciaId) override;
    Result<Vacio> cambiarEstado(const Sesion& s, int64_t entregaId, EstadoDoc nuevo,
                                const std::string& observaciones) override;
    Result<std::vector<EntregaDocumento>> versiones(const Sesion& s, int64_t residenciaId,
                                                    int64_t tipoDocumentoId) override;
    Result<std::vector<CambioEstado>> historial(const Sesion& s, int64_t entregaId) override;
    Result<std::string> rutaArchivo(const Sesion& s, int64_t entregaId) override;
};

class MySqlEvaluaciones : public IEvaluacionService, BaseMySql {  // RF-12, RF-16
public:
    using BaseMySql::BaseMySql;
    Result<std::vector<Evaluacion>> porResidencia(const Sesion& s, int64_t residenciaId) override;
    Result<int64_t> registrar(const Sesion& s, const Evaluacion& e) override;
};

class MySqlBusqueda : public IBusquedaService, BaseMySql {  // RF-14
public:
    using BaseMySql::BaseMySql;
    Result<std::vector<ResultadoBusqueda>> buscar(const Sesion& s,
                                                  const std::string& texto) override;
};

class MySqlReportes : public IReporteService, BaseMySql {  // RF-17
public:
    using BaseMySql::BaseMySql;
    Result<TablaReporte> generar(const Sesion& s, TipoReporte tipo,
                                 const std::string& periodo) override;
};

class MySqlPanel : public IPanelService, BaseMySql {  // v2: Inicio
public:
    using BaseMySql::BaseMySql;
    Result<ResumenPanel> resumen(const Sesion& s, const std::string& periodo) override;
    Result<std::vector<AvanceMes>> avancePorMes(const Sesion& s,
                                                const std::string& periodo) override;
    Result<Periodos> periodos(const Sesion& s) override;
};

// Lectura compartida entre servicios (definidas en mysql_documentos.cpp).
// kColumnasEntrega usa el alias "e" para entrega_documento.
extern const char* const kColumnasEntrega;
EntregaDocumento leerEntrega(sql::ResultSet& rs);
TipoDocumento leerTipo(sql::ResultSet& rs);

// v2. Datos de Seguimiento de las residencias que ve la sesión (todas si periodo está vacío),
// en pocas consultas. Definida en mysql_residencias.cpp; la usan buscar y MySqlPanel.
std::vector<comun::DatosSeguimiento> cargarSeguimiento(Conexion& c, const Sesion& s,
                                                       const std::string& periodo);
std::vector<TipoDocumento> cargarTipos(Conexion& c);

// Rol del contrato <-> valor del ENUM usuario.rol.
const char* rolABase(Rol r);
Rol rolDeBase(const std::string& s);

// Arma el Backend real con todos los servicios MySql*.
std::shared_ptr<Backend> crearBackendMySql(std::shared_ptr<Conexion> c);

}  // namespace sr::mysql
