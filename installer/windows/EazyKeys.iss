; Instalador de Eazy Keys para Windows (Inno Setup 6)
; Uso: iscc /DAppVersion=1.3.0 /DBuildDir=<ruta a EazyKeys_artefacts\Release> [/DWithAAX] EazyKeys.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\EazyKeys_artefacts\Release"
#endif

[Setup]
AppId={{6B7E2C51-4E0A-4F1B-9E57-EA2BEE7A1C01}
AppName=Eazy Keys
AppVersion={#AppVersion}
AppVerName=Eazy Keys {#AppVersion}
AppPublisher=Eazy Audio
DefaultDirName={commonpf64}\Eazy Audio\Eazy Keys
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputDir=.
OutputBaseFilename=EazyKeys-{#AppVersion}-Windows-Setup
UninstallDisplayName=Eazy Keys {#AppVersion}
CloseApplications=yes

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 (FL Studio, Cubase, Ableton, Studio One, Reaper...)"; Types: full custom
Name: "app"; Description: "Eazy Keys (programa sin DAW / standalone app)"; Types: full custom
#ifdef WithAAX
Name: "aax"; Description: "AAX (Pro Tools)"; Types: full custom
#endif

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: app

[InstallDelete]
; Quita versiones anteriores antes de copiar la nueva
Type: filesandordirs; Name: "{commoncf64}\VST3\Eazy Keys.vst3"; Components: vst3
#ifdef WithAAX
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\Eazy Keys.aaxplugin"; Components: aax
#endif

[Files]
Source: "{#BuildDir}\VST3\Eazy Keys.vst3\*"; DestDir: "{commoncf64}\VST3\Eazy Keys.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef WithAAX
Source: "{#BuildDir}\AAX\Eazy Keys.aaxplugin\*"; DestDir: "{commoncf64}\Avid\Audio\Plug-Ins\Eazy Keys.aaxplugin"; Components: aax; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
Source: "{#BuildDir}\Standalone\Eazy Keys.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\guide\pdf\EazyKeys-Guia-de-instalacion-ES.pdf"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\guide\pdf\EazyKeys-Installation-Guide-EN.pdf"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{commonprograms}\Eazy Audio\Eazy Keys"; Filename: "{app}\Eazy Keys.exe"; Components: app
Name: "{commondesktop}\Eazy Keys"; Filename: "{app}\Eazy Keys.exe"; Components: app; Tasks: desktopicon
Name: "{commonprograms}\Eazy Audio\Eazy Keys - Guia de instalacion"; Filename: "{app}\EazyKeys-Guia-de-instalacion-ES.pdf"; Languages: spanish
Name: "{commonprograms}\Eazy Audio\Eazy Keys - Installation Guide"; Filename: "{app}\EazyKeys-Installation-Guide-EN.pdf"; Languages: english

[Run]
Filename: "{app}\EazyKeys-Guia-de-instalacion-ES.pdf"; Description: "Abrir la guia de instalacion (PDF)"; Flags: postinstall shellexec skipifsilent nowait; Languages: spanish
Filename: "{app}\EazyKeys-Installation-Guide-EN.pdf"; Description: "Open the installation guide (PDF)"; Flags: postinstall shellexec skipifsilent nowait; Languages: english

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Eazy Keys.vst3"
#ifdef WithAAX
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\Eazy Keys.aaxplugin"
#endif

[Messages]
spanish.FinishedLabel=Eazy Keys se ha instalado.%n%nPlugin: abre tu DAW y vuelve a buscar plugins (en FL Studio: Options > Manage plugins > Find plugins).%nPrograma sin DAW: abre Eazy Keys desde el menu Inicio.
english.FinishedLabel=Eazy Keys has been installed.%n%nPlugin: open your DAW and rescan your plugins (FL Studio: Options > Manage plugins > Find plugins).%nStandalone app: open Eazy Keys from the Start menu.
