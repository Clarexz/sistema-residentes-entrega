# Manual técnico: backend del Sistema Residentes

Para quien mantenga o continúe el sistema. Cubre el backend (`core/`), la base de datos, la instalación y el mantenimiento. La interfaz Qt (`app/`) tiene sus propios documentos: `docs/diseno-interfaz.md` y `docs/plan-interfaz-qt.md`. Los requerimientos (RF-01 a RF-19, RNF-01 a RNF-12) y las fases están en `docs/plan-de-trabajo.md`.

## 1. Arquitectura

```
app/  (Qt 6 Widgets)  ──usa──>  core/include/sr/api.h  <──implementan──  core/src/mock/   (memoria)
                                  (el contrato)                          core/src/mysql/  (MySQL 8.4)
                                                                         core/src/comun/  (reglas compartidas)
```

- **El contrato** (`core/include/sr/api.h`) es lo único que la interfaz ve. Tiene los tipos del dominio (`Alumno`, `Residencia`, `EntregaDocumento`...), 11 servicios (`IAuthService` ... `IPanelService`), `Result<T>` y `crearBackend(Config)`. Ninguna función lanza excepciones hacia la interfaz: todo error regresa como `Result` con un `codigo` (`no_autorizado`, `datos_invalidos`, `duplicado`, `sin_conexion`, `archivo`...) y un `mensaje` en español listo para mostrarse.
- **Dos implementaciones** con el mismo comportamiento:
  - `modo=mock`: datos de ejemplo en memoria (`core/src/mock/datos_mock.cpp`). Sirve para construir pantallas sin base.
  - `modo=mysql`: la real.
  - Cambiar `modo` en `config.ini` no requiere tocar la interfaz.
- **`core/src/comun/`** guarda las reglas que no dependen del almacenamiento: validaciones con sus mensajes (`validacion.h`), el estado agregado de Seguimiento (`seguimiento.h`), fechas y texto (`texto.h`), SHA-256 (`sha256.h`) y la lectura de `config.ini` (`config.cpp`). Una regla nueva va ahí, para que el mock y MySQL respondan igual.
- **Permisos (RF-18):** `permitido(Rol, Accion)` en `core/src/permisos.cpp`. La interfaz lo usa para mostrar u ocultar botones, y cada servicio lo vuelve a revisar. Además, un asesor solo ve sus residencias (`Sesion::asesorId`) y un alumno solo la suya.
- **El backend no depende de Qt.** Una versión web futura puede usar `core/` detrás de un servidor HTTP con la misma base.

## 2. Compilar y probar

| Dónde | Comandos |
|---|---|
| Windows (VS 2022, Qt 6, `VCPKG_ROOT`) | `cmake --preset windows-debug` · `cmake --build --preset windows-debug` · `ctest --preset windows-debug` |
| Windows, para el instalador | `cmake --preset windows-release` · `cmake --build --preset windows-release` |
| Linux (solo backend) | `cmake --preset linux-core && cmake --build --preset linux-core && ctest --preset linux-core` |

- vcpkg usa el triplet `x64-windows-static-md`: la API `jdbc` de MySQL Connector/C++ solo se compila estática, y OpenSSL queda estático también. La app solo necesita el redistribuible de Visual C++.
- En Linux: `sudo apt install libgtest-dev libmysqlcppconn-dev libssl-dev mysql-server`.
- Las pruebas de MySQL usan la base `sr_test` (ver `db/README.md`) y se saltan si no hay conexión. Variables de entorno:

| Variable | Para qué |
|---|---|
| `SR_TEST_MYSQL_USUARIO`, `SR_TEST_MYSQL_CONTRASENA` | `sr_app` con todos los permisos sobre `sr_test` |
| `SR_TEST_MYSQL_ADMIN_USUARIO`, `SR_TEST_MYSQL_ADMIN_CONTRASENA` | una cuenta que cree bases y usuarios (pruebas de instalación y restauración) |
| `SR_TEST_MYSQLDUMP` | ruta de `mysqldump` si no está en el PATH |

- Cada servicio tiene sus pruebas en `tests/`. `test_mock.cpp` y `test_mysql_*.cpp` comprueban lo mismo en los dos modos.

## 3. Estructura del repositorio

