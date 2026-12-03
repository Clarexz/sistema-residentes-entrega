# Plan de la interfaz en Qt (Said)

Cómo llevar el diseño aprobado ([`diseno-interfaz.md`](diseno-interfaz.md), maqueta en [`vista-previa.html`](vista-previa.html)) a `app/` con Qt 6 Widgets, contra el contrato `sr/api.h`. Sigue las fases de [`plan-de-trabajo.md`](plan-de-trabajo.md).

## 1. Qué hay que instalar

| Pieza | Versión | Notas |
| --- | --- | --- |
| Visual Studio 2022 | 17.x | Carga de trabajo "Desarrollo para el escritorio con C++" (MSVC v143 y SDK de Windows). Ya lo tienes. |
| Qt 6 | 6.8 LTS, kit **MSVC 2022 64-bit** | Con el instalador en línea de Qt. Módulos: Qt Widgets (base), **Qt SVG** (íconos Lucide) y Qt Tools (Designer). No hace falta Qt Charts. |
| CMake | 3.24 o más | Viene con Visual Studio. |
| vcpkg | `VCPKG_ROOT` definido | Para el backend (conector MySQL, OpenSSL, GTest). |
| Qt VS Tools (opcional) | extensión de VS | Abre los `.ui` en Designer desde Visual Studio. |

Variable de entorno: `CMAKE_PREFIX_PATH=C:\Qt\6.8.x\msvc2022_64`. Comprueba con `cmake --preset windows-debug`.

## 2. Estructura de `app/`

```text
app/
├─ CMakeLists.txt             qt_add_executable, AUTOUIC/AUTOMOC/AUTORCC, enlaza sr_core
├─ main.cpp                   QApplication, fuentes, estilo, crearBackend(config), login
├─ Conversion.h               QString <-> std::string, fechas ISO <-> QDate, Rol/Estado -> texto
├─ recursos/
│  ├─ recursos.qrc
│  ├─ fuentes/                FiraSans-{Regular,Medium,SemiBold}.ttf, FiraCode-Medium.ttf (OFL)
│  ├─ iconos/                 SVG de Lucide usados (house, file-check, users, ...), ISC
│  └─ estilo/
│     ├─ tokens.h             colores y tamaños como constexpr (una sola fuente de verdad)
│     └─ claro.qss            hoja de estilo; usa los mismos valores
├─ nucleo/
│  ├─ VentanaPrincipal.{h,cpp}   sidebar + QStackedWidget de pantallas
│  ├─ Sidebar.{h,cpp}            módulos según sr::permitido, contador de pendientes
│  ├─ Navegacion.h               enum Pantalla, ir(Pantalla, filtro)
│  └─ Iconos.{h,cpp}             carga un SVG de Lucide y lo pinta del color pedido
├─ widgets/                   componentes reutilizables (sección 4)
├─ modelos/                   QAbstractListModel/TableModel sobre vectores del contrato
└─ pantallas/
   ├─ login/  inicio/  seguimiento/  estudiantes/  proyectos/
   ├─ asesores/  fechas/  reportes/  usuarios/
```

Las pantallas sencillas (formularios) van con `.ui` de Designer, como dice `app/README.md`. Las tarjetas con dibujo propio (barras, iniciales, bloque de siguiente paso) son widgets en C++.

## 3. Estilo global

- **`tokens.h`**: los colores 60/30/10, los radios (18, 14, 11, 6), los tamaños de letra (30, 18, 14, 13.5, 12) y la sombra. Los widgets de `QPainter` leen de aquí y `claro.qss` se escribe con los mismos valores.
- **QSS por propiedades.** Se usa `setProperty("rol", "card")`, `"btnPrim"`, `"btnOsc"`, `"btnSec"`, `"estado", "rev"`, etc., y se estiliza con selectores `[rol="card"]`. Así no hay que crear una clase por cada variante.
- **Sombras:** `QGraphicsDropShadowEffect` solo en las tarjetas de primer nivel (una por tarjeta, blur 16 y opacidad baja). **Nunca** en filas de listas, porque es lento.
- **Fuentes:** se registran con `QFontDatabase::addApplicationFont` desde el `.qrc`, y luego `QApplication::setFont(QFont("Fira Sans", 10))`. Ojo: Qt mide en puntos y 14 px son unos 10.5 pt a 96 dpi. Se activa `Qt::AA_EnableHighDpiScaling` (ya viene por defecto en Qt 6).
- **Íconos:** `Iconos::get("file-check", color, 18)` renderiza el SVG con `QSvgRenderer` en un `QPixmap` y lo guarda en caché por nombre, color y tamaño.

