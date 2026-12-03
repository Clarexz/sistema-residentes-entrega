# Manual de usuario: Sistema Residentes

Guía para la Coordinación de Residencias del Instituto Tecnológico de Reynosa. Está escrita para quien usa el sistema todos los días, no para quien lo instala. Si buscas temas técnicos (base de datos, respaldos, configuración), ve al [manual técnico](manual-tecnico.md).

## 1. Para qué sirve el sistema

Sistema Residentes junta en una sola ventana el seguimiento de las Residencias Profesionales: quién está haciendo su residencia, con qué proyecto y con qué asesores, qué documentos ha entregado, cuáles faltan por revisar y qué calificaciones están capturadas. Te dice qué hacer primero y guarda el historial de cada documento.

### Quién lo usa y qué ve cada quien

| Rol | Qué puede hacer |
| --- | --- |
| **Coordinación de residencias** | Ve todo. Revisa documentos (aprobar, pedir correcciones), sube los documentos que le entregan los alumnos, registra estudiantes, proyectos, asesores y fechas, asigna residentes y saca reportes. No captura calificaciones. |
| **Asesor interno / Asesor externo** | Ve solo a sus residentes. Consulta estudiantes, proyectos, asesores y documentos, y captura sus calificaciones. No registra ni edita catálogos, no sube documentos y no ve Reportes. |
| **Administrador** | Hace todo lo anterior y, además, administra los usuarios (pantalla Usuarios). |

En esta versión los alumnos no usan la computadora: la Coordinación sube los documentos que ellos entregan.

Cada persona ve en el menú solo lo que le toca. Si no ves una pantalla, tu rol no la usa.

La ventana se puede maximizar y funciona también en pantallas de 768 píxeles de alto. Si el menú lateral no cabe completo, se desplaza hacia abajo con la rueda del ratón.

## 2. Instalar y abrir

La instalación la hace una sola vez la persona de soporte con el instalador `SistemaResidentes-Setup`. Los pasos están en [`installer/README.md`](../installer/README.md).

Después de instalar, abre el sistema desde el menú Inicio de Windows (busca **Residencias ITR**) o desde el acceso directo del escritorio.

## 3. Iniciar y cerrar sesión

![Pantalla de inicio de sesión con los campos Usuario y Contraseña y el botón Entrar](img/login.png)

1. En **Inicia sesión**, escribe tu **Usuario** y tu **Contraseña** (el texto de apoyo dice "Entra con tu usuario y contraseña del sistema.").
2. Pulsa **Entrar**. El botón se activa cuando llenas los dos campos.
3. Si la contraseña es incorrecta, aparece un mensaje en rojo. Se conserva tu usuario y se borra la contraseña para que la escribas de nuevo.
4. Si te equivocas 5 veces seguidas, la cuenta se bloquea. Pídele al administrador que use **Restablecer contraseña** en Usuarios: eso también la desbloquea.
5. Si el sistema usa datos de ejemplo, arriba verás el aviso ámbar "Modo de demostración: los cambios no se guardan." y abajo la lista "Usuarios de prueba".

**Cerrar sesión:** en la tarjeta de perfil del menú lateral (tu nombre y rol) está el botón con ícono de salida. Te regresa a la pantalla de inicio de sesión.

**Cambiar contraseña:** en la misma tarjeta de perfil, junto a cerrar sesión, está el botón de llave (**Cambiar contraseña**). Te pide tu contraseña actual, la nueva y su confirmación. Si olvidaste la tuya, el administrador puede asignarte otra con **Restablecer contraseña**.

## 4. Recorrido por la ventana

![Ventana principal con el menú lateral a la izquierda](img/inicio-coordinacion.png)

- **Menú lateral (izquierda).** Arriba va la tarjeta de perfil con tu nombre y rol, y los botones para cambiar contraseña y cerrar sesión. Después, los módulos en tres grupos: **Trabajo diario** (Inicio, Seguimiento y Fechas), **Catálogos** (Estudiantes, Banco de proyectos, Asesores y Reportes) y **Administración** (Usuarios, solo para el administrador). Junto a Seguimiento aparece un número: son los residentes que esperan algo de ti.
- **Búsqueda global.** En el encabezado de cada pantalla hay un cuadro de búsqueda. Pulsa `Ctrl+K` desde cualquier lugar para escribir en él. Busca alumnos, proyectos y documentos y te lleva al resultado.
- **Formatos oficiales.** Abajo del menú está la tarjeta **¿Necesitas un formato?**. El botón **Abrir formatos en OpenKM** muestra una lista (F24, F37 y demás) y abre el formato que elijas en tu navegador.

