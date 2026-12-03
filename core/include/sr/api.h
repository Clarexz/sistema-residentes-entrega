// Contrato entre la interfaz (app/) y el backend (core/) del Sistema Residentes.
//
// Reglas (ver docs/plan-de-trabajo.md, "Arquitectura y contrato"):
//  - Solo tipos estándar de C++: nada de Qt ni de MySQL en este archivo.
//  - Texto en UTF-8, ids como int64_t, fechas como texto ISO "AAAA-MM-DD"
//    (fecha y hora: "AAAA-MM-DD HH:MM:SS").
//  - Ningún método lanza excepciones hacia la interfaz: todos regresan Result<T>.
//  - Cada llamada recibe la Sesion; el backend valida el permiso (RF-18).
//  - Cualquier cambio a este archivo va en un PR propio con etiqueta "contrato"
//    y lo aprueban Caleb y Said. El mock se actualiza en el mismo PR.
//
// Versión del contrato: 3 (cambios marcados con "v2" respecto a la 1 y con "v3" respecto a la 2).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace sr {

inline constexpr int kVersionContrato = 3;

// ---------------------------------------------------------------------------
// Resultado de cada operación
// ---------------------------------------------------------------------------

// Códigos de error comunes. Los servicios pueden usar otros, siempre en
// minúsculas con guion bajo, y deben documentarlos junto al método.
namespace codigo {
inline constexpr const char* kNoAutorizado = "no_autorizado";  // sin permiso
inline constexpr const char* kNoEncontrado = "no_encontrado";
inline constexpr const char* kDatosInvalidos = "datos_invalidos";  // validación
inline constexpr const char* kDuplicado = "duplicado";             // llave repetida
inline constexpr const char* kCredenciales = "credenciales";       // login fallido
inline constexpr const char* kCuentaBloqueada = "cuenta_bloqueada";
inline constexpr const char* kSinConexion = "sin_conexion";  // MySQL no responde
inline constexpr const char* kArchivo = "archivo";           // error de disco
inline constexpr const char* kNoImplementado = "no_implementado";
inline constexpr const char* kInterno = "interno";
}  // namespace codigo

template <class T>
struct Result {
    bool ok = false;
    T valor{};
    std::string codigo;   // vacío cuando ok == true
    std::string mensaje;  // en español, listo para mostrarse al usuario

    static Result exito(T v) {
        Result r;
        r.ok = true;
        r.valor = std::move(v);
        return r;
    }
    static Result error(std::string cod, std::string msg) {
        Result r;
        r.codigo = std::move(cod);
        r.mensaje = std::move(msg);
        return r;
    }
};

// Para operaciones que no regresan nada.
struct Vacio {};

template <class T>
struct Pagina {
    std::vector<T> elementos;
    int64_t total = 0;  // total de registros que cumplen el filtro
};

struct Filtro {
    std::string texto;  // vacío = sin filtro de texto
    int pagina = 1;     // empieza en 1
    int porPagina = 50;
};

// ---------------------------------------------------------------------------
// Catálogos
// ---------------------------------------------------------------------------

// Roles del documento de requerimientos (tabla "por confirmar").
enum class Rol { Administrador, Coordinacion, AsesorInterno, AsesorExterno, Alumno };

enum class TipoAsesor { Interno, Externo };

// RF-13. ConCorrecciones = el documento regresó al alumno para corregirse.
enum class EstadoDoc { Pendiente, Entregado, EnRevision, ConCorrecciones, Completado };

enum class TipoReporte { Alumnos, Proyectos, Documentos, Avances };

// v2. Estado agregado de una residencia para la lista de Seguimiento y los contadores.
// Se evalúa en este orden y gana el primero que se cumple, tomando la última versión de
// cada formato:
//   PorRevisar       algún formato está Entregado o EnRevision (le toca a la coordinación)
//   ConCorrecciones  algún formato está ConCorrecciones (le toca al alumno)
//   SinEntregar      falta algún formato obligatorio
//   Terminado        todos los obligatorios están Completado
// Todos solo se usa como filtro.
enum class EstadoSeguimiento { Todos, PorRevisar, ConCorrecciones, SinEntregar, Terminado };

