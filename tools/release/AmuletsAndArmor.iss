#ifdef Rehearsal
  #define AppName "Amulets & Armor Rehearsal"
  #define AppIdValue "{{182E1992-BFE7-40EA-9398-F97E772EE1BB}"
  #define InstallFolder "AmuletsAndArmorRehearsal"
#else
  #define AppName "Amulets & Armor"
  #define AppIdValue "{{5D4C82C4-2116-4307-81A7-1CF8048C7781}"
  #define InstallFolder "AmuletsAndArmor"
#endif
#ifndef AppVersion
  #define AppVersion "0.02"
#endif

#ifndef StageDir
  #error StageDir must be supplied by BuildWindowsRelease.ps1
#endif
#ifndef OutputDir
  #error OutputDir must be supplied by BuildWindowsRelease.ps1
#endif

[Setup]
AppId={#AppIdValue}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Exiguus Entertainment
DefaultDirName={localappdata}\Programs\{#InstallFolder}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir={#OutputDir}
OutputBaseFilename=AmuletsAndArmor-Setup-v{#AppVersion}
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
Filename: "{app}\Engine\Extras\Redist\en-us\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing Visual C++ prerequisites..."; Flags: shellexec waituntilterminated; Check: NeedsVCRuntime
Filename: "{app}\UnrealAA.exe"; Description: "Launch {#AppName}"; WorkingDir: "{app}"; Flags: postinstall nowait skipifsilent

[Code]
function NeedsVCRuntime: Boolean;
var
  Installed, Major, Minor: Cardinal;
  RuntimeKey: String;
begin
  RuntimeKey := 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64';
  Result := True;
  if RegQueryDWordValue(HKLM64, RuntimeKey, 'Installed', Installed) and
     RegQueryDWordValue(HKLM64, RuntimeKey, 'Major', Major) and
     RegQueryDWordValue(HKLM64, RuntimeKey, 'Minor', Minor) then
    Result := (Installed <> 1) or (Major < 14) or ((Major = 14) and (Minor < 38));
end;
