# Plan de trabajo: Sistema Residentes (Frontend / Backend)

Versión aprobada el 28 de noviembre de 2026.

## Resumen

La propuesta es un prototipo de escritorio para Windows, escrito desde cero en C++, en dos capas que se construyen en paralelo: Said hace la interfaz con Qt 6 y Caleb una biblioteca de backend en C++ que habla con MySQL. Las dos capas se unen por un contrato escrito como un header de C++ (`sr/api.h`) que se acuerda al inicio. Mientras el backend real no esté listo, Said trabaja contra una implementación simulada en memoria del mismo contrato, así nadie espera al otro.

El alcance son los 19 requerimientos funcionales (RF-01 a RF-19) y los 12 no funcionales de *Requerimientos Funcionales.docx*. El entregable es un instalador `.exe` que deja la aplicación y MySQL funcionando en **una sola PC** con Windows 10/11 de la universidad. Ahí queda como prototipo para que alguien más lo continúe después (por ejemplo, como sistema web).

Puntos de partida:

- El reporte F24 declara C++ como lenguaje y MySQL como base de datos.
- Todo se escribe desde cero. Las 12 pantallas de *Primer_Prototipo* sirven solo como referencia visual (menú lateral, formularios y tablas).
- El repositorio `Clarexz/sistema-residentes` estaba vacío, así que la estructura de este plan se aplica tal cual.
- Como alguien más lo va a continuar, el código y los manuales son parte del entregable (RNF-07). El backend queda separado de la interfaz para que pueda reutilizarse si luego se hace una versión web.

## Stack

Todo es C++ estándar compilado con CMake y Visual Studio 2022 en Windows, y las dependencias se instalan con vcpkg, para que las dos máquinas de desarrollo y la PC de la universidad usen las mismas versiones.

| Pieza | Elección | Por qué |
| --- | --- | --- |
| Lenguaje | C++20 (MSVC, Visual Studio 2022) | Es el lenguaje declarado en el F24; MSVC es el compilador nativo de Windows. |
| Interfaz (Said) | Qt 6 Widgets (LTS), con Qt Designer para los formularios | C++ puro, tablas y formularios listos, y `windeployqt` empaqueta sus DLL. Licencia LGPL, válida enlazando las DLL de forma dinámica. |
| Backend (Caleb) | Biblioteca estática en C++ nativo (`sr_core`), sin nada de Qt | Se prueba sola, compila también en Linux y se puede reutilizar si luego se hace una versión web. |
| Acceso a MySQL | MySQL Connector/C++ 9.x, API clásica (`jdbc`), puerto 3306 | Conector oficial; consultas preparadas contra inyección SQL. |
| Base de datos | MySQL Server 8.4 LTS, en la misma PC | Versión de soporte largo con instalador oficial para Windows. |
| Contraseñas | PBKDF2-SHA256 con sal (OpenSSL, que ya viene con el conector) | Cumple RNF-03 sin agregar otra biblioteca. |
| Compilación | CMake con presets (`CMakePresets.json`) | Un solo proyecto para interfaz, backend y pruebas; Visual Studio lo abre directo. |
| Pruebas | GoogleTest para el backend; base `sr_test` en MySQL local | Pruebas automáticas por servicio. |
| Dependencias | vcpkg en modo manifiesto (`vcpkg.json`) | Versiones fijas para los dos y para el instalador. |
| Instalador | Inno Setup 6 | Un solo `setup.exe`, fácil de mantener. |

## Arquitectura y contrato entre frontend y backend

La interfaz nunca escribe SQL y el backend nunca incluye Qt: lo único que comparten es el header `core/include/sr/api.h`. Es un solo ejecutable (no hay servidor web), así que el contrato es una interfaz de C++ y no una API HTTP.

```mermaid
flowchart TB
    subgraph app["app/ · Said · Qt 6 Widgets"]
        forms["Pantallas por módulo"]
        conv["Conversion.h: QString a std::string"]
    end
    api["sr/api.h · contrato (DTO + interfaces)"]
    subgraph core["core/ · Caleb · C++20 nativo"]
        mock["Mock* · en memoria, para empezar"]
        mysql["MySql* · servicios reales"]
    end
    db[("MySQL 8.4 LTS")]
    docs[["Carpeta de documentos"]]
    app --> api
    api --> mock
    api --> mysql
    mysql -- "SQL preparado" --> db
    mysql -- "archivo + SHA-256" --> docs
```