// Acciones que se controlan por rol (RF-18). La interfaz usa permitido() para
// mostrar u ocultar menús y botones; el backend lo vuelve a validar.
enum class Accion {
    AdministrarUsuarios,
    VerAlumnos,
    EditarAlumnos,
    VerProyectos,
    EditarProyectos,
    VerAsesores,
    EditarAsesores,
    AsignarAsesores,
    EditarFechasYEtapas,
    SubirDocumentos,
    RevisarDocumentos,  // cambiar estado de una entrega
    VerDocumentos,
    CalificarEvaluaciones,
    VerEvaluaciones,
    GenerarReportes,
};

// Matriz rol x acción. Provisional hasta que se confirmen los roles.
bool permitido(Rol rol, Accion accion);

// ---------------------------------------------------------------------------
// Datos (DTO)
// ---------------------------------------------------------------------------

struct Sesion {
    int64_t usuarioId = 0;
    std::string usuario;
    std::string nombre;
    Rol rol = Rol::Alumno;
    int64_t asesorId = 0;  // v2: asesor ligado a este usuario (roles de asesor), 0 si no tiene
};

struct Usuario {     // RF-02
    int64_t id = 0;  // 0 = nuevo
    std::string usuario;
    std::string nombre;
    Rol rol = Rol::Coordinacion;
    bool activo = true;
};

struct Alumno {             // RF-03
    std::string matricula;  // número de control, llave
    std::string nombre;
    std::string carrera;
    std::string correo;
    std::string telefono;
};

struct Asesor {  // RF-05
    int64_t id = 0;
    std::string numEmpleado;  // vacío para asesores externos
    std::string nombre;
    TipoAsesor tipo = TipoAsesor::Interno;
    std::string departamento;  // o empresa, si es externo
    std::string correo;
    std::string telefono;
    int64_t usuarioId = 0;  // v2: cuenta con la que entra y califica, 0 = sin cuenta
};

struct Proyecto {  // RF-04, RF-15
    int64_t id = 0;
    std::string clave;
    std::string titulo;
    std::string objetivo;
    std::string empresa;
    std::string carreraRequerida;
    std::string periodo;   // p. ej. "AGO-DIC 2026"
    int64_t asesorId = 0;  // 0 = sin asesor
    bool enBanco = false;  // propuesta del Banco de Proyectos (F31)
};

struct Residencia {  // RF-05, RF-07: une alumno, proyecto y asesores
    int64_t id = 0;
    std::string matricula;
    int64_t proyectoId = 0;
    int64_t asesorInternoId = 0;  // 0 = sin asignar
    int64_t asesorExternoId = 0;  // 0 = sin asignar
    std::string periodo;
    std::string etapaActual;  // texto libre hasta confirmar el catálogo de etapas
};

struct FechaActividad {  // RF-06
    int64_t id = 0;
    int64_t residenciaId = 0;  // 0 = fecha general del periodo
    std::string periodo;
    std::string tipo;  // entrega, evaluación, actividad...
    std::string fecha;
    std::string descripcion;
    // v2: a qué vence esta fecha (opcional, 0 = no aplica). Con esto se sabe quién va atrasado
    // y qué evaluaciones vencen pronto.
    int64_t tipoDocumentoId = 0;  // fecha límite de entrega de ese formato
    int numeroEvaluacion = 0;     // 1, 2 o 3: cierre de esa evaluación
};

struct TipoDocumento {  // RF-08, RF-11: formatos oficiales (F24, F37, ...)
    int64_t id = 0;
    std::string clave;
    std::string nombre;
    std::string etapa;
    std::string urlOpenKM;
    bool obligatorio = true;
};

struct EntregaDocumento {  // RF-09, RF-10, RF-13
    int64_t id = 0;
    int64_t residenciaId = 0;
    int64_t tipoDocumentoId = 0;
    int version = 1;            // cada carga del mismo formato crea una versión nueva
    std::string nombreArchivo;  // nombre original del archivo
    std::string sha256;         // huella para comprobar que no cambió (RNF-11)
    EstadoDoc estado = EstadoDoc::Entregado;
    std::string fechaEntrega;
    int64_t subidoPor = 0;    // usuario
    int64_t tamanoBytes = 0;  // v2
};

