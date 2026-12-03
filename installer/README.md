# Instalador (Inno Setup 6)

`setup.iss` genera `build\windows-release\instalador\SistemaResidentes-Setup-vX.Y.exe`.

## Antes de compilar
1. Inno Setup 6.3 o más nuevo (usa `x64compatible`), con el idioma español (viene incluido).
2. `cmake --preset windows-release` y `cmake --build --preset windows-release`: deja `sr_base.exe`
   en `build\windows-release\core\Release\` y la app en `build\windows-release\app\Release\`
   (después de `windeployqt`).
3. `installer\terceros\vc_redist.x64.exe`: el redistribuible de Visual C++ 2015-2022 x64 de
   Microsoft. No va en el repositorio (`.gitignore`).

Compilar: `iscc installer\setup.iss`.

## Qué hace en la PC
1. Revisa que MySQL Server 8.4 esté instalado (registro o `C:\Program Files\MySQL\MySQL Server 8.4`).
   Si falta, avisa y se detiene: MySQL se instala antes con su MSI oficial, como servicio, en
   `localhost:3306` (plan, "MySQL en la PC").
2. Pide la contraseña de root de MySQL y, la primera vez, la del usuario `admin` del sistema.
3. Copia la app, `sr_base.exe` y los scripts de `db\` (sin las semillas 9xx de desarrollo).
4. Primera vez: `sr_base instalar` crea la base, `sr_app` y `admin`, y escribe
   `C:\ProgramData\SistemaResidentes\config.ini`. Si `config.ini` ya existe (actualización):
   `sr_base migrar`. Las contraseñas pasan por un archivo temporal a la entrada estándar de
   `sr_base` y se borra enseguida. La salida queda en `C:\ProgramData\SistemaResidentes\instalacion.log`.
5. Escribe `C:\ProgramData\SistemaResidentes\respaldo.cmd` y la tarea programada
   "SistemaResidentes\Respaldo diario" (14:00, cuenta SYSTEM) que lo corre.
6. Al desinstalar quita la tarea, pero deja la base, los documentos y los respaldos.

## Prueba en la máquina virtual limpia (Windows 10/11)
- [ ] Sin MySQL: el instalador avisa y no instala nada.
- [ ] Con MySQL 8.4 (MSI): instala; `instalacion.log` termina con "Administrador creado."
- [ ] Los accesos directos (menú Inicio y escritorio) abren la app sin pedir DLL de Qt ni del
      redistribuible de Visual C++.
- [ ] La app entra con `admin` y la contraseña elegida; `config.ini` dice `modo=mysql`. (Necesita
      la pantalla de login; mientras no exista, abrirla con `--usuario admin --contrasena ...`.)
- [ ] A 125 % y 150 % de escala de pantalla el texto y los íconos se ven nítidos.
- [ ] `C:\ProgramData\SistemaResidentes\respaldo.cmd` con doble clic crea un respaldo en la
      carpeta elegida; la tarea aparece en el Programador de tareas.
- [ ] Restaurar ese respaldo con `sr_base restaurar` (ver `db\README.md`).
- [ ] Correr el instalador otra vez (actualización): solo pide la contraseña de root y no pierde datos.
- [ ] Desinstalar: la tarea desaparece y los datos siguen.
