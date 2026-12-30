; Hurbex installer (Inno Setup 6.3 or later, https://jrsoftware.org/isinfo.php).
; Built by scripts/make_installer.ps1, which compiles the release build first and passes:
;   /DAppVersion=<project version>   /DSourceDir=<build\release\src\app>
;
; - For the current player only, without administrator rights: Hurbex goes to
;   %LOCALAPPDATA%\Programs\Hurbex (docs/product.md, NF-CO-02).
; - French or English, chosen from Windows' language.
; - A running Hurbex is closed before the files are replaced (update over an older version).
; - Uninstalling removes the program only. The player's data (%LOCALAPPDATA%\Hurbex: library,
;   play time, notes, copies of the game saves) is kept: a reinstall finds everything again.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\build\release\src\app"
#endif

[Setup]
; Never change AppId: Windows recognises the installed Hurbex by it (updates, uninstall).
AppId={{6A0F3C2E-8B1D-4E57-9A43-2D6C1B7E5F90}
AppName=Hurbex
AppVersion={#AppVersion}
AppVerName=Hurbex {#AppVersion}
AppPublisher=Hurbex
AppPublisherURL=https://github.com/edyxem/Hurbex_Launcher
AppSupportURL=https://github.com/edyxem/Hurbex_Launcher/issues
AppUpdatesURL=https://github.com/edyxem/Hurbex_Launcher/releases
PrivilegesRequired=lowest
DefaultDirName={autopf}\Hurbex
DisableProgramGroupPage=yes
DisableDirPage=auto
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
SetupIconFile=..\src\app\hurbex.ico
UninstallDisplayIcon={app}\hurbex.exe
UninstallDisplayName=Hurbex
LicenseFile=..\LICENSE
OutputDir=..\build\installer
OutputBaseFilename=Hurbex-{#AppVersion}-setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
ShowLanguageDialog=auto

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\hurbex.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\ui\*"; DestDir: "{app}\ui"; Flags: ignoreversion recursesubdirs
Source: "{#SourceDir}\assets\*"; DestDir: "{app}\assets"; Flags: ignoreversion recursesubdirs
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[InstallDelete]
; An update replaces the screens and pictures entirely (no file left from an older version).
Type: filesandordirs; Name: "{app}\ui"
Type: filesandordirs; Name: "{app}\assets"

[Icons]
Name: "{autoprograms}\Hurbex"; Filename: "{app}\hurbex.exe"
Name: "{autodesktop}\Hurbex"; Filename: "{app}\hurbex.exe"; Tasks: desktopicon

[Registry]
; hurbex:// links (the invitation page of hurbex.games). Windows replaces %1 with the link, which any
; website can write: Hurbex reads what follows "--link" as a text to check, never as options.
; HKA: for this player only, like the rest of the installation. Removed with Hurbex.
Root: HKA; Subkey: "Software\Classes\hurbex"; ValueType: string; ValueData: "URL:Hurbex"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\hurbex"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKA; Subkey: "Software\Classes\hurbex\DefaultIcon"; ValueType: string; ValueData: "{app}\hurbex.exe,0"
Root: HKA; Subkey: "Software\Classes\hurbex\shell\open\command"; ValueType: string; ValueData: """{app}\hurbex.exe"" --link ""%1"""

[Run]
Filename: "{app}\hurbex.exe"; Description: "{cm:LaunchProgram,Hurbex}"; Flags: nowait postinstall skipifsilent
; An update started by Hurbex runs silent (/SILENT): open the new version when it is installed.
Filename: "{app}\hurbex.exe"; Flags: nowait; Check: WizardSilent
