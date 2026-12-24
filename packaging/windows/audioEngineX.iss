; audioEngine X - Windows installer (Inno Setup 6).
;
; Build (CI does this on every v* tag, see .github/workflows/release.yml):
;   1. cmake --install build --prefix <absolute path>\packaging\windows\stage
;      (absolute: the Qt deploy script rejects relative prefixes)
;      (installs the Designer app, engine DLLs/SDK and the deployed Qt
;      runtime into stage\bin etc.; the Qt deploy script runs here)
;   2. download vc_redist.x64.exe next to this script
;   3. ISCC packaging\windows\audioEngineX.iss /DMyAppVersion=1.0.0
;
; The Steinberg VST3 SDK (GPLv3, (c) Steinberg - LICENSE.txt inside the
; tree) is bundled at third_party\vst3sdk in the stage tree, so .vst3
; builds work out of the box. The AAX SDK cannot be redistributed (Avid
; license) - users who want .aaxplugin builds bring their own.

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif

#define MyAppName "audioEngine X"
#define MyAppExeName "audioEngineX.exe"

[Setup]
; Fixed AppId GUID - do not change after first release (used for upgrades).
AppId={{8F3A5C2E-7B41-4D9A-A6E3-2C5F8B1D4E70}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=audioEngine X
AppPublisherURL=https://www.audioenginex.com
AppSupportURL=https://www.audioenginex.com
DefaultDirName={localappdata}\Programs\audioEngine X
DefaultGroupName=audioEngine X
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=Output
OutputBaseFilename=audioEngineX-{#MyAppVersion}-windows-x64-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\bin\{#MyAppExeName}
UninstallDisplayName={#MyAppName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; Staged install tree from `cmake --install --prefix stage`.
Source: "stage\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
; Microsoft Visual C++ redistributable (Designer is built against the
; shared MSVC runtime). Downloaded by CI next to this script.
Source: "vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"; Tasks: desktopicon

[UninstallDelete]
; Runtime-created asset library folders next to the exe (empty when the
; app never generated assets there) - Inno only removes tracked files.
Type: filesandordirs; Name: "{app}\bin\UI Generation"
; Pre-rename exe (<= 1.1.14): the app is now audioEngineX.exe. Inno runs
; the old uninstaller before an upgrade, so this removes the stale exe
; on both uninstall and upgrade. Harmless when the file is absent.
Type: files; Name: "{app}\bin\ae_designer_app.exe"

[Run]
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing Microsoft Visual C++ Runtime..."; Flags: waituntilterminated
Filename: "{app}\bin\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#MyAppName}}"; Flags: nowait postinstall skipifsilent