struct CambioEstado {  // RF-13, RF-19
    int64_t id = 0;
    int64_t entregaId = 0;
    EstadoDoc estadoAnterior = EstadoDoc::Pendiente;
    EstadoDoc estadoNuevo = EstadoDoc::Pendiente;
    std::string observaciones;
    int64_t usuarioId = 0;
    std::string fecha;
};

struct Evaluacion {  // RF-12, RF-16
    int64_t id = 0;
    int64_t residenciaId = 0;
    int numero = 1;  // 1, 2 o 3
    int64_t asesorId = 0;
    double calificacion = 0.0;
    std::string observaciones;
    std::string fecha;
};

struct ResultadoBusqueda {  // RF-14
    enum class Tipo { Alumno, Proyecto, Asesor, Documento };
    Tipo tipo = Tipo::Alumno;
    std::string id;  // matrícula o id numérico como texto
    std::string titulo;
    std::string detalle;
};

// v2. Una fila de la lista de Seguimiento (Inicio la usa para "Revisa primero").
struct ResumenResidencia {
    int64_t residenciaId = 0;
    std::string matricula;
    std::string nombre;
    std::string carrera;
    std::string periodo;
    std::string etapaActual;
    int64_t asesorInternoId = 0;
    int64_t asesorExternoId = 0;
    EstadoSeguimiento estado = EstadoSeguimiento::SinEntregar;
    // Documento que espera revisión (estado PorRevisar): el más antiguo. Vacío/0 si no hay.
    std::string formatoEnEspera;  // clave, p. ej. "F24"
    int64_t entregaEnEsperaId = 0;
    int diasEsperando = 0;
    // Hay una fecha límite de entrega ya pasada (FechaActividad.tipoDocumentoId) cuyo formato
    // no tiene ninguna entrega.
    bool atrasado = false;
};

struct FiltroSeguimiento {
    Filtro base;          // texto (nombre o matrícula) y paginación
    std::string periodo;  // vacío = todos
    EstadoSeguimiento estado = EstadoSeguimiento::Todos;
    std::string carrera;   // vacío = todas
    int64_t asesorId = 0;  // 0 = todos (un asesor solo ve los suyos de todos modos)
    // Orden: los que llevan más días esperando primero; luego por nombre.
};

// v2. Contadores de Inicio y de las pestañas de Seguimiento. Con la sesión de un asesor,
// solo cuenta sus residencias.
struct ResumenPanel {
    int activos = 0;  // residencias del periodo que no están Terminado
    int porRevisar = 0;
    int conCorrecciones = 0;
    int sinEntregar = 0;
    int terminados = 0;
    int atrasados = 0;             // con atrasado == true
    int evaluacionesProximas = 0;  // calificaciones que faltan con cierre en los próximos 7 días
    // v3. Documentos (no residencias) que esperan revisión: la última versión de cada formato
    // en Entregado o EnRevision. porRevisar cuenta residencias; este, documentos.
    int documentosPorRevisar = 0;
};

// v2. Una fila de "¿Cómo van las entregas este periodo?". Un mes es el de alguna fecha límite
// de entrega (FechaActividad.tipoDocumentoId) del periodo.
struct AvanceMes {
    std::string mes;      // "AAAA-MM"
    bool futuro = false;  // el mes no ha empezado: todos los contadores en 0
    // Para las fechas límite de ese mes que ya pasaron, por residencia:
    int alCorriente = 0;  // todos esos formatos Completado
    int porRevisar = 0;   // todos entregados, alguno sin completar
    int atrasados = 0;    // alguno sin entregar
    std::vector<std::string> matriculasAtrasados;
    std::vector<std::string> nombresAtrasados;  // v3: en el mismo orden que matriculasAtrasados
};

// v3. Periodos que la sesión puede consultar y cuál mostrar al abrir Inicio o Seguimiento.
struct Periodos {
    // Del más reciente al más antiguo, según sus fechas; los que no tienen fechas van al final.
    std::vector<std::string> lista;
    // El periodo cuyas fechas (de la primera a la última) incluyen hoy. Si ninguno, el próximo
    // en empezar; si tampoco, el que terminó más recientemente. Vacío si no hay periodos.
    std::string vigente;
};

struct TablaReporte {  // RF-17: la interfaz la muestra y la exporta a CSV
    std::string titulo;
    std::vector<std::string> columnas;
    std::vector<std::vector<std::string>> filas;
};

