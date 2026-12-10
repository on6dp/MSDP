; MSDP installer (Inno Setup 6). Built by .github/workflows/windows.yml:
;   ISCC /DAppVer=2.76.8 /DSrcDir=MSDP-2.76.8-windows-x64 msdp.iss
; Installed per user, with no administrator rights, in a folder the program can
; write to: MSDP, as MSHV, keeps its settings and logs beside MSDP.exe.
#ifndef AppVer
  #define AppVer "0.0.0"
#endif
#ifndef SrcDir
  #define SrcDir "stage"
#endif

[Setup]
AppId={{B7C6A1F4-52E3-4C1B-8E57-2D9A60F3C8D1}
AppName=MSDP
AppVersion={#AppVer}
AppPublisher=ON6DP
AppPublisherURL=https://github.com/on6dp/MSDP
DefaultDirName={localappdata}\Programs\MSDP
DefaultGroupName=MSDP
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir=.
OutputBaseFilename=MSDP-{#AppVer}-windows-x64-setup
SetupIconFile=src\pic\ms_ico.ico
UninstallDisplayIcon={app}\MSDP.exe
LicenseFile=COPYING.txt
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "dutch"; MessagesFile: "compiler:Languages\Dutch.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; settings, logs and databases are the user's once installed: an update keeps them
Source: "{#SrcDir}\settings\*"; DestDir: "{app}\settings"; Flags: recursesubdirs createallsubdirs onlyifdoesntexist uninsneveruninstall
Source: "{#SrcDir}\log\*"; DestDir: "{app}\log"; Flags: recursesubdirs createallsubdirs onlyifdoesntexist uninsneveruninstall skipifsourcedoesntexist
Source: "{#SrcDir}\*"; DestDir: "{app}"; Excludes: "\settings\*,\log\*"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\MSDP"; Filename: "{app}\MSDP.exe"; WorkingDir: "{app}"
Name: "{group}\{cm:UninstallProgram,MSDP}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\MSDP"; Filename: "{app}\MSDP.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\MSDP.exe"; Description: "{cm:LaunchProgram,MSDP}"; Flags: nowait postinstall skipifsilent
