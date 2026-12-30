#define AppName "Kingdom Hearts Definitive Mix"
#define AppVersion "0.1.0"
#define AppExeName "kh2dm.exe"
[Setup]
AppId={{B1A2C3D4-E5F6-47A8-9012-3456789ABCDE}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=kh2dm
DefaultDirName={autopf}\Kingdom Hearts Definitive Mix
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=kh2dm-Setup
ArchitecturesInstallIn64BitMode=x64
ArchitecturesAllowed=x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\bin\{#AppExeName}
[Tasks]
Name: "desktopicon"; Description: "Create a Desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked
[Dirs]
Name: "{app}\config"
Name: "{app}\mods"
Name: "{app}\kosmetics"
Name: "{app}\logs"
[Files]
Source: "..\dist\kh2dm\bin\{#AppExeName}"; DestDir: "{app}\bin"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\bin\{#AppExeName}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\bin\{#AppExeName}"; Tasks: desktopicon
[Run]
Filename: "{app}\bin\{#AppExeName}"; Description: "Launch {#AppName}"; Flags: postinstall nowait skipifsilent
