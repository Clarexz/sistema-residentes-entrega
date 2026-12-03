# core/ (backend, Caleb)

- C++20 estándar. Prohibido incluir Qt o `<windows.h>`: este código también compila en Linux.
- Cada servicio de `sr/api.h` tiene dos implementaciones:
  - `src/mock/` en memoria, con datos de ejemplo realistas; la usa la interfaz mientras no hay MySQL.
  - `src/mysql/` real, con MySQL Connector/C++ (API clásica `jdbc`).
- `src/comun/` tiene lo que comparten las dos implementaciones: validaciones con sus mensajes
  (`validacion.h`), texto y fechas (`texto.h`), SHA-256 (`sha256.h`), el estado agregado de
  Seguimiento e Inicio (`seguimiento.h`, funciones puras con `hoy` como parámetro) y la lectura
  de `config.ini` (`config.cpp`). Una regla de negocio nueva
  va ahí para que el mock y MySQL respondan igual.
- Rutas de archivo: el contrato las da en UTF-8; conviértelas con `comun::rutaDesdeUtf8`, nunca
  con `std::filesystem::path(std::string)` (en Windows rompe acentos y ñ).
- Toda función pública valida el permiso con `permitido(sesion.rol, Accion::...)` antes de tocar datos
  y regresa `codigo::kNoAutorizado` si no lo tiene.
- Todo acceso a la base va dentro de `mysql::protegido<T>(...)` (`src/mysql/conexion.h`), que
  convierte las excepciones del conector en `Result` (duplicado, sin conexión, datos inválidos...).
- Lee todas las columnas de un `ResultSet` antes de ejecutar otra consulta en la misma conexión.
- Las excepciones del conector se atrapan dentro del servicio y se convierten en `Result::error`
  con un mensaje en español para el usuario.

## Migraciones
- Archivo nuevo por cambio: `db/migraciones/NNN_descripcion.sql` (número siguiente, tres dígitos).
- Nunca edites una migración que ya está en `main`; crea otra.
- Tablas InnoDB, `utf8mb4`, llaves foráneas explícitas.

## Pruebas
- Cada servicio nuevo llega con su prueba en `tests/` (GoogleTest).
- Las pruebas del mock no necesitan MySQL; las de `MySql*` usan la base `sr_test`
  y se saltan (`GTEST_SKIP`) si no hay conexión. Hereda de `sr::prueba::MySqlPrueba`
  (`tests/mysql_prueba.h`): recrea el esquema desde `db/` antes de cada prueba.