// ---------------------------------------------------------------------------
// Servicios
// ---------------------------------------------------------------------------

class IAuthService {  // RF-01
public:
    virtual ~IAuthService() = default;
    virtual Result<Sesion> iniciarSesion(const std::string& usuario,
                                         const std::string& contrasena) = 0;
    virtual Result<Vacio> cambiarContrasena(const Sesion& s, const std::string& actual,
                                            const std::string& nueva) = 0;
};

class IUsuarioService {  // RF-02
public:
    virtual ~IUsuarioService() = default;
    virtual Result<Pagina<Usuario>> buscar(const Sesion& s, const Filtro& f) = 0;
    // Alta (id == 0, contrasenaInicial obligatoria) o cambio. Regresa el id.
    virtual Result<int64_t> guardar(const Sesion& s, const Usuario& u,
                                    const std::string& contrasenaInicial) = 0;
    virtual Result<Vacio> desactivar(const Sesion& s, int64_t usuarioId) = 0;
    virtual Result<Vacio> restablecerContrasena(const Sesion& s, int64_t usuarioId,
                                                const std::string& nueva) = 0;
};

class IAlumnoService {  // RF-03
public:
    virtual ~IAlumnoService() = default;
    virtual Result<Pagina<Alumno>> buscar(const Sesion& s, const Filtro& f) = 0;
    virtual Result<Alumno> obtener(const Sesion& s, const std::string& matricula) = 0;
    // Alta o cambio según exista la matrícula.
    virtual Result<Vacio> guardar(const Sesion& s, const Alumno& a) = 0;
};

class IAsesorService {  // RF-05
public:
    virtual ~IAsesorService() = default;
    virtual Result<Pagina<Asesor>> buscar(const Sesion& s, const Filtro& f) = 0;
    virtual Result<Asesor> obtener(const Sesion& s, int64_t asesorId) = 0;
    virtual Result<int64_t> guardar(const Sesion& s, const Asesor& a) = 0;
};

class IProyectoService {  // RF-04, RF-15
public:
    virtual ~IProyectoService() = default;
    // soloBanco = true: solo propuestas del Banco de Proyectos.
    virtual Result<Pagina<Proyecto>> buscar(const Sesion& s, const Filtro& f, bool soloBanco) = 0;
    virtual Result<Proyecto> obtener(const Sesion& s, int64_t proyectoId) = 0;
    virtual Result<int64_t> guardar(const Sesion& s, const Proyecto& p) = 0;
};

class IResidenciaService {  // RF-05, RF-06, RF-07
public:
    virtual ~IResidenciaService() = default;
    virtual Result<std::vector<Residencia>> porAlumno(const Sesion& s,
                                                      const std::string& matricula) = 0;
    virtual Result<Residencia> obtener(const Sesion& s, int64_t residenciaId) = 0;
    // Alta o cambio, incluye la asignación de asesores. Regresa el id.
    virtual Result<int64_t> guardar(const Sesion& s, const Residencia& r) = 0;
    virtual Result<Vacio> cambiarEtapa(const Sesion& s, int64_t residenciaId,
                                       const std::string& etapa) = 0;
    // residenciaId == 0: fechas generales del periodo.
    virtual Result<std::vector<FechaActividad>> fechas(const Sesion& s, int64_t residenciaId,
                                                       const std::string& periodo) = 0;
    virtual Result<int64_t> guardarFecha(const Sesion& s, const FechaActividad& f) = 0;
    // v2. Lista de Seguimiento con su estado agregado. Requiere VerAlumnos o VerDocumentos.
    virtual Result<Pagina<ResumenResidencia>> buscar(const Sesion& s,
                                                     const FiltroSeguimiento& f) = 0;
};

