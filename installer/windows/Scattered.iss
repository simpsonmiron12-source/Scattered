; Scattered by OCR Audio - Windows installer (Inno Setup 6)
;
; Build:  iscc /DAppVersion=0.5.0 /DSourceDir=..\..\dist\Windows installer\windows\Scattered.iss
; (the builder's "Build Windows installer" button and the cloud build do this for you)
;
; SourceDir must contain:  Scattered.vst3\   and   Scattered.exe

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist\Windows"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist\Installers"
#endif

[Setup]
; Never change this AppId: Windows uses it to recognise upgrades of the same product.
AppId={{DF0A06B1-3B5D-4087-8E8A-324AA01E238B}
AppName=Scattered
AppVersion={#AppVersion}
AppVerName=Scattered {#AppVersion}
AppPublisher=OCR Audio
AppCopyright=Copyright (C) OCR Audio
VersionInfoVersion={#AppVersion}
VersionInfoCompany=OCR Audio
VersionInfoDescription=Scattered installer
DefaultDirName={autopf}\OCR Audio\Scattered
DefaultGroupName=OCR Audio\Scattered
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=Scattered-{#AppVersion}-Windows-Setup
SetupIconFile=scattered.ico
UninstallDisplayIcon={app}\Scattered.exe
UninstallDisplayName=Scattered by OCR Audio
WizardStyle=modern
WizardImageFile=wizard_large.bmp,wizard_large_2x.bmp
WizardSmallImageFile=wizard_small.bmp,wizard_small_2x.bmp
Compression=lzma2/max
SolidCompression=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
CloseApplications=yes

[Messages]
WelcomeLabel1=Welcome to Scattered by OCR Audio
WelcomeLabel2=This will install Scattered {#AppVersion} on your computer.%n%nThe VST3 plugin goes into the standard VST3 folder, so FL Studio, Ableton Live, Cubase, Studio One, Reaper and Bitwig find it automatically.%n%nPlease close your DAW before continuing.

[Types]
Name: "full";   Description: "Full installation (recommended)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plugin  (C:\Program Files\Common Files\VST3)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app (use Scattered without a DAW)";       Types: full

[Files]
Source: "{#SourceDir}\Scattered.vst3\*"; DestDir: "{commoncf64}\VST3\Scattered.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\Scattered.exe";    DestDir: "{app}";                          Components: standalone; Flags: ignoreversion
Source: "..\..\docs\manual\Scattered-Manual.html"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Scattered";           Filename: "{app}\Scattered.exe"; Components: standalone
Name: "{group}\Scattered Manual";    Filename: "{app}\Scattered-Manual.html"
Name: "{group}\Uninstall Scattered"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\Scattered.exe"; Description: "Open the Scattered standalone app now"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Scattered.vst3"
