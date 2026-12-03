Prototipo del sistema de seguimiento de Residencias Profesionales del Instituto Tecnológico de Reynosa, para una sola PC con Windows 10/11 (x64).

## Instalación

1. Instala **MySQL Server 8.4 LTS** con el instalador oficial (MSI), como servicio de Windows.
2. Corre `SistemaResidentes-Setup-v*.exe` como administrador. El asistente crea la base, el usuario `sr_app`, el administrador inicial, `C:\ProgramData\SistemaResidentes\config.ini` y la tarea de respaldo diario.
3. Entra con el usuario `admin` y la contraseña que pusiste en el asistente (también pide la de root de MySQL).

## Qué incluye

- Los 19 requerimientos funcionales: usuarios y roles, alumnos, proyectos y Banco de Proyectos, asesores, fechas y etapas, carga de documentos con SHA-256, versiones, estados e historial, evaluaciones, búsqueda global, reportes con exportación a CSV, y las pantallas de Inicio y Seguimiento.
- `sr_base` para instalar, migrar, respaldar y restaurar la base (ver `docs/manual-tecnico.md`).

## Documentación

- Manual de usuario: `docs/manual-usuario.md` (también en PDF).
- Manual técnico, para quien continúe el proyecto: `docs/manual-tecnico.md`.
