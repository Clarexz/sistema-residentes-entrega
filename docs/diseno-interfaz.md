# Diseño de interfaz: Sistema Residentes (ITR)

Diseño visual de `app/` (Qt 6 Widgets), aprobado el 28 de noviembre de 2026. La maqueta de referencia de Inicio y Seguimiento está en [`vista-previa.html`](vista-previa.html) y sus capturas en [`capturas/`](capturas/). El plan para construirlo en Qt está en [`plan-interfaz-qt.md`](plan-interfaz-qt.md).

## Principios

1. **La coordinación es la usuaria principal.** En la v1 los alumnos no usan la PC, sino que la coordinación carga sus documentos. Asesor y Administrador reusan las mismas pantallas con menos módulos (RF-18).
2. **Cada pantalla dice qué hacer sin explicarlo.** Cada tarjeta lleva una cifra con su unidad, una frase de lo que significa y la acción que sigue. Los títulos de sección son preguntas o instrucciones ("¿Cómo van las entregas este periodo?", "Revisa primero estos documentos"), con un subtítulo corto.
3. **El orden de la pantalla es el orden del trabajo.** En Seguimiento, lo primero después del expediente es el bloque **Tu siguiente paso**.
4. **Solo se muestra lo que el contrato tiene.** No hay fotos de perfil, así que se usan iniciales. Las etapas son texto libre hasta que exista la lista oficial (RF-07).

## Color: regla 60/30/10, solo modo claro

| Parte | Token | Valor | Dónde va |
| --- | --- | --- | --- |
| **60 · neutro** | `fondo` | `#E8EDF4` | Fondo de la ventana, un poco más oscuro que las tarjetas para que no se pierdan |
| | `sup` | `#FFFFFF` | Tarjetas |
| | `sup2` | `#F5F7FB` | Zonas internas, pistas de barras, fila seleccionada |
| | `borde` | `#D3DBE7` | Borde de 1 px de tarjetas y campos |
| **30 · marino** | `marino` | `#1B2A4A` | Sidebar, lista de residentes, bloque "Tu siguiente paso", títulos, botón oscuro, pestaña activa |
| | `marino2` | `#2A3D66` | Hover y tarjetas dentro de lo marino |
| | `marino-txt` | `#C9D3E6` | Texto secundario sobre marino |
| **10 · acento** | `acento` | `#CDEB3A` | Solo la acción principal, el contador de la pestaña activa, el progreso "al corriente" y la fecha más próxima; siempre con texto marino encima |
| Semánticos | `aviso` | `#F0A531` | Por revisar o próximo a vencer (texto `#3A2500`) |
| | `error` | `#DE4146` | Atrasado o con correcciones (texto blanco) |
| Texto | `texto`, `texto2`, `texto3` | `#1B2A4A`, `#5A6782`, `#7A86A0` | Principal, secundario y apagado |

No hay modo oscuro.

## Tipografía y jerarquía

- **Fira Sans** para la interfaz y **Fira Code** para datos (matrículas, fechas del historial, nombres de archivo). Las dos TTF se incluyen en el instalador, con Segoe UI y Consolas como respaldo.
- Escala: título de pantalla **30/600** · título de sección **18/600** · subtítulo **13.5** en `texto2` · cifra de tarjeta **38/600** · cuerpo **14** · mínimo **12**.

## Reglas de forma

- Tarjetas: radio de 18 px, borde de 1 px y sombra suave (dos capas de `rgba(27,42,74,.06–.07)`).
- Estados: etiqueta con radio de 6 px, relleno sólido y texto: `Aprobado` (acento), `Por revisar` (aviso), `Con correcciones` (error), `Sin entregar` (neutro con borde).
- **Prohibido:** badges con punto de color a la izquierda, barras o bordes de acento en tarjetas o en el menú activo, y rayado diagonal en barras. Las barras de progreso son sólidas, por segmentos con 3 px de separación.
- Íconos: solo **Lucide** (SVG, licencia ISC), trazo de 1.9 y 18–21 px. El módulo activo del menú se marca con fondo blanco y texto marino.

## Estructura de la ventana

