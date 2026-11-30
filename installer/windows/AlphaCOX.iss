; Installer Windows di Alpha COX (Inno Setup 6)
; Compilato dalla CI con: ISCC /DMyAppVersion=x.y.z /DArtDir=<artefatti> /DOutDir=<output> AlphaCOX.iss

#define MyAppName "Alpha COX"
#define MyPublisher "Alpha Plugins"
#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif
#ifndef ArtDir
  #define ArtDir "..\..\build\AlphaCOX_artefacts\Release"
#endif
#ifndef OutDir
  #define OutDir "..\..\dist"
#endif

[Setup]
AppId={{8F2A1C3E-5B7D-4E9A-A1C0-6D3B2E4F7A90}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyPublisher}
AppPublisherURL=https://github.com/djfabiobachata/Alpha-COX
DefaultDirName={autopf}\{#MyPublisher}\{#MyAppName}
DisableProgramGroupPage=yes
DisableDirPage=yes
OutputDir={#OutDir}
OutputBaseFilename=Alpha-COX-{#MyAppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayName={#MyAppName}
CloseApplications=yes

[Languages]
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Installazione completa"
Name: "custom"; Description: "Installazione personalizzata"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Plugin VST3 (FL Studio, Ableton, Cubase, Reaper, Premiere Pro, DaVinci Resolve...)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Applicazione Standalone"; Types: full

[Files]
Source: "{#ArtDir}\VST3\Alpha COX.vst3\*"; DestDir: "{commoncf64}\VST3\Alpha COX.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3
Source: "{#ArtDir}\Standalone\Alpha COX.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: standalone

[Icons]
Name: "{autoprograms}\Alpha COX"; Filename: "{app}\Alpha COX.exe"; Components: standalone

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Alpha COX.vst3"
