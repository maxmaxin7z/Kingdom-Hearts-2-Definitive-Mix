#define AppName "Kingdom Hearts II Definitive Mix"
#define AppVersion "0.2.0"
#define AppExeName "kh2dm.exe"
[Setup]
AppId={{B1A2C3D4-E5F6-47A8-9012-3456789ABCDE}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=kh2dm
DefaultDirName={autopf}\kh2dm
DefaultGroupName=Kingdom Hearts II Definitive Mix
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=kh2dm-Setup
ArchitecturesInstallIn64BitMode=x64
ArchitecturesAllowed=x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\bin\kh2dm.exe
[Tasks]
Name: "desktopicon"; Description: "Create a Desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked
[Dirs]
Name: "{app}\bin\config"
Name: "{app}\bin\mods"
Name: "{app}\bin\kosmetics"
Name: "{app}\bin\voices_en"
Name: "{app}\bin\cache"
Name: "{app}\bin\logs"
[Files]
Source: "..\dist\kh2dm\bin\kh2dm.exe"; DestDir: "{app}\bin"; DestName: "kh2dm.exe"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\Kingdom Hearts II Definitive Mix"; Filename: "{app}\bin\kh2dm.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\Kingdom Hearts II Definitive Mix"; Filename: "{app}\bin\kh2dm.exe"; WorkingDir: "{app}"; Tasks: desktopicon
[Run]
Filename: "{app}\bin\kh2dm.exe"; Description: "Launch Kingdom Hearts II Definitive Mix"; WorkingDir: "{app}"; Flags: postinstall nowait skipifsilent