```
core/include/sr/api.h        el contrato (versión en kVersionContrato)
core/src/comun/              reglas compartidas
core/src/mock/               servicios en memoria
core/src/mysql/              servicios MySQL, conexión, contraseñas, instalación y respaldo
core/herramienta/sr_base.cpp herramienta de instalación y mantenimiento
db/migraciones/              esquema, un archivo por cambio (NNN_descripcion.sql)
db/semillas/                 catálogos (001) y datos de desarrollo (9xx, nunca en producción)
installer/                   instalador Inno Setup
tests/                       GoogleTest
```

## 4. Base de datos

MySQL 8.4, InnoDB, `utf8mb4_0900_ai_ci`: las búsquedas no distinguen acentos ni mayúsculas.

| Tabla | Qué guarda |
|---|---|
| `migracion` | migraciones aplicadas (la lee `sr_base`) |
| `usuario` | cuentas: hash PBKDF2, sal, iteraciones, intentos fallidos, rol |
| `alumno` | estudiantes, por matrícula (número de control) |
| `asesor` | asesores internos (con número de empleado) y externos (empresa); `usuario_id` liga su cuenta |
| `proyecto` | proyectos y banco de proyectos (RF-15) |
| `residencia` | alumno + proyecto + asesores + periodo + etapa; una por alumno y periodo |
| `fecha_actividad` | calendario; `tipo_documento_id` = fecha límite de ese formato, `numero_evaluacion` = cierre de esa evaluación |
| `tipo_documento` | catálogo de formatos oficiales (SOL, CPR, CAC, F37, EVS, F24, CTE, ANX) |
| `entrega_documento` | cada versión de cada archivo: ruta, SHA-256, tamaño, estado |
| `entrega_historial` | cada cambio de estado con su observación (RF-19) |
| `evaluacion` | calificaciones 1.ª a 3.ª por asesor (RF-12, RF-16) |

- **Migraciones:** un archivo nuevo por cambio, con el número siguiente. Una migración que ya está en `main` nunca se edita. Cada una termina con `INSERT INTO migracion`. Cada sentencia acaba con `;` al final de su línea, sin comentarios después, porque así se parten los archivos al aplicarlos.
- **Consultas:** siempre preparadas. La única excepción son las sentencias de cuentas y bases de `sr_base` (`CREATE USER`, `CREATE DATABASE`), que no admiten `?`. Ahí los nombres se validan con `esIdentificadorSeguro` antes de usarse.
- **Usuarios de MySQL:** la app entra con `sr_app`, que solo tiene `SELECT, INSERT, UPDATE, DELETE` sobre `sistema_residentes` (RNF-10). `root` solo se usa para instalar, migrar y restaurar.

## 5. Reglas de negocio importantes

- **Inicio de sesión (RF-01):**
  - Las contraseñas se guardan con PBKDF2-HMAC-SHA256 (600 000 iteraciones, sal de 16 bytes) usando OpenSSL.
  - Tras 5 intentos fallidos la cuenta se bloquea. El administrador la desbloquea con `restablecerContrasena`.
  - Un usuario que no existe y una contraseña incorrecta dan el mismo mensaje.
- **Documentos (RF-08 a RF-13, RNF-11):**
  - `subir` copia el archivo a `carpetaDocumentos/<matrícula>/<residencia>_<formato>_v<n>.<ext>`, comprueba el SHA-256 de la copia y la deja de solo lectura.
  - `rutaArchivo` vuelve a comprobar la huella y responde `archivo` si alguien cambió el documento fuera del sistema.
  - Estados: `Entregado` (lo pone la carga), luego `EnRevision`, `ConCorrecciones` (exige observaciones) o `Completado` (final).
  - Las correcciones se entregan como versión nueva, y solo la versión más reciente cambia de estado.
- **Estado agregado de Seguimiento** (`comun/seguimiento.h`): gana la primera regla que se cumple. Las reglas se aplican a la última versión de cada formato.

  | Orden | Estado | Cuándo |
  |---|---|---|
  | 1 | `PorRevisar` | algo está entregado o en revisión |
  | 2 | `ConCorrecciones` | algo tiene correcciones |
  | 3 | `SinEntregar` | falta un formato obligatorio |
  | 4 | `Terminado` | todos los obligatorios están completados |

  Una residencia va **atrasada** si pasó la fecha límite de un formato y no hay ninguna entrega de él.