## 4. Widgets propios (`app/widgets/`)

| Widget | Base | Qué hace | Se usa en |
| --- | --- | --- | --- |
| `Tarjeta` | `QFrame` | Fondo blanco, borde, radio y sombra, con un encabezado opcional (título de 18 y subtítulo) y un área de contenido | Todo |
| `TarjetaTarea` | `Tarjeta` + `clicked` | Ícono en un cuadro (variantes normal, aviso y error), cifra con unidad, frase y pie con texto y "Acción →" | Inicio |
| `EtiquetaEstado` | `QLabel` | Texto y relleno según `EstadoDoc`, con radio de 6 | Listas, documentos, historial |
| `Iniciales` | `QWidget` (paint) | Círculo con iniciales y la variante apilada `GrupoIniciales` con "+N" | Sidebar, listas, meses |
| `BarraSegmentada` | `QWidget` (paint) | Segmentos sólidos proporcionales con 3 px de separación y un estado vacío con borde punteado | Inicio (meses) |
| `BarraEtapas` | `QWidget` (paint) | N tramos (hecho, actual o pendiente) con su nombre debajo | Expediente |
| `BarraCalificacion` | `QWidget` (paint) | Pista de 8 px con relleno marino según la calificación | Calificaciones |
| `PestanasFiltro` | `QWidget` con `QButtonGroup` | Pestañas exclusivas con contador; la activa va en marino con el contador en acento | Seguimiento |
| `Selector` | `QComboBox` con estilo | Etiqueta pequeña y valor en negrita ("Carrera **Todas**") | Filtros |
| `BloqueSiguientePaso` | `QFrame` | Bloque marino con etiqueta, título, texto, archivo y botones; se arma con un `SiguientePaso` (sección 6) | Seguimiento |
| `DelegadoResidente` | `QStyledItemDelegate` | Pinta una fila de la lista marina: iniciales, nombre, matrícula en Fira Code y la línea de espera | Lista de Seguimiento |
| `FilaDocumento` | `QWidget` | Ícono, nombre, versión y fecha, `EtiquetaEstado` y de quién es el turno | Documentos |
| `Buscador` | `QLineEdit` + `QCompleter` | Ícono de lupa y atajo `Ctrl+K`; resultados agrupados de `IBusquedaService` | Encabezado |

Cada widget se prueba en una ventana de muestra (`app/muestrario/`, solo en Debug) con 0, 1 y muchos datos, antes de ponerlo en una pantalla.

## 5. Desplazamiento fijo (Seguimiento)

```text
QWidget Seguimiento (QVBoxLayout)
├─ Encabezado          (fijo)
├─ Filtros             (fijo)
└─ QSplitter / QHBoxLayout (stretch = 1)
   ├─ QListView lista marina     (su propio scroll, ancho 320)
   └─ QScrollArea detalle        (widgetResizable = true; el único que se desplaza)
```

El sidebar está fuera del `QStackedWidget`, así que nunca se mueve. Inicio usa un solo `QScrollArea` para todo su contenido, debajo del encabezado.

## 6. Lógica de "Tu siguiente paso"

Una función pura en `pantallas/seguimiento/SiguientePaso.{h,cpp}` recibe las entregas, las evaluaciones, la `Sesion` y la fecha de hoy, y regresa `{titulo, texto, entregaId, acciones[]}`. Como es pura, se puede probar sin interfaz. Las reglas van en orden y gana la primera que se cumple:

1. Hay una entrega `Entregado` o `EnRevision` y el rol puede revisar → "Revisa el {formato}", con las acciones Aprobar y Pedir correcciones.
2. Hay una evaluación cuyo cierre es en 7 días o menos, sin calificación, y la sesión es del asesor asignado → "Captura la {n}ª evaluación", con la acción Capturar calificación.
3. Hay una entrega `ConCorrecciones` → "Espera la corrección de {nombre}", con la acción Subir nueva versión (la coordinación carga lo que le entregan).
4. Hay un formato obligatorio pendiente con fecha vencida → "{nombre} no ha entregado el {formato}", con la acción Subir documento.
5. Si no se cumple ninguna → "Todo al día", sin acciones.

Pedir correcciones abre un diálogo con observaciones obligatorias. La regla está en el backend, pero la interfaz también valida que el campo no vaya vacío (RF-13).

## 7. Datos que faltan en el contrato

Las pantallas de detalle salen con lo que ya hay. **Inicio y la lista de Seguimiento** necesitan consultas globales que `api.h` v1 no tiene:

