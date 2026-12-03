# Guía de desarrollo · Sistema Residentes (ITR)

Prototipo de escritorio para una PC con Windows: C++20 + Qt 6 Widgets + MySQL 8.4.
Automatiza el seguimiento de Residencias Profesionales del Instituto Tecnológico de Reynosa.
El plan completo (requerimientos, fases, división de tareas) está en `docs/plan-de-trabajo.md`.

## Capas
- `core/` = backend nativo (Caleb). Nunca incluye Qt.
- `app/`  = interfaz Qt (Said). Nunca escribe SQL; solo usa `sr/api.h`.
- `core/include/sr/api.h` es el contrato: no lo cambies sin que te lo pidan;
  si hace falta, propón el cambio y para. Un cambio al contrato va en su propio PR
  (rama `contrato/...`) y actualiza el mock en el mismo PR.

## Comandos
- Windows (necesita Visual Studio 2022, Qt 6 y la variable `VCPKG_ROOT`):
  - Configurar: `cmake --preset windows-debug`
  - Compilar:   `cmake --build --preset windows-debug`
  - Pruebas:    `ctest --preset windows-debug`
- Linux, solo backend y pruebas: `cmake --preset linux-core && cmake --build --preset linux-core && ctest --preset linux-core`
  (para los MySql*: `sudo apt install libgtest-dev libmysqlcppconn-dev libssl-dev mysql-server`).
- vcpkg usa el triplet `x64-windows-static-md`: la API jdbc de Connector/C++ solo existe estática.
- Pruebas de MySql*: usan la base `sr_test` (ver `db/README.md`) y leen la conexión de
  `SR_TEST_MYSQL_USUARIO` (sr_app) y `SR_TEST_MYSQL_CONTRASENA`; sin conexión se saltan.
- Base local: aplicar `db/migraciones/*.sql` en orden y luego `db/semillas/*.sql` con `mysql`.
- Instalación real: `sr_base instalar` crea la base, `sr_app` y el administrador inicial y escribe
  `config.ini`; `sr_base migrar` aplica migraciones nuevas (ver `db/README.md`). Sus pruebas
  (`InstalacionPrueba.*`) necesitan una cuenta de MySQL que cree bases y usuarios:
  `SR_TEST_MYSQL_ADMIN_USUARIO` y `SR_TEST_MYSQL_ADMIN_CONTRASENA`; sin ella se saltan.
- Respaldo: `sr_base respaldar` (mysqldump + carpeta de documentos, con el usuario de la app) y
  `sr_base restaurar` (con root; prueba la huella y carga en una base temporal antes de cambiar
  nada). Sus pruebas (`RespaldoPrueba.*`) necesitan `mysqldump` en el PATH o `SR_TEST_MYSQLDUMP`.
