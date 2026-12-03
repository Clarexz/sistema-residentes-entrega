; Instalador del Sistema Residentes (Inno Setup 6). Ver installer/README.md.
;
; Partes:
;   - Backend y MySQL (Caleb): sr_base.exe, scripts de db/, creación de la base, config.ini,
;     respaldo diario. MySQL Server 8.4 se instala antes con el MSI oficial (plan, "MySQL en la PC");
;     este instalador solo revisa que exista.
;   - Interfaz (Said): SistemaResidentes.exe, las DLL de Qt (windeployqt), accesos directos.
;     Sus líneas están marcadas con "Interfaz (Said)".
;
; Compilar: iscc installer\setup.iss  (después de cmake --build --preset windows-release)

#ifndef AppVersion
#define AppVersion "1.0.0"
#endif
#define MySqlVersion "8.4"
#define Build "..\build\windows-release"

[Setup]
AppId={{8C1F3E52-4B8E-4C49-9E0B-5B7B1C2A9D31}
AppName=Sistema Residentes
AppVersion={#AppVersion}
AppPublisher=Instituto Tecnológico de Reynosa
DefaultDirName={autopf}\SistemaResidentes
DefaultGroupName=Sistema Residentes
DisableProgramGroupPage=yes
OutputDir={#Build}\instalador
OutputBaseFilename=SistemaResidentes-Setup-v{#AppVersion}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\SistemaResidentes.exe

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Dirs]
Name: "{commonappdata}\SistemaResidentes"
; La app corre con la cuenta del usuario y guarda ahí las copias de los documentos.
Name: "{commonappdata}\SistemaResidentes\documentos"; Permissions: users-modify

[Files]
; --- Backend (Caleb) ---
Source: "{#Build}\core\Release\sr_base.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\db\migraciones\*.sql"; DestDir: "{app}\db\migraciones"; Flags: ignoreversion
; Solo las semillas de instalación: las 9xx son de desarrollo (admin/admin2026).
Source: "..\db\semillas\0*.sql"; DestDir: "{app}\db\semillas"; Flags: ignoreversion
; Redistribuible de Visual C++ 2015-2022 x64 (installer\terceros\, no va en el repo).
Source: "terceros\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall; Check: FaltaVCRedist
; --- Interfaz (Said) ---
; La app y lo que windeployqt dejó junto a ella (DLL de Qt y plugins).
Source: "{#Build}\app\Release\*"; DestDir: "{app}"; Excludes: "*.pdb,*.ilk,*.exp,*.lib"; \
    Flags: ignoreversion recursesubdirs

[Icons]
; --- Interfaz (Said) ---
; La app busca config.ini en la carpeta de trabajo; el instalador lo escribe en la de datos.
Name: "{autoprograms}\Sistema Residentes"; Filename: "{app}\SistemaResidentes.exe"; \
    WorkingDir: "{commonappdata}\SistemaResidentes"
Name: "{autodesktop}\Sistema Residentes"; Filename: "{app}\SistemaResidentes.exe"; \
    WorkingDir: "{commonappdata}\SistemaResidentes"

[Run]
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; \
    StatusMsg: "Instalando el redistribuible de Visual C++..."; Flags: waituntilterminated; \
    Check: FaltaVCRedist
; --- Interfaz (Said) ---
Filename: "{app}\SistemaResidentes.exe"; Description: "Abrir Sistema Residentes"; \
    WorkingDir: "{commonappdata}\SistemaResidentes"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{sys}\schtasks.exe"; Parameters: "/Delete /TN ""SistemaResidentes\Respaldo diario"" /F"; \
    Flags: runhidden; RunOnceId: "BorrarTareaRespaldo"

[Code]
const
  // Una línea del script que empieza con # la toma el preprocesador como directiva.
  NuevaLinea = #13#10;
  TareaRespaldo = 'SistemaResidentes\Respaldo diario';

var
  PaginaClaves: TInputQueryWizardPage;
  PaginaRespaldos: TInputDirWizardPage;
  CarpetaMySql: String;
  Actualizacion: Boolean;

function CarpetaDatos(): String;
begin
  Result := ExpandConstant('{commonappdata}\SistemaResidentes');
end;

function RutaConfig(): String;
begin
  Result := CarpetaDatos() + '\config.ini';
end;

function RutaBitacora(): String;
begin
  Result := CarpetaDatos() + '\instalacion.log';
end;

function FaltaVCRedist(): Boolean;
var
  Instalado: Cardinal;
begin
  Result := not (RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64',
    'Installed', Instalado) and (Instalado = 1));
end;

// El MSI de MySQL registra su carpeta en el registro; si no, se busca en Program Files.
function BuscarMySql(var Carpeta: String): Boolean;
begin
  Result := RegQueryStringValue(HKLM64, 'SOFTWARE\MySQL AB\MySQL Server {#MySqlVersion}',
    'Location', Carpeta);
  if not Result then
    Carpeta := ExpandConstant('{commonpf64}\MySQL\MySQL Server {#MySqlVersion}');
  Carpeta := RemoveBackslashUnlessRoot(Carpeta);
  Result := FileExists(Carpeta + '\bin\mysqldump.exe');
end;

function InitializeSetup(): Boolean;
begin
  Result := BuscarMySql(CarpetaMySql);
  if not Result then
    MsgBox('No se encontró MySQL Server {#MySqlVersion}.' + #13#10#13#10 +
      'Instálalo primero con el instalador oficial (MSI) de MySQL, como servicio de Windows ' +
      'que arranque solo, en localhost y el puerto 3306. Anota la contraseña de root: ' +
      'este instalador la pide, y también hace falta para restaurar un respaldo.',
      mbCriticalError, MB_OK);
  // Si ya hay config.ini, la base existe: solo se aplican las migraciones nuevas.
  Actualizacion := FileExists(RutaConfig());
end;

procedure InitializeWizard();
begin
  PaginaClaves := CreateInputQueryPage(wpSelectDir, 'Contraseñas',
    'MySQL y administrador del sistema',
    'La contraseña de root de MySQL solo se usa para crear o actualizar la base; la app ' +
    'usa su propio usuario. No se guarda en ningún archivo.');
  PaginaClaves.Add('Contraseña de root de MySQL:', True);
  if not Actualizacion then begin
    PaginaClaves.Add('Contraseña para el usuario "admin" del sistema (mínimo 8 caracteres):', True);
    PaginaClaves.Add('Repite la contraseña de "admin":', True);
  end;

  PaginaRespaldos := CreateInputDirPage(PaginaClaves.ID, 'Respaldos',
    '¿Dónde se guarda el respaldo diario?',
    'Cada día a las 14:00 se respaldan la base y los documentos, y se conservan los últimos 30. ' +
    'Conviene otro disco o una USB que se quede conectada.', False, '');
  PaginaRespaldos.Add('');
  PaginaRespaldos.Values[0] := CarpetaDatos() + '\respaldos';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID = PaginaClaves.ID then begin
    if PaginaClaves.Values[0] = '' then begin
      MsgBox('Escribe la contraseña de root de MySQL.', mbError, MB_OK);
      Result := False;
    end else if not Actualizacion then begin
      if Length(PaginaClaves.Values[1]) < 8 then begin
        MsgBox('La contraseña de "admin" debe tener al menos 8 caracteres.', mbError, MB_OK);
        Result := False;
      end else if PaginaClaves.Values[1] <> PaginaClaves.Values[2] then begin
        MsgBox('Las dos contraseñas de "admin" no coinciden.', mbError, MB_OK);
        Result := False;
      end;
    end;
  end;
end;

function Comillas(const S: String): String;
begin
  Result := '"' + S + '"';
end;

// Corre sr_base. Las contraseñas van por la entrada estándar desde un archivo temporal
// (sr_base las lee en orden), para que no aparezcan en la línea de comandos.
function CorrerSrBase(const Argumentos: String; const Claves: TArrayOfString): Boolean;
var
  Secretos: String;
  Codigo: Integer;
begin
  Secretos := ExpandConstant('{tmp}\sr_claves.txt');
  SaveStringsToUTF8File(Secretos, Claves, False);
  Result := Exec(ExpandConstant('{cmd}'),
    '/S /C "' + Comillas(ExpandConstant('{app}\sr_base.exe')) + ' ' + Argumentos +
    ' < ' + Comillas(Secretos) + ' >> ' + Comillas(RutaBitacora()) + ' 2>&1"',
    '', SW_HIDE, ewWaitUntilTerminated, Codigo) and (Codigo = 0);
  DeleteFile(Secretos);
end;

function PrepararBase(): Boolean;
var
  Claves: TArrayOfString;
  Db: String;
begin
  Db := Comillas(ExpandConstant('{app}\db'));
  if Actualizacion then begin
    SetArrayLength(Claves, 1);
    Claves[0] := PaginaClaves.Values[0];
    Result := CorrerSrBase('migrar --db ' + Db, Claves);
  end else begin
    SetArrayLength(Claves, 2);
    Claves[0] := PaginaClaves.Values[0];
    Claves[1] := PaginaClaves.Values[1];
    Result := CorrerSrBase('instalar --db ' + Db + ' --config ' + Comillas(RutaConfig()) +
      ' --documentos ' + Comillas(CarpetaDatos() + '\documentos') + ' --admin admin', Claves);
  end;
end;

// La tarea corre un .cmd con el comando completo: /TR de schtasks no admite más de 261
// caracteres, y así el técnico también puede respaldar a mano con doble clic.
function ProgramarRespaldo(): Boolean;
var
  Script: String;
  Codigo: Integer;
begin
  ForceDirectories(PaginaRespaldos.Values[0]);
  Script := CarpetaDatos() + '\respaldo.cmd';
  Result := SaveStringToFile(Script,
    '@echo off' + #13#10 +
    'rem Generado por el instalador del Sistema Residentes. Ver db\README.md.' + #13#10 +
    Comillas(ExpandConstant('{app}\sr_base.exe')) + ' respaldar --config ' +
    Comillas(RutaConfig()) + ' --destino ' + Comillas(PaginaRespaldos.Values[0]) +
    ' --mysqldump ' + Comillas(CarpetaMySql + '\bin\mysqldump.exe') + ' >> ' +
    Comillas(PaginaRespaldos.Values[0] + '\respaldos.log') + ' 2>&1' + #13#10, False);
  if Result then
    Result := Exec(ExpandConstant('{sys}\schtasks.exe'),
      '/Create /F /TN ' + Comillas(TareaRespaldo) + ' /SC DAILY /ST 14:00 /RU SYSTEM /RL HIGHEST' +
      ' /TR ' + Comillas(Script), '', SW_HIDE, ewWaitUntilTerminated, Codigo) and (Codigo = 0);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then begin
    WizardForm.StatusLabel.Caption := 'Preparando la base de datos...';
    if not PrepararBase() then
      MsgBox('No se pudo preparar la base de datos. Revisa que el servicio de MySQL esté ' +
        'corriendo y que la contraseña de root sea correcta, y vuelve a correr el instalador.' +
        NuevaLinea + NuevaLinea + 'Detalle: ' + RutaBitacora(), mbError, MB_OK)
    else if not ProgramarRespaldo() then
      MsgBox('La base quedó lista, pero no se pudo programar el respaldo diario. ' +
        'Ver db\README.md para programarlo a mano.', mbError, MB_OK);
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    MsgBox('Se quitó la aplicación. La base de datos, los documentos y los respaldos no se ' +
      'borraron: siguen en MySQL y en ' + CarpetaDatos() + '.', mbInformation, MB_OK);
end;
