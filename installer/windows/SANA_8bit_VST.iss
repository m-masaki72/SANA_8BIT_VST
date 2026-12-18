; SANA 8bit VST - Windows インストーラー（Inno Setup 6.3 以降）
; CI から次のように呼ぶ（AppVersion は CMakeLists.txt の project(VERSION) から取る）:
;   iscc /DAppVersion=2.0.0 /DDistDir=<dist の絶対パス> /DOutputDir=<出力先> installer\windows\SANA_8bit_VST.iss
; DistDir には CI の Package ステップと同じ構成（VST3\, Standalone\, WAVE_FORM_SAMPLES\, LICENSE, README.md）を置く。

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef DistDir
  #define DistDir "..\..\dist"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist-installer"
#endif

#define AppName "SANA 8bit VST"
#define ProductName "SANA_8bit_VST"

[Setup]
; AppId はアップグレード・アンインストールの識別子。絶対に変えない
AppId={{08E427C5-4724-4F8A-B9D0-1FB9BED8C2A3}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=SANA
DefaultDirName={autopf}\{#ProductName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
LicenseFile={#DistDir}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename={#ProductName}-{#AppVersion}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; VST3 は Common Files に入れるため管理者権限が必要
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#ProductName}.exe

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"

[Types]
Name: "full"; Description: "{cm:FullInstall}"
Name: "custom"; Description: "{cm:CustomInstall}"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in"; Types: full custom
Name: "standalone"; Description: "Standalone application"; Types: full custom
Name: "samples"; Description: "{cm:WaveSamples}"; Types: full

[Files]
Source: "{#DistDir}\VST3\{#ProductName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#ProductName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#DistDir}\Standalone\{#ProductName}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#DistDir}\WAVE_FORM_SAMPLES\*"; DestDir: "{app}\WAVE_FORM_SAMPLES"; Components: samples; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#DistDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#DistDir}\THIRD_PARTY_NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#DistDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#ProductName}.exe"; Components: standalone
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\{#ProductName}.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Components: standalone; Flags: nowait postinstall skipifsilent

[CustomMessages]
english.FullInstall=Full installation
english.CustomInstall=Custom installation
english.WaveSamples=Waveform memory samples (.wfm)
japanese.FullInstall=すべてインストール
japanese.CustomInstall=カスタム
japanese.WaveSamples=波形メモリのサンプル（.wfm）