## 5. Las pantallas

Los formularios de alta y de edición (estudiantes, proyectos, asesores, fechas y usuarios) se abren en un panel que entra por la derecha. Se cierra con **Cancelar**, con la X, con la tecla Esc o haciendo clic fuera del panel.

![Panel lateral abierto para registrar un estudiante, con el resto de la pantalla atenuada](img/formulario.png)

Cada campo tiene su nombre arriba y, si es opcional, lo dice. Los obligatorios se validan al guardar. Con Enter envías el formulario. Los botones de abajo son **Cancelar** y el de guardar (**Registrar**, **Agregar**, **Asignar** o **Guardar cambios**, según el caso).

### Inicio

![Inicio de la Coordinación con tarjetas, avance por mes, documentos por revisar y próximas fechas](img/inicio-coordinacion.png)

Es lo primero que ves. El saludo resume tu día: cuántos documentos esperan revisión y cuántas evaluaciones cierran esta semana.

- **Cuatro tarjetas:** documentos por revisar, residentes atrasados, evaluaciones que cierran en 7 días o menos y residentes activos este periodo. Cada una tiene un enlace (**Revisar**, **Ver quiénes**, **Ver lista**, **Ver todos**) que te lleva a Seguimiento ya filtrado.
- **¿Cómo van las entregas este periodo?** Una barra por mes. Verde: al corriente. Naranja: esperan tu revisión. Rojo: atrasados. A la derecha ves las iniciales de quienes van atrasados. Pulsa un mes para ver a sus residentes.
- **Revisa primero estos documentos:** la cola, con los que llevan más tiempo esperando arriba. El botón **Revisar** abre el expediente.
- **Próximas fechas:** el calendario cercano. La más próxima va resaltada.

El Asesor ve la misma pantalla con sus residentes y con tarjetas sobre las calificaciones que le faltan capturar.

### Seguimiento

![Seguimiento: lista de residentes y expediente con Tu siguiente paso](img/seguimiento.png)

Aquí se hace el trabajo diario.

- **Pestañas:** Todos, Por revisar, Con correcciones, Sin entregar y Terminado, cada una con su número. Hay selectores de **Carrera** y de **Asesor**, y un buscador por nombre o número de control.
- **Lista de residentes (izquierda, azul oscuro).** Cada uno muestra su nombre, número de control y lo que se espera de él ("F37, espera hace 81 días"). Pulsa uno para abrir su expediente.
- **Expediente (arriba a la derecha).** Nombre, número de control, carrera, proyecto, empresa, asesores y una barra de etapas (Asignación, Anteproyecto, Desarrollo, Final y Cierre).
- **Tu siguiente paso.** El bloque azul te dice qué te toca con ese residente y trae los botones para hacerlo:
  - **Abrir archivo:** abre el documento entregado. Si eres asesor, abre el archivo que subió la coordinación.
  - **Aprobar** (con el nombre del formato, por ejemplo **Aprobar SOL**): marca el documento como completado.
  - **Pedir correcciones:** te pide escribir qué debe cambiar y regresa el documento al alumno.
  - **Subir nueva versión:** cuando el alumno corrige y te entrega otra vez.
  - **Capturar calificación:** para el asesor, cuando cierra una evaluación. Su paso dice "Revisa el <formato> que subió la coordinación y captura la evaluación" y trae **Abrir archivo** y **Capturar calificación**.
  - Si no hay nada pendiente, dice "Todo al día".
- **Calificaciones.** Tres tarjetas, una por evaluación. Muestran la nota, "Sin calificar" o "Falta calificar", y cuándo cierra. Las que cierran pronto llevan borde naranja.
- **Documentos de <nombre>.** Cada formato entregado con su estado y de quién es el turno ("Te toca revisarlo", "Ana debe corregirlo", "Nada pendiente"). Todos tienen un botón **Abrir** para ver el archivo. El botón **Subir documento** sirve para cargar cualquier formato.
- **Historial.** Pulsa un documento y abajo verás cada versión, con las observaciones que se pidieron. Cada versión tiene su botón **Abrir**, así puedes ver también las anteriores.