- Instalador: `installer/setup.iss` (Inno Setup 6.3+). La parte de MySQL y `sr_base` es de Caleb;
  las líneas "Interfaz (Said)" copian `build\windows-release\app\Release\` (la app y lo que deja
  `windeployqt`) y crean los accesos directos con la carpeta de datos como carpeta de trabajo, para
  que la app encuentre `C:\ProgramData\SistemaResidentes\config.ini`. Cómo compilarlo y la prueba en la VM limpia están
  en `installer/README.md`; no se puede compilar desde Linux.

## Integración continua (GitHub Actions)
`.github/workflows/ci.yml` corre en cada PR y en cada push a `main`:
- Linux: `linux-core` con todas las pruebas, incluidas las de MySQL, la instalación y el respaldo.
- Windows (MSVC): los tres pasos de abajo sin MySQL (esas pruebas se saltan) y la compilación
  Release con la interfaz (Qt 6.8.3 con `install-qt-action`). Abre la app con `--captura` y sube las
  imágenes como artefacto `capturas`, luego corre `--prueba` (flujos de la interfaz con el backend
  simulado; falla si alguna comprobación falla); si existe `installer/setup.iss`, también el `setup.exe`
  (artefacto `instalador`).
- Release: subir la versión en `CMakeLists.txt` y `installer/setup.iss`, actualizar `installer/NOTAS-RELEASE.md`
  y crear la etiqueta `vX.Y.Z` en `main` (en GitHub: Releases → Draft a new release, o con `git push`); la CI
  arma el instalador con esa versión y lo adjunta al release (o lo crea si no existe). Tarda unos 15 minutos.
- La primera corrida en Windows compila vcpkg (más de una hora); luego sale de la caché.

## Verificación en Windows (la corre Said)
La CI ya cubre los pasos de abajo sin MySQL. Said los corre en su PC cuando hace falta lo que la
CI no ve: las pruebas `MySqlPrueba.*` en Windows, la interfaz o el instalador en una VM. Los pasos,
después de un PR de backend que toque `vcpkg.json`, `CMakePresets.json` o `core/CMakeLists.txt`:
1. `cmake --preset windows-debug`: debe terminar con `Servicios MySql*: sí`. La primera vez vcpkg
   compila `mysql-connector-cpp[jdbc]` con el triplet `x64-windows-static-md` (tarda).
2. `cmake --build --preset windows-debug`: sin errores de enlace (`LNK2019`/`LNK2038`).
3. `ctest --preset windows-debug`: todo en verde. Con `sr_test` creada (ver `db/README.md`) y
   `SR_TEST_MYSQL_CONTRASENA` definida, las pruebas `MySqlPrueba.*` corren en vez de saltarse.
Si algo falla, abre un issue con la salida completa del paso que falló.

## Backend simulado (`modo=mock`)
- `sr::crearBackend(Config{})` regresa los 11 servicios en memoria con datos de ejemplo; se pierden al cerrar.
- `sr::cargarConfig(ruta)` lee `config.ini` (ver `config.ejemplo.ini`); lo que falte se queda por omisión.
- Usuarios de prueba (uno por rol): `admin`/`admin2026`, `coordinacion`/`coord2026`,
  `lgarza`/`asesor2026` (asesor interno), `rsalinas`/`asesor2026` (asesor externo),
  `21580123`/`alumno2026` (alumno). `jperez` está desactivado.
- Tras 5 contraseñas incorrectas la cuenta se bloquea (`cuenta_bloqueada`); el administrador la
  desbloquea con `restablecerContrasena`.
- Documentos: `subir` en el mock no copia el archivo, guarda la ruta original. Los documentos de
  ejemplo no tienen archivo en disco (`rutaArchivo` responde `archivo`).
- Estados (RF-13): `Entregado` lo pone la carga; luego `EnRevision`, `ConCorrecciones` (exige
  observaciones) o `Completado` (final). Las correcciones se entregan como versión nueva, y solo
  la versión más reciente cambia de estado.
- Seguimiento e Inicio (contrato v2): `residencias->buscar(FiltroSeguimiento)` y `panel`. El estado
  agregado (`EstadoSeguimiento`) y los contadores salen de `core/src/comun/seguimiento.h`, igual en
  los dos modos. Un asesor solo ve sus residencias (`Sesion::asesorId`) y un alumno solo la suya.
- Contrato v3 (`panel`): `periodos` da la lista de periodos y el vigente (el que tiene fechas que
  abarcan hoy; si no, el próximo; si no, el último). `resumen` con periodo vacío cuenta todos y
  `avancePorMes` exige periodo. `documentosPorRevisar` cuenta documentos; `porRevisar`, residencias.
- Una fecha con `tipoDocumentoId` es fecha límite de ese formato (si pasó y no hay entrega, la
  residencia va `atrasado`); con `numeroEvaluacion` es el cierre de esa evaluación. En el mock,
  `lgarza` es el asesor 1 y `rsalinas` el asesor 3.

## Backend real (`modo=mysql`)
- Los 11 servicios del contrato v3 están implementados contra MySQL (RF-01 a RF-19, más Seguimiento
  e Inicio). Cambiar `modo=mysql` en `config.ini` no requiere tocar las pantallas: mismas reglas y
  mensajes que el mock.
- Seguimiento e Inicio cargan las residencias del periodo en pocas consultas (`cargarSeguimiento`)
  y calculan con `comun/seguimiento.h`; la lista se pagina en memoria (decenas de residencias por
  periodo, no miles).
- Con la semilla `db/semillas/900_desarrollo.sql` se entra con `admin`/`admin2026`.
- `db/demostracion/datos.sql` (opcional, solo para presentar) carga los mismos datos y usuarios de
  prueba del mock. `DemostracionPrueba` compara los dos backends: si cambias los datos del mock,
  cambia ese archivo en el mismo PR.
- Documentos: `subir` copia el archivo a `carpetaDocumentos` (`<matrícula>/<residencia>_<formato>_v<n>.<ext>`),
  comprueba el SHA-256 de la copia y la deja de solo lectura. `rutaArchivo` vuelve a comprobar la
  huella y responde `archivo` si el documento cambió fuera del sistema (RNF-11).
- Evaluaciones: un asesor solo califica a su nombre, según `asesor.usuario_id`. Se liga con
  `Asesor::usuarioId` al guardar el asesor: la cuenta debe tener el rol de su tipo y no estar ligada
  a otro asesor. El administrador puede capturar por el asesor.

## Reglas
- Mensajes al usuario en español. Errores como `Result`, sin excepciones hacia `app/`.
- SQL solo con consultas preparadas. Nada de contraseñas en el repo (`config.ini` está en `.gitignore`).
- Ramas `back/`, `front/`, `contrato/`, `db/`, `fix/`. Un PR por función, revisado por el otro.
- Commits en español con prefijo: `feat(alumnos): ...`, `fix(login): ...`, `db: ...`, `docs: ...`.
- Nombres de dominio en español (`Alumno`, `Residencia`), términos técnicos en inglés (`Result`, `Service`).
- Si descubres algo que el otro necesita saber (una regla de negocio, un comando), agrégalo a este archivo en el mismo PR.
