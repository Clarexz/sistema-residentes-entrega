# app/ (interfaz Qt 6, Said)

- Qt 6 Widgets (6.8 LTS, kit MSVC 2022 64-bit, con Qt SVG). Prohibido escribir SQL o incluir el
  conector de MySQL: todo dato pasa por `sr/api.h`.
- Diseño: `docs/diseno-interfaz.md` (regla 60/30/10, solo modo claro, íconos Lucide, sin puntos de
  estado ni líneas de acento). Plan: `docs/plan-interfaz-qt.md`.
- `Conversion.h` es el único lugar que convierte entre tipos del contrato y de Qt
  (`QString::fromStdString`, `toStdString()`, fechas, textos de estado y de rol).

## Estructura
- `nucleo/`: `Contexto` (backend, sesión, periodo vigente), `Estilo` (tokens + carga de
  `recursos/estilo/claro.qss`), `Iconos` (SVG de Lucide pintados del color pedido) y `VentanaPrincipal`
  (sidebar por rol + `QStackedWidget`).
- `widgets/`: piezas del diseño (`Tarjeta`, `EtiquetaEstado`, `Iniciales`, `BarraSegmentada`,
  `BarraEtapas`, `Clicable`...), `Buscador` (RF-14, Ctrl+K) y `Formulario` (altas y cambios).
- `pantallas/`: una carpeta por módulo. Cada pantalla hereda de `PantallaBase` y se estiliza con
  `setProperty("rol", "...")` + selectores en `claro.qss`; los colores no van en el código salvo lo
  que se pinta con `QPainter` (usa `estilo::k...`).
- `pantallas/seguimiento/SiguientePaso` es la regla de "Tu siguiente paso", pura y sin Qt.

## Correr la app
- Compilar: `cmake --build --preset windows-debug --target SistemaResidentes` (necesita
  `CMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64`; `windeployqt` copia las DLL al compilar).
- Busca `config.ini` en `--config`, luego en el directorio actual y luego en
  `%ProgramData%\SistemaResidentes`; si no hay ninguno, usa el backend simulado (el login avisa "Modo de demostración").
- Abre la pantalla de login (`pantallas/login`). "Cerrar sesión" vuelve al login. Para saltarla en pruebas:
  `--usuario` y `--contrasena`. Ej.: `SistemaResidentes.exe --usuario lgarza --contrasena asesor2026`.
- `--captura <carpeta>` guarda `login.png` y una imagen de cada pantalla y sale (para revisar el diseño). Con
  `--alto N` y `--ancho N` (mínimos 700 y 1180) la ventana se pinta de ese tamaño aunque la pantalla sea más chica;
  sirve para ver Inicio completo y para revisar el ancho mínimo. También guarda el expediente de Seguimiento
  desplazado hasta Documentos e Historial.
- `--prueba` corre la prueba de flujos de punta a punta (`nucleo/PruebaFlujos`): maneja los widgets reales con
  el backend simulado (login, bloqueo, cambio de contraseña, Seguimiento, formularios del panel lateral,
  navegación por rol y Ctrl+K) y escribe una línea `OK ...` o `FALLA ...` por comprobación; sale con 0 solo si
  todas pasan. La CI la corre justo después de `--captura`. Si agregas un flujo nuevo, agrégale su comprobación.

## Pantalla nueva
1. Clase en `pantallas/<modulo>/` que hereda de `PantallaBase` (o `PantallaCatalogo` si es una
   lista con filtro y alta) y recibe el `Contexto`.
2. Registrarla en `VentanaPrincipal` y en el menú, visible solo si `ctx.puede(accion)`.
3. Altas y cambios con `Formulario` (campos con etiqueta visible y validación de obligatorios).
4. Mostrar `Result::mensaje` cuando `ok == false`; nunca texto técnico.
5. Probarla con el backend simulado con 0, 1 y muchos registros, y con cada rol.