- **Sidebar marino flotante:**
  - Arriba: logo ITR, tarjeta de perfil (iniciales, nombre y cargo) y módulos agrupados en **Trabajo diario** (Inicio, Seguimiento con contador, Fechas) y **Catálogos** (Estudiantes, Banco de proyectos, Asesores, Reportes), filtrados por `sr::permitido`.
  - Abajo: la tarjeta **¿Necesitas un formato?**, que abre OpenKM (RF-08).
- **Encabezado de pantalla:** título, una línea que explica la pantalla y el buscador global (RF-14, `Ctrl+K`).
- **Desplazamiento:** el sidebar, el encabezado, los filtros y la lista de residentes quedan fijos. Solo se desplaza el contenido de detalle.

## Inicio de la Coordinadora

1. **Saludo con resumen:** "Buenos días, Rosa. Tienes 12 documentos esperando revisión y 9 evaluaciones esta semana."
2. **Cuatro tarjetas de tarea.** Cada una tiene ícono, cifra con unidad, frase y acción. Las urgentes llevan el ícono sobre aviso y los atrasos sobre error:
   - **Por revisar:** 12 documentos.
   - **Atrasados:** 6 residentes.
   - **Evaluaciones que vencen pronto.**
   - **Residentes activos.**
3. **¿Cómo van las entregas este periodo?** Arriba van los totales con su color. Debajo, una fila por mes con una barra sólida segmentada y, a la derecha, las iniciales de los atrasados o un texto ("Todos al día", "Todavía no empieza"). Al pulsar un mes se abre Seguimiento filtrado (RF-07, RF-11).
4. **Revisa primero estos documentos:** la cola ordenada por días de espera, con un botón Revisar en cada fila.
5. **Próximas fechas:** la más cercana va resaltada en marino con el día en acento (RF-06).

**Variante para el Asesor:** solo sus residentes, y las tarjetas cambian a evaluaciones por capturar (RF-12, RF-16).

## Seguimiento (master-detail)

- **Filtros fijos:**
  - Pestañas: Todos · Por revisar · Con correcciones · Sin entregar · Terminados, cada una con su contador.
  - Selectores de Carrera y Asesor.
- **Lista marina fija:** cada residente muestra iniciales, nombre, matrícula y una línea con lo que espera ("F24 · espera hace 6 días"). El seleccionado va sobre blanco.
- **Detalle desplazable, en este orden:**
  1. **Expediente:** nombre, matrícula, carrera, proyecto, empresa y asesores, con una barra de etapas (hechas en marino, la actual en acento y las que faltan en neutro).
  2. **Tu siguiente paso:** bloque marino con la instrucción, el archivo (nombre, fecha, tamaño y huella verificada) y las acciones **Aprobar** (acento) y **Pedir correcciones**. El texto y los botones cambian según el estado (ver el plan de Qt).
  3. **Calificaciones:** tres tarjetas, una por evaluación. La que vence pronto lleva borde de aviso y la que aún no toca va apagada.
  4. **Documentos:** cada uno muestra estado y de quién es el turno ("Te toca revisarlo", "Ana debe corregirlo", "Nada pendiente"), más el botón **Subir documento** (RF-09, RF-10).
  5. **Historial del documento seleccionado:** versiones y observaciones citadas (RF-13, RF-19).

## Otras pantallas (con el mismo lenguaje)

- **Banco de proyectos y Asesores:** buscador con selectores arriba y tarjetas horizontales (clave, título, empresa, carrera, asesor y estado), con la acción **Asignar residente** en acento (RF-04, RF-05, RF-15).
- **Estudiantes, Usuarios y Fechas:** lista en una tarjeta con buscador. El formulario se abre en un panel lateral de 420 px que entra por la derecha sobre un velo marino, con validación bajo cada campo (RNF-01). Se cierra con Esc, clic fuera del panel, la X o Cancelar; mientras está abierto, el resto de la ventana queda bloqueado.
- **Reportes:** tarjetas de reporte. Al abrir una se ve la tabla con **Exportar CSV** (RF-17).
- **Login:** panel marino a la izquierda con el nombre del sistema y el formulario sobre blanco a la derecha (RF-01).

## Qué queda fuera de v1

- La pantalla del Alumno, que queda para la futura versión web.
- Las fotos de perfil.
- Las etapas por nombre oficial.
