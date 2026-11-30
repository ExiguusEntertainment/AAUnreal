#define AppName "Amulets & Armor"
#define AppVersion "0.01"

#ifndef StageDir
  #error StageDir must be supplied by BuildWindowsRelease.ps1
#endif
#ifndef OutputDir
  #error OutputDir must be supplied by BuildWindowsRelease.ps1
#endif

[Setup]
AppId={{5D4C82C4-2116-4307-81A7-1CF8048C7781}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Exiguus Entertainment
DefaultDirName={localappdata}\Programs\AmuletsAndArmor
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir={#OutputDir}
OutputBaseFilename=AmuletsAndArmor-Setup-v0.01
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#AppName} {#AppVersion}
UninstallDisplayIcon={app}\UnrealAA.exe
SetupLogging=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\UnrealAA.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\UnrealAA.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Engine\Extras\Redist\en-us\UEPrereqSetup_x64.exe"; Parameters: "/quiet"; StatusMsg: "Installing Unreal Engine prerequisites..."; Flags: waituntilterminated skipifdoesntexist
Filename: "{app}\UnrealAA.exe"; Description: "Launch {#AppName}"; WorkingDir: "{app}"; Flags: postinstall nowait skipifsilent
