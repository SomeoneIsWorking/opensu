; The per-user Painted Wall installer, packed by tools/package/windows: no administrator, installed under
; %LOCALAPPDATA%\Programs\Painted Wall with a Start menu entry. ISCC gets AppVersion, StageDir (the
; `cmake --install` prefix: bin, lib, share), OutputDir, OutputName and LicenseFile with /D.

[Setup]
AppId={{C6B13793-159A-4E33-ACE5-8DE57C7A7351}
AppName=Painted Wall
AppVersion={#AppVersion}
AppVerName=Painted Wall {#AppVersion}
AppPublisher=Painted Wall
AppPublisherURL=https://github.com/SomeoneIsWorking/painted-wall
AppSupportURL=https://github.com/SomeoneIsWorking/painted-wall/issues
DefaultDirName={autopf}\Painted Wall
DefaultGroupName=Painted Wall
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
LicenseFile={#LicenseFile}
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\bin\paintedwall.exe
UninstallDisplayName=Painted Wall

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Painted Wall"; Filename: "{app}\bin\paintedwall.exe"; WorkingDir: "{app}\bin"
Name: "{group}\Uninstall Painted Wall"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Painted Wall"; Filename: "{app}\bin\paintedwall.exe"; WorkingDir: "{app}\bin"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\paintedwall.exe"; Description: "{cm:LaunchProgram,Painted Wall}"; Flags: nowait postinstall skipifsilent