Said programa contra el mock desde el primer día; cuando un servicio `MySql*` queda listo, se cambia `modo=mysql` en `config.ini` y la pantalla no se toca.

**Reglas del contrato**

1. Tipos de datos simples (DTO) con `std::string` en UTF-8, `int64_t` para ids y fechas ISO `AAAA-MM-DD`. Nada de tipos de Qt ni de MySQL en el header.
2. Cada servicio es una clase abstracta (`IAlumnoService`, `IProyectoService`, …). Existen dos implementaciones: `Mock*` (en memoria, la usa Said desde el día 1) y `MySql*` (la real, la hace Caleb).
3. Ningún método lanza excepciones hacia la interfaz. Todos regresan `Result<T>` con `ok`, `valor`, `codigo` y `mensaje` en español, listo para mostrarse.
4. Cada llamada recibe la `Sesion` del usuario. El backend valida el permiso (RF-18) aunque la interfaz ya haya ocultado el botón.
5. La interfaz pide los servicios a una fábrica, `sr::crearBackend(config)`. Cambiar de mock a MySQL es una línea de `config.ini` (`modo=mock` o `modo=mysql`).
6. Cualquier cambio a `api.h` va en un PR propio con etiqueta `contrato` y lo aprueban los dos.

La versión 1 del contrato está en [`core/include/sr/api.h`](../core/include/sr/api.h).

En el lado de Said, un archivo `app/Conversion.h` convierte `QString` a `std::string` (`toStdString()` y `QString::fromStdString`) y los `std::vector` a modelos de tabla de Qt (`QAbstractTableModel`). Es el único lugar de la interfaz que conoce los tipos del contrato.

## Modelo de datos en MySQL

Diez tablas cubren las ocho entidades del documento de requerimientos, más un catálogo de formatos y un historial de cambios de estado. Todas usan InnoDB, `utf8mb4` y llaves foráneas (RNF-04). Los archivos no se guardan en la base: se copian a una carpeta de documentos y MySQL guarda la ruta y su huella SHA-256, para comprobar que nunca cambiaron (RNF-11).

| Tabla | Campos principales | Requerimientos |
| --- | --- | --- |
| `usuario` | id, usuario, hash_contrasena, sal, nombre, rol, activo | RF-01, RF-02, RF-18 |
| `alumno` | matricula (PK), nombre, carrera, correo, telefono, usuario_id | RF-03 |
| `asesor` | id, num_empleado, nombre, tipo (interno/externo), departamento, correo, telefono, usuario_id | RF-05 |
| `proyecto` | id, clave, titulo, objetivo, empresa, carrera_requerida, periodo, asesor_id, en_banco | RF-04, RF-15 |
| `residencia` | id, matricula, proyecto_id, asesor_interno_id, asesor_externo_id, periodo, etapa_actual | RF-05, RF-07 |
| `fecha_actividad` | id, residencia_id (o periodo general), tipo, fecha, descripcion | RF-06 |
| `tipo_documento` | id, clave (F24, F37, …), nombre, etapa, url_openkm, obligatorio | RF-08, RF-11 |
| `entrega_documento` | id, residencia_id, tipo_documento_id, version, ruta_archivo, sha256, estado, fecha_entrega, subido_por | RF-09, RF-10, RF-13 |
| `entrega_historial` | id, entrega_id, estado_anterior, estado_nuevo, observaciones, usuario_id, fecha | RF-13, RF-19 |
| `evaluacion` | id, residencia_id, numero (1, 2, 3), asesor_id, calificacion, observaciones, fecha | RF-12, RF-16 |

El esquema vive en `db/migraciones/001_esquema.sql`, `002_...sql` y así en adelante; nunca se edita una migración ya integrada a `main`. `db/semillas/` carga catálogos y un usuario administrador inicial.

## División de tareas por requerimiento

Caleb es dueño de todo lo que está detrás de `api.h` (servicios, SQL, archivos, permisos) y Said de todo lo que el usuario ve. Cada fila es una función que se cierra con un PR de backend y otro de interfaz.

