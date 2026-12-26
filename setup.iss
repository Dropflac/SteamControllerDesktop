#define AppName "Steam Controller Desktop"
#define AppExe "SteamControllerDesktop.exe"
#define AppVersion "0.3.1"
[Setup]
AppId={{AA823077-008B-4342-8699-1418590C78BF}
AppName={#AppName}
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
VersionInfoDescription={#AppName}
DefaultDirName={localappdata}\Programs\{#AppName}
DefaultGroupName={#AppName}
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
AppMutex=Local\PuckMouse.Desktop.01
SetupIconFile=src\icon.ico
UninstallDisplayIcon={app}\{#AppExe}
OutputDir=build
OutputBaseFilename=SteamControllerDesktop-{#AppVersion}-Setup
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
DisableProgramGroupPage=yes
DisableDirPage=yes
DisableReadyPage=yes
CloseApplications=no
RestartApplications=no
[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
[CustomMessages]
ru.AutoStart=Запускать в трее при входе в Windows
en.AutoStart=Start in the system tray when I sign in to Windows
ru.RunTray=Включить Steam Controller Desktop в трее
en.RunTray=Start Steam Controller Desktop in the system tray
[Tasks]
Name: "startup"; Description: "{cm:AutoStart}"
[Files]
Source: "build\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "README_RU.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "README_EN.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "src\SteamlessController-LICENSE.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "src\vendor\ViGEm\LICENSE.txt"; DestDir: "{app}\licenses"; DestName: "ViGEm.txt"; Flags: ignoreversion
[Icons]
Name: "{userprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; Parameters: "--show"
[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "{#AppName}"; ValueData: """{app}\{#AppExe}"" --tray"; Tasks: startup; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "{#AppName}"; Tasks: not startup; Flags: deletevalue uninsdeletevalue
[Run]
Filename: "{app}\{#AppExe}"; Parameters: "--tray"; Description: "{cm:RunTray}"; Flags: postinstall nowait skipifsilent