| Necesidad | Propuesta (PR `contrato/panel-coordinacion`, lo aprueba Caleb) |
| --- | --- |
| Lista de residencias del periodo con su estado para la lista y las pestañas | `IResidenciaService::buscar(Sesion, Filtro, EstadoSeguimiento)` → `Pagina<ResumenResidencia>`, con nombre, matrícula, carrera, documento en espera, días esperando y estado agregado |
| Contadores de las pestañas y de las tarjetas de Inicio | `IPanelService::resumen(Sesion, periodo)` → `{porRevisar, conCorrecciones, sinEntregar, terminados, atrasados, evaluacionesProximas, activos}` |
| Avance por mes | `IPanelService::avancePorMes(Sesion, periodo)` → vector de `{mes, alCorriente, porRevisar, atrasados, matriculasAtrasados}` |
| Cola "Revisa primero" | Se cubre con `buscar` filtrando por revisar y ordenando por días |

Mientras se aprueba, la interfaz puede calcularlo en `app/` con varias llamadas al mock, pero eso **no** escala con MySQL. Mejor proponer el contrato temprano, como pide la guía de desarrollo (`docs/guia-desarrollo.md`): propón el cambio y para.

## 8. Orden de trabajo (ramas `front/...`)

| # | Rama | Entrega | Depende de |
| --- | --- | --- | --- |
| 1 | `front/esqueleto-qt` | `app/CMakeLists.txt`, `main.cpp`, recursos (fuentes, íconos, `claro.qss`, `tokens.h`) y una ventana vacía que compila y abre | Qt instalado |
| 2 | `front/ventana-principal` | `VentanaPrincipal` y `Sidebar` con módulos por rol, navegación y la tarjeta de OpenKM | `back/mock-contrato` en `main` |
| 3 | `front/widgets-base` | `Tarjeta`, `EtiquetaEstado`, `Iniciales`, botones, `Iconos` y el muestrario | 1 |
| 4 | `front/pantalla-login` | Login (RF-01) con la `Sesion` guardada → **hito v0.1** con Estudiantes | 2, 3 |
| 5 | `front/estudiantes` | Lista y panel lateral de formulario (RF-03) | 3 |
| 6 | `contrato/panel-coordinacion` | Lo de la sección 7, junto con el mock (PR propio, revisado por Caleb) | conversarlo con Caleb |
| 7 | `front/seguimiento` | Filtros, lista con delegado, expediente, `BarraEtapas`, `SiguientePaso` y sus pruebas, documentos e historial | 3, 6 |
| 8 | `front/inicio` | Tarjetas de tarea, `BarraSegmentada` por mes, cola y fechas | 3, 6 |
| 9 | `front/banco-asesores` | Tarjetas horizontales y asignación (RF-04, 05, 15) | 3 |
| 10 | `front/fechas-reportes-usuarios` | Formularios restantes, exportar CSV y administración de usuarios | 3 |
| 11 | `front/busqueda-global` | `Buscador` con `Ctrl+K` (RF-14) | `IBusquedaService` |
| 12 | `front/pulido` | Mensajes, estados vacíos, accesibilidad de teclado y capturas para el manual | todo |

Cada PR: menos de 400 líneas, probado con el mock con 0, 1 y muchos registros, `/code-review` y la revisión de Caleb.

## 9. Criterios de "se ve como la maqueta"

- [ ] Las capturas en 1440×900 se parecen a las de `docs/capturas/` (colores, tamaños y espaciado).
- [ ] La regla 60/30/10 se respeta: el acento solo aparece en una acción principal por bloque.
- [ ] No hay puntos de estado, ni líneas de acento en tarjetas, ni barras rayadas.
- [ ] Solo hay íconos de Lucide.
- [ ] En Seguimiento solo se desplaza el detalle.
- [ ] Todo funciona con el teclado (Tab, Enter, `Ctrl+K`) y el foco se ve.
- [ ] Los textos de error salen del `Result::mensaje`, nunca son texto técnico.

## 10. Riesgos

| Riesgo | Mitigación |
| --- | --- |
| Las sombras hacen lenta la ventana | Solo en tarjetas de primer nivel; si se nota, se reemplazan por un borde de 1 px más oscuro. |
| QSS no hace todo (sombras, segmentos, iniciales) | Esas piezas ya están planeadas como widgets con `QPainter` (sección 4). |
| Inicio depende de consultas que no existen | Se hace primero Seguimiento con los datos actuales y se propone el contrato en el paso 6. |
| Escalado en pantallas con 125–150 % | Se prueba en la PC de la universidad y se usan tamaños en puntos y layouts, no píxeles fijos. |