| RF | Función | Caleb (backend) | Said (frontend) |
| --- | --- | --- | --- |
| RF-01 | Inicio de sesión | `IAuthService`, hash PBKDF2, bloqueo tras 5 intentos fallidos | Ventana de login, manejo de errores, guardar la `Sesion` |
| RF-02 | Usuarios | `IUsuarioService`: alta, cambio, desactivar, restablecer contraseña | Pantalla de administración de usuarios (solo Administrador) |
| RF-03 | Estudiantes | `IAlumnoService`: alta, cambio, búsqueda paginada | Formulario y tabla de estudiantes |
| RF-04, RF-15 | Proyectos y Banco | `IProyectoService`: alta, consulta, filtro por carrera y periodo; importación del F31 si se define el formato | Lista de proyectos, registro de proyecto y vista del Banco |
| RF-05 | Asesores | `IAsesorService` y asignación interno/externo en `residencia` | Registrar, consultar y perfil de asesor; asignar asesores a un alumno |
| RF-06, RF-07 | Fechas y etapas | `IResidenciaService`: fechas por periodo o alumno, cambio de etapa con validación | Lista de fechas importantes; indicador de etapa por alumno |
| RF-08 | OpenKM | URL de OpenKM por tipo de documento en `tipo_documento` | Botón que abre el formato en el navegador (`QDesktopServices::openUrl`) |
| RF-09, RF-10 | Carga y asociación | `IDocumentoService::subir`: copia el archivo, calcula SHA-256, crea versión | Selector de archivo, elegir alumno, formato y etapa |
| RF-11, RF-13 | Entregados y estados | Consulta de pendientes por alumno; cambio de estado con historial | Seguimiento de documentos con filtros y cambio de estado |
| RF-12, RF-16 | Evaluaciones | `IEvaluacionService`: 1.ª, 2.ª y 3.ª evaluación; solo el asesor asignado califica | Captura y consulta de calificaciones |
| RF-14 | Búsqueda | Búsqueda por texto en alumnos, proyectos, asesores y documentos | Barra de búsqueda global y resultados |
| RF-17 | Reportes | `IReporteService`: consultas agregadas que regresan tablas | Vista de reporte y exportación a CSV (Excel la abre) |
| RF-18 | Permisos | Matriz rol × acción aplicada en cada servicio | Menú y botones visibles según el rol |
| RF-19 | Historial | Consulta de versiones y de `entrega_historial` | Pantalla de historial de un documento |

Como el prototipo vive en una sola PC, los alumnos no la usan directamente: la coordinación (o quien tenga acceso a esa PC) carga los documentos que le entregan. El rol Alumno queda en el modelo para que una futura versión web lo aproveche.

**Tareas transversales**

- **Caleb:** esquema y migraciones, `Mock*` inicial del contrato (para que Said arranque), pruebas con GoogleTest, `config.ini` y conexión, script de creación de la base, respaldo con `mysqldump`, manual técnico del backend.
- **Said:** ventana principal y menú lateral, estilo visual común, validación de formularios (RNF-01), mensajes de error, manual de usuario con capturas.
- **Los dos:** el instalador (Caleb la parte de MySQL, Said la de la aplicación y `windeployqt`), pruebas en la PC de la universidad y un documento de entrega para quien continúe el proyecto.

## Fases e hitos

El trabajo se divide en cinco fases en orden, sin fechas fijas. Dentro de cada fase Caleb y Said avanzan en paralelo, y la fase termina cuando se cumple su hito: una etiqueta en `main` (`v0.1` a `v1.0`) que se instala en una máquina virtual limpia con Windows.