class IDocumentoService {  // RF-08 a RF-11, RF-13, RF-19
public:
    virtual ~IDocumentoService() = default;
    virtual Result<std::vector<TipoDocumento>> tipos(const Sesion& s) = 0;
    // Copia el archivo a la carpeta de documentos sin modificarlo, calcula su
    // SHA-256 y crea una nueva versión de la entrega.
    virtual Result<EntregaDocumento> subir(const Sesion& s, int64_t residenciaId,
                                           int64_t tipoDocumentoId,
                                           const std::string& rutaArchivoOrigen) = 0;
    // Última versión de cada formato entregado.
    virtual Result<std::vector<EntregaDocumento>> entregas(const Sesion& s,
                                                           int64_t residenciaId) = 0;
    // Formatos obligatorios que aún no tienen entrega.
    virtual Result<std::vector<TipoDocumento>> pendientes(const Sesion& s,
                                                          int64_t residenciaId) = 0;
    virtual Result<Vacio> cambiarEstado(const Sesion& s, int64_t entregaId, EstadoDoc nuevo,
                                        const std::string& observaciones) = 0;
    // Todas las versiones de un formato de una residencia, de la más nueva a la más vieja.
    virtual Result<std::vector<EntregaDocumento>> versiones(const Sesion& s, int64_t residenciaId,
                                                            int64_t tipoDocumentoId) = 0;
    virtual Result<std::vector<CambioEstado>> historial(const Sesion& s, int64_t entregaId) = 0;
    // Ruta local del archivo guardado, para abrirlo con el programa del sistema.
    virtual Result<std::string> rutaArchivo(const Sesion& s, int64_t entregaId) = 0;
};

class IEvaluacionService {  // RF-12, RF-16
public:
    virtual ~IEvaluacionService() = default;
    virtual Result<std::vector<Evaluacion>> porResidencia(const Sesion& s,
                                                          int64_t residenciaId) = 0;
    // Solo el asesor asignado a la residencia puede calificar.
    virtual Result<int64_t> registrar(const Sesion& s, const Evaluacion& e) = 0;
};

class IBusquedaService {  // RF-14
public:
    virtual ~IBusquedaService() = default;
    virtual Result<std::vector<ResultadoBusqueda>> buscar(const Sesion& s,
                                                          const std::string& texto) = 0;
};

class IPanelService {  // v2: Inicio (RF-06, RF-07, RF-11, RF-12)
public:
    virtual ~IPanelService() = default;
    // periodo vacío = todos los periodos que ve la sesión.
    virtual Result<ResumenPanel> resumen(const Sesion& s, const std::string& periodo) = 0;
    // periodo es obligatorio (sin él responde datos_invalidos).
    virtual Result<std::vector<AvanceMes>> avancePorMes(const Sesion& s,
                                                        const std::string& periodo) = 0;
    // v3. Coordinación y administración ven todos los periodos; un asesor o un alumno, solo los
    // de sus residencias.
    virtual Result<Periodos> periodos(const Sesion& s) = 0;
};

class IReporteService {  // RF-17
public:
    virtual ~IReporteService() = default;
    virtual Result<TablaReporte> generar(const Sesion& s, TipoReporte tipo,
                                         const std::string& periodo) = 0;
};

// ---------------------------------------------------------------------------
// Fábrica
// ---------------------------------------------------------------------------

struct Config {
    enum class Modo { Mock, MySql };
    Modo modo = Modo::Mock;
    std::string host = "localhost";
    int puerto = 3306;
    std::string base = "sistema_residentes";
    std::string usuario = "sr_app";
    std::string contrasena;
    std::string carpetaDocumentos;  // donde se guardan los archivos cargados
};

struct Backend {
    std::unique_ptr<IAuthService> auth;
    std::unique_ptr<IUsuarioService> usuarios;
    std::unique_ptr<IAlumnoService> alumnos;
    std::unique_ptr<IAsesorService> asesores;
    std::unique_ptr<IProyectoService> proyectos;
    std::unique_ptr<IResidenciaService> residencias;
    std::unique_ptr<IDocumentoService> documentos;
    std::unique_ptr<IEvaluacionService> evaluaciones;
    std::unique_ptr<IBusquedaService> busqueda;
    std::unique_ptr<IReporteService> reportes;
    std::unique_ptr<IPanelService> panel;  // v2
};

// v2. Lee config.ini (secciones [backend], [mysql] y [documentos], ver config.ejemplo.ini).
// Claves que falten se quedan con su valor por omisión.
Result<Config> cargarConfig(const std::string& rutaIni);

// Crea el backend según config.modo. En modo Mock no se conecta a nada.
Result<std::shared_ptr<Backend>> crearBackend(const Config& config);

}  // namespace sr