![Seguimiento: calificaciones, lista de documentos con su estado e historial de versiones](img/seguimiento-documentos.png)

![Seguimiento visto por una asesora: Capturar calificación](img/seguimiento-asesor.png)

La asesora ve solo a sus residentes y, en vez de aprobar, su siguiente paso es **Capturar calificación**.

![Seguimiento visto por una asesora: lista de documentos con el botón Abrir en cada uno](img/seguimiento-asesor-documentos.png)

**Cómo se reparte el trabajo con los documentos.** Primero la coordinación sube el archivo que entregó el alumno. Después el asesor lo abre (con **Abrir archivo** o con **Abrir** en la lista de documentos) y captura la calificación. El asesor no sube ni aprueba documentos.

### Estudiantes

![Lista de estudiantes con filtros por carrera](img/estudiantes.png)

Lista de los alumnos registrados. Filtra por carrera, o escribe en **Filtrar esta lista**. Cada fila muestra número de control, carrera, correo, teléfono y una etiqueta **Con residencia** o **Sin residencia**.

- **Registrar estudiante** abre un panel que entra por la derecha (número de control, nombre completo, carrera, correo y teléfono).
- **Editar** corrige sus datos. El número de control no se puede cambiar.
- **Ver expediente** te lleva a su seguimiento.

### Banco de proyectos

![Banco de proyectos con propuestas libres](img/banco.png)

Propuestas de las empresas (formato F31) y proyectos en curso. Usa **Propuestas libres** o **Todos los proyectos**.

- **Registrar proyecto:** clave, título, empresa, objetivo, carrera requerida y asesor interno sugerido.
- **Ver detalle:** abre el proyecto y permite corregirlo.
- **Asignar residente:** elige un estudiante de la carrera del proyecto que aún no tenga residencia ese periodo, y sus asesores interno y externo. Al asignar, el proyecto deja de estar libre.

### Asesores

![Asesores internos y externos con su carga de residentes](img/asesores.png)

Docentes del Tecnológico (internos) y asesores de las empresas (externos), con cuántos residentes llevan este periodo y si tienen cuenta para calificar. Filtra por **Todos**, **Internos** o **Externos**. **Registrar asesor** y **Editar** piden nombre, tipo, departamento o empresa, correo y teléfono. El administrador también puede ligar la cuenta con la que el asesor califica.

![Panel lateral para registrar un asesor](img/formulario-asesor.png)

### Fechas

![Calendario del periodo con fechas de entrega y evaluaciones](img/fechas.png)

El calendario del periodo, agrupado por mes. **Próximas** muestra lo que viene; **Todo el periodo** incluye lo que ya pasó. Cada fecha tiene una etiqueta: Próxima, Esta semana o Pasó. **Agregar fecha** y **Editar** piden qué pasa ese día, la fecha, el tipo (Entrega, Evaluación o Actividad) y, si aplica, de qué formato es la fecha límite o de qué evaluación es el cierre. El sistema usa esas fechas para marcar a alguien como atrasado.

### Reportes

![Reportes con la tabla de avance y el botón Exportar CSV](img/reportes.png)

Solo Coordinación y Administrador. Elige una de las cuatro tarjetas: **Avance de residentes**, **Documentos entregados**, **Estudiantes** o **Proyectos**. La tabla aparece abajo, con los datos del periodo vigente. Pulsa **Exportar CSV** para guardarla como archivo que Excel abre.

### Usuarios

![Usuarios del sistema con sus roles](img/usuarios.png)

Solo el administrador. Lista quién puede entrar, con su rol y si está activo.

- **Crear usuario:** nombre de usuario, nombre completo, rol y contraseña inicial. Pídele a la persona que la cambie al entrar, con el botón **Cambiar contraseña** (apartado 3).
- **Editar:** cambia nombre y rol.
- **Restablecer contraseña:** asigna una nueva y desbloquea la cuenta.
- **Desactivar:** la persona ya no puede entrar. Se ve en la pestaña **Desactivados**.

## 6. Tareas comunes paso a paso

### Revisar un documento entregado

