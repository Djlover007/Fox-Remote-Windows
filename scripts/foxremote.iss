; Fox Remote fuer Windows: Installer (Inno Setup) – Design by Mr.Fox
; Installiert ohne Admin-Rechte fuer den aktuellen Benutzer, damit Updates aus der App heraus klappen.

#define MyAppName "Fox Remote"
#define MyAppPublisher "Mr.Fox"
#define MyAppURL "https://github.com/Djlover007/Fox-Remote-Windows"
#define MyAppExeName "FoxRemote.exe"
#define MyAppPath "..\FoxRemote"
#define MyAppVersion() \
  GetVersionComponents(MyAppPath + "\" + MyAppExeName, Local[0], Local[1], Local[2], Local[3]), \
  Str(Local[0]) + "." + Str(Local[1])

[Setup]
AppId={{5F631BBB-4C9D-48FB-A5C8-7B72D817842D}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}/releases
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
LicenseFile=..\LICENSES\AGPL-3.0-only-OpenSSL.txt
OutputBaseFilename=FoxRemote-Setup
OutputDir=..
SetupIconFile=..\gui\foxremote.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ShowLanguageDialog=no
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#MyAppPath}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
; Schaltet auf OpenGL um, falls Vulkan ein schwarzes Fenster zeigt oder abstuerzt
Name: "{group}\{#MyAppName} (OpenGL)"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--opengl"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
; Nach einem Update aus der App (leise Installation) Fox Remote gleich wieder starten
Filename: "{app}\{#MyAppExeName}"; Flags: nowait; Check: WizardSilent