| Fase | Caleb · backend (`core/`) | Said · interfaz (`app/`) | Hito |
| --- | --- | --- | --- |
| 0 · Arranque y contrato | Repo, CMake, vcpkg y guía de desarrollo; `api.h` v1 y `Mock*` completo; migración 001 y datos semilla | Proyecto Qt y ventana principal; menú lateral y estilo visual; Login y Estudiantes usando el mock | **v0.1** · la app abre y navega usando el mock |
| 1 · Núcleo | Login, usuarios y permisos (RF-01, 02, 18); alumnos, proyectos y asesores (RF-03 a 05, 15); pruebas con GoogleTest por servicio | Login y administración de usuarios por rol; estudiantes, proyectos, Banco y asesores; cambio del mock a MySQL real | **v0.2** · RF-01 a 05, 15 y 18 funcionan contra MySQL |
| 2 · Seguimiento | Fechas y etapas (RF-06, 07); carga, SHA-256, versiones y estados (RF-09 a 13); evaluaciones 1.ª, 2.ª y 3.ª (RF-12, 16) | Fechas, etapa por alumno y enlace a OpenKM; carga y seguimiento de documentos; captura y consulta de evaluaciones | **v0.3** · un documento recorre todos sus estados con historial |
| 3 · Consulta y reportes | Búsqueda global (RF-14); consultas de reportes (RF-17); historial de documentos (RF-19) | Barra de búsqueda y resultados; vista de reportes y exportar a CSV; pantalla de historial | **v0.4** · los 19 RF completos en una máquina virtual limpia |
| 4 · Instalación y entrega | Script de base de datos y respaldo; instalador: MySQL local + app; manual técnico para quien continúe | Pulido de interfaz y mensajes; pruebas con usuarios; manual de usuario con capturas | **v1.0** · instalado y probado en la PC de la universidad |

La fase 0 es la única donde uno depende del otro: Said necesita el `api.h` y el mock antes de conectar pantallas. Por eso Caleb los entrega primero, y mientras tanto Said arma la ventana principal y el estilo.

## Convenciones del repositorio

```text
sistema-residentes/
├─ CMakeLists.txt  CMakePresets.json
├─ vcpkg.json                mysql-connector-cpp, openssl, gtest
├─ core/                     BACKEND (Caleb), C++20 sin Qt
│  ├─ README.md               guía del backend
│  ├─ include/sr/api.h       el contrato (cambios solo con PR "contrato")
│  ├─ src/mock/              implementación en memoria
│  └─ src/mysql/             implementación real
├─ app/                      FRONTEND (Said), Qt 6 Widgets
│  ├─ README.md               guía de la interfaz
│  ├─ ui/                    formularios .ui de Qt Designer, uno por pantalla
│  ├─ pantallas/             clases de cada pantalla, una carpeta por módulo
│  └─ Conversion.h
├─ tests/                    GoogleTest del backend
├─ db/migraciones/  db/semillas/
├─ installer/setup.iss       Inno Setup
└─ docs/                     plan, guía de desarrollo, manual de usuario, manual técnico
```

**Ramas y PR**

- `main` siempre compila y está protegida: solo entra por PR con la revisión del otro.
- Ramas cortas con prefijo: `back/alumnos-crud`, `front/pantalla-login`, `contrato/agrega-evaluaciones`, `db/002-historial`, `fix/...`.
- Un PR por función, de preferencia menos de 400 líneas. El de backend entra antes que el de interfaz de la misma función, o el de interfaz usa el mock.
- Commits en español con prefijo: `feat(alumnos): búsqueda paginada`, `fix(login): ...`, `db: ...`, `docs: ...`.
- Una etiqueta por hito (`v0.1` a `v1.0`) para saber qué versión quedó instalada en la universidad.
- Nunca se suben contraseñas: el `config.ini` real va en `.gitignore`; en el repo solo va `config.ejemplo.ini`.

**Estilo de código**

- `.clang-format` en la raíz y formato al guardar.
- Nombres de dominio en español (`Alumno`, `Residencia`), palabras técnicas en inglés (`Result`, `Service`).
- Todo SQL con consultas preparadas; nunca concatenar texto del usuario.
- Comentarios donde la regla de negocio no sea obvia: quien continúe el proyecto no va a poder preguntarles.

## Forma de trabajo

Los dos trabajan **en su propia PC con Windows**, donde están Qt, MySQL y Visual Studio para compilar y probar. El backend (`core/` y sus pruebas) también compila en Linux, pero la interfaz solo se prueba en Windows.

`docs/guia-desarrollo.md` tiene las reglas y comandos compartidos. Además, `core/README.md` explica cómo escribir una migración y una prueba, y `app/README.md` cómo crear una pantalla nueva (archivo `.ui`, clase y registro en el menú) con el estilo común.

