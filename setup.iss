#define AppName "Steam Controller Desktop"
#define AppExe "SteamControllerDesktop.exe"
#define AppVersion "0.4.1"
#ifndef ProgramDir
  #define ProgramDir "build"
#endif
[Setup]
AppId={{AA823077-008B-4342-8699-1418590C78BF}
AppName={#AppName}
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
VersionInfoDescription={#AppName}
VersionInfoProductName={#AppName}
VersionInfoProductVersion={#AppVersion}.0
VersionInfoTextVersion={#AppVersion}
VersionInfoProductTextVersion={#AppVersion}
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
Name: "en"; MessagesFile: "compiler:Default.isl"; InfoBeforeFile: "docs\privacy-setup-en.txt"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"; InfoBeforeFile: "docs\privacy-setup-ru.txt"
[CustomMessages]
en.PrivacyTitle=Update checks
ru.PrivacyTitle=Проверка обновлений
en.PrivacyHint=Choose whether the app may contact GitHub automatically.
ru.PrivacyHint=Выберите, может ли программа автоматически обращаться к GitHub.
en.PrivacyDetail=You can change this later in Settings > Updates. You always choose whether to download and install an update.
ru.PrivacyDetail=Выбор можно изменить в разделе «Настройки → Обновления». Вы сами решаете, когда скачивать и устанавливать новую версию.
en.CheckDaily=Check GitHub daily
ru.CheckDaily=Проверять GitHub раз в день
ru.AutoStart=Запускать в трее при входе в Windows
en.AutoStart=Start in the system tray when I sign in to Windows
ru.RunTray=Включить Steam Controller Desktop в трее
en.RunTray=Start Steam Controller Desktop in the system tray
[Tasks]
Name: "startup"; Description: "{cm:AutoStart}"
[Files]
Source: "{#ProgramDir}\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "README_RU.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "README_EN.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "docs\PRIVACY.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "docs\PRIVACY.ru.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "src\SteamlessController-LICENSE.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "src\vendor\ViGEm\LICENSE.txt"; DestDir: "{app}\licenses"; DestName: "ViGEm.txt"; Flags: ignoreversion
[Icons]
Name: "{userprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; Parameters: "--show"
[Registry]
Root: HKCU; Subkey: "Software\PuckMouse"; ValueType: dword; ValueName: "DailyUpdateCheck"; ValueData: "{code:DailyCheckValue}"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "{#AppName}"; ValueData: """{app}\{#AppExe}"" --tray"; Tasks: startup; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "{#AppName}"; Tasks: not startup; Flags: deletevalue uninsdeletevalue
[Run]
Filename: "{app}\{#AppExe}"; Parameters: "--tray"; Description: "{cm:RunTray}"; Flags: postinstall nowait skipifsilent

[Code]
var
  UpdatePage: TInputOptionWizardPage;

procedure InitializeWizard;
var
  Previous: Cardinal;
begin
  UpdatePage := CreateInputOptionPage(wpInfoBefore, CustomMessage('PrivacyTitle'),
    CustomMessage('PrivacyHint'), CustomMessage('PrivacyDetail'), False, False);
  UpdatePage.Add(CustomMessage('CheckDaily'));
  if not RegQueryDWordValue(HKCU, 'Software\PuckMouse', 'DailyUpdateCheck', Previous) then
    Previous := 1;
  UpdatePage.Values[0] := Previous <> 0;
end;

function DailyCheckValue(Param: String): String;
begin
  if UpdatePage.Values[0] then
    Result := '1'
  else
    Result := '0';
end;