1. En **Inicio**, pulsa **Revisar** en el primer documento de la cola (o abre **Seguimiento** y la pestaña **Por revisar**).
2. Elige al residente en la lista.
3. En **Tu siguiente paso**, pulsa **Abrir archivo** y revisa el documento.
4. Si está correcto, pulsa **Aprobar** (con el nombre del formato). Verás "Documento aprobado."

### Pedir correcciones

1. Abre el documento como en la tarea anterior.
2. Pulsa **Pedir correcciones**.
3. En **¿Qué debe cambiar?** escribe con claridad lo que falta. Es obligatorio y se mostrará tal cual en el historial.
4. Confirma. El documento queda en **Con correcciones**.

### Subir la nueva versión

1. Cuando el alumno te entregue el documento corregido, abre su expediente en **Seguimiento**.
2. En **Tu siguiente paso** pulsa **Subir nueva versión**. (También sirve **Subir documento** en la tarjeta Documentos, eligiendo el formato.)
3. Elige el archivo (PDF, Word o Excel).
4. Verás "Se subió la versión 2…". El documento vuelve a quedar por revisar. Las versiones anteriores se conservan en el historial.

### Registrar un estudiante y asignarle proyecto

1. Ve a **Estudiantes** y pulsa **Registrar estudiante**.
2. Llena número de control, nombre completo y carrera (correo y teléfono son opcionales). Pulsa **Registrar**.
3. Ve a **Banco de proyectos** y busca la propuesta en **Propuestas libres**. Si no existe, pulsa **Registrar proyecto**.
4. Pulsa **Asignar residente**, elige al estudiante y sus asesores, y pulsa **Asignar**.
5. Revisa en **Seguimiento** que ya aparezca su expediente.

Si el alumno no aparece en la lista, revisa que su carrera sea la que pide el proyecto y que no tenga ya una residencia en ese periodo.

### Capturar una calificación (asesor)

1. Entra con tu cuenta de asesor y abre **Seguimiento**.
2. Elige al residente. **Tu siguiente paso** dice "Revisa el <formato> que subió la coordinación y captura la evaluación" (la coordinación ya subió el archivo).
3. Pulsa **Abrir archivo** para revisar el documento y luego **Capturar calificación**.
4. Escribe la calificación de 0 a 100 y, si quieres, las observaciones.
5. Pulsa **Guardar calificación**. Verás "Calificación guardada."

También puedes capturarla desde la tarjeta de la evaluación correspondiente. Solo puedes calificar a tus residentes.

### Sacar el reporte de avance

1. Ve a **Reportes** y pulsa **Avance de residentes**.
2. Revisa la tabla: etapa, documentos completados, evaluaciones y promedio de cada residente.
3. Pulsa **Exportar CSV** y elige dónde guardarlo (por omisión, tu carpeta Documentos).
4. Abre el archivo con doble clic. Se abre en Excel.

## 7. Preguntas frecuentes

**Mi cuenta está bloqueada.** Se bloquea tras 5 contraseñas incorrectas. Pide al administrador que use **Restablecer contraseña** en Usuarios.

**No abre el archivo.** El sistema comprueba que el documento no haya cambiado desde que se subió. Si lo movieron, lo borraron o lo modificaron fuera del sistema, no lo abre y te avisa. Pídele al alumno el documento y súbelo de nuevo. Los documentos de ejemplo del modo de demostración no tienen archivo real.

**El reporte sale con acentos raros en Excel.** Abre el CSV con doble clic en vez de importarlo desde Excel. El sistema ya prepara el archivo para que Excel lea bien los acentos.

**No puedo guardar el reporte.** Si ya lo tienes abierto en Excel, ciérralo y vuelve a exportar.

**Veo el aviso "Modo de demostración".** Estás con datos de ejemplo que no se guardan. Avisa a quien instaló el sistema para que lo conecte a la base real.

**No veo una pantalla o un botón.** Tu rol no tiene ese permiso (ver la tabla del apartado 1).

**No aparecen Aprobar ni Pedir correcciones.** Solo salen cuando hay un documento esperando revisión y tu rol puede revisar.

## 8. Respaldo

La base de datos y los documentos se respaldan solos todos los días a las 14:00. Cómo restaurar un respaldo o cambiar dónde se guarda está en el [manual técnico](manual-tecnico.md).