1. Planear cada función antes de escribir código, por ejemplo "RF-11 consultar documentos pendientes".
2. Caleb entrega siempre la prueba junto con el servicio; Said usa el mock y revisa que la pantalla funcione con 0, 1 y muchos registros.
3. Antes de abrir el PR, revisar el propio cambio y después pedir la revisión del otro.
4. Cuando alguien descubra algo que el otro necesita saber (una regla de negocio, un comando nuevo), se agrega a la guía de desarrollo en el mismo PR. Eso también le sirve a quien continúe el proyecto.

## Entrega e instalación en Windows

El entregable es un `SistemaResidentes-Setup-vX.Y.exe` hecho con Inno Setup, compilado en Release x64, que deja todo funcionando en una sola PC: la app, MySQL local y la carpeta de documentos. Antes de llevarlo a la universidad se prueba en una máquina virtual limpia con Windows 10/11 (RNF-06, RNF-09).

**Qué incluye el instalador**

- `SistemaResidentes.exe` y las DLL de Qt que junta `windeployqt`.
- Las DLL que copia vcpkg: Connector/C++ (`mysqlcppconn-*.dll`) y OpenSSL (`libssl`, `libcrypto`).
- El redistribuible de Visual C++ 2015-2022 x64, que se instala en silencio si falta.
- `config.ini` en `C:\ProgramData\SistemaResidentes\` con base, usuario y carpeta de documentos; el servidor es siempre `localhost`.
- Los scripts de `db/` y un asistente de primer arranque que crea la base, el usuario de MySQL de la app y el administrador inicial.

**MySQL en la PC**

- MySQL Server 8.4 LTS se instala con el instalador oficial (MSI), como servicio de Windows que arranca solo y escucha solo en `localhost`. El instalador de la app revisa que exista y avisa si falta.
- La app se conecta con un usuario propio (`sr_app`) con permisos solo sobre la base `sistema_residentes`, nunca con `root` (RNF-10).
- Respaldo diario con una tarea programada de Windows que ejecuta `mysqldump` y copia la carpeta de documentos (RNF-08).

**Para quien continúe el proyecto**

- En `docs/` quedan el manual de usuario, el manual técnico (`docs/manual-tecnico.md`: cómo compilar, el modelo de datos, el contrato, instalación y respaldo) y el instalador de la última versión.
- Como el backend no depende de Qt, una futura versión web puede reutilizar `core/` detrás de un servidor HTTP y la misma base.

**Lista de verificación en la PC de la universidad**

- [ ] Confirmar versión de Windows, permisos de administrador para instalar y espacio en disco para documentos.
- [ ] Instalar MySQL 8.4 y correr el instalador de la app.
- [ ] Probar inicio de sesión con cada rol y una carga de documento.
- [ ] Programar el respaldo y probar una restauración.

## Riesgos y decisiones abiertas

Ya están decididos: todo se escribe desde cero en C++ con Qt 6, el sistema queda como prototipo en una sola PC y no hay fechas fijas. Lo que sigue abierto no frena la fase 0, pero sí cambia detalles de las fases 1 y 2.

- [ ] **Quién carga los documentos:** el plan asume que la coordinación los carga en la PC. Confirmar si algún otro rol (por ejemplo, asesores) también la usará.
- [ ] **Preguntas del documento de requerimientos:** quién revisa los documentos, si los asesores califican dentro del sistema, si se ve el documento o solo su estado y qué pasa con las correcciones. El plan asume que sí se guardan versiones anteriores (RF-19).
- [ ] **Banco de Proyectos (F31):** formato del archivo oficial para poder importarlo.
- [ ] **Roles por confirmar:** la tabla de usuarios del documento dice "por confirmar"; la matriz de permisos se ajusta cuando se confirme.
- [ ] **Etapas de la residencia:** falta la lista oficial de etapas (RF-07); en el contrato es un texto libre hasta confirmarla.

**Riesgos técnicos**

| Riesgo | Mitigación |
| --- | --- |
| DLL faltantes en la PC de la universidad | `windeployqt` más prueba del instalador en una máquina virtual limpia en cada hito. |
| Interfaz y backend divergen | Contrato único con PR "contrato" aprobado por los dos; el mock se actualiza en el mismo PR. |
| La PC de la universidad falla y se pierden los datos | Respaldo diario de la base y de la carpeta de documentos, con una restauración probada. |
| Quien continúe no entiende el código | Manual técnico, guía de desarrollo al día y backend separado de la interfaz. |