- **Evaluaciones:** un asesor solo califica a su nombre (`asesor.usuario_id`). El administrador puede capturar por él. La escala es de 0 a 100.

## 6. Configuración

`C:\ProgramData\SistemaResidentes\config.ini`. Lo escribe el instalador; el modelo es `config.ejemplo.ini`. Contiene la contraseña de `sr_app`, así que nunca se sube al repositorio.

```ini
[backend]
modo=mysql            ; o mock
[mysql]
host=localhost
puerto=3306
base=sistema_residentes
usuario=sr_app
contrasena=...
[documentos]
carpeta=C:\ProgramData\SistemaResidentes\documentos
```

## 7. Instalación y mantenimiento (`sr_base`)

`sr_base.exe` queda junto a la app. Las contraseñas nunca van en la línea de comandos: se leen de `SR_MYSQL_CONTRASENA` y `SR_ADMIN_CONTRASENA`, o de la entrada estándar.

| Tarea | Comando |
|---|---|
| Instalar desde cero | `sr_base instalar --db db --config <config.ini> --documentos <carpeta>` |
| Actualizar la app (migraciones nuevas) | `sr_base migrar --db db` |
| Respaldar | `sr_base respaldar --config <config.ini> --destino <carpeta> --mysqldump <ruta>` |
| Restaurar | `sr_base restaurar --config <config.ini> --respaldo <carpeta del respaldo>` |

- **`instalar`** se puede repetir sin perder datos. Cada vez genera una contraseña nueva para `sr_app` y reescribe `config.ini`.
- **El respaldo diario** lo corre la tarea programada "SistemaResidentes\Respaldo diario" a las 14:00, que ejecuta `C:\ProgramData\SistemaResidentes\respaldo.cmd`. El script también se puede correr con doble clic.
- **Cada respaldo** es una carpeta `AAAA-MM-DD_HHMMSS` con `base.sql`, `documentos\` y `respaldo.txt` (huella SHA-256). Se conservan los 30 más recientes.
- **`restaurar`:**
  - Revisa la huella y carga el respaldo en una base temporal. Solo si todo entró, cambia las tablas de la base real.
  - Los documentos actuales se apartan en `documentos.antes_<fecha>` en lugar de borrarse.
  - Cierra la app antes de restaurar.
- **El instalador** (`installer/setup.iss`, ver `installer/README.md`) exige MySQL 8.4 instalado con su MSI. Corre `instalar` la primera vez y `migrar` en las actualizaciones, y programa el respaldo.

## 8. Cómo extender

- **Una regla de negocio nueva:** va en `core/src/comun/` con su prueba, y se llama desde los dos modos.
- **Un campo o tabla nueva:**
  1. Agrega una migración `NNN_*.sql`.
  2. Actualiza los servicios MySQL y el mock.
  3. Si la interfaz lo necesita, cambia el contrato: en su propio PR (`contrato/...`), subiendo `kVersionContrato` y actualizando el mock en el mismo PR.
- **Un servicio nuevo:**
  1. Agrega la interfaz `I...Service` y su campo en `Backend`.
  2. Implementa `Mock...` y `MySql...`.
  3. Regístralo en `crearBackendMock` y `crearBackendMySql`.
  4. Escribe sus pruebas en los dos modos.
- **Convenciones:**
  - Nombres de dominio en español y términos técnicos en inglés.
  - Commits en español con prefijo (`feat(alumnos): ...`).
  - Ramas `back/`, `front/`, `contrato/`, `db/`, `fix/`.

## 9. Problemas comunes

| Síntoma | Causa probable |
|---|---|
| La app dice "No se pudo conectar con la base de datos" | El servicio de MySQL no está corriendo (`services.msc`), o la contraseña de `config.ini` ya no coincide (alguien volvió a correr `instalar` con otro `config.ini`). |
| Un documento responde que fue "modificado fuera del sistema" | Alguien lo modificó o reemplazó fuera del sistema. Restaura el archivo desde un respaldo. |
| El respaldo no aparece | Revisa `respaldos.log` en la carpeta de respaldos y `mysqldump.log` dentro de la última carpeta. |
| `instalacion.log` muestra `sin_conexion` | La contraseña de root es incorrecta o MySQL no escucha en `localhost:3306`. |
| En Windows, falla el enlace con `LNK2038` | El preset no usa el triplet `x64-windows-static-md`. |
