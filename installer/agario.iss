; Установщик Agario 1.0.0.
;
; Кладёт agar_client.exe, agar_server.exe и библиотеки Visual C++
; в одну папку. DLL должны лежать рядом с exe: программы ищут их
; сначала в своём каталоге, и отдельный установщик Visual C++ не нужен.
;
; Системные библиотеки Windows (OpenGL, сокеты) сюда не входят:
; они уже есть в системе.
;
; Пути к собранным exe и к каталогу CRT передаёт installer\build-installer.ps1:
;   ISCC.exe /DBinDir=... /DCrtDir=... agario.iss

#ifndef BinDir
  #error Укажите /DBinDir=каталог с agar_client.exe и agar_server.exe
#endif
#ifndef CrtDir
  #error Укажите /DCrtDir=каталог Microsoft.VC145.CRT из Visual Studio
#endif

#define AppVersion "1.0.0"

[Setup]
AppId={{A7B3E1C4-6D28-4F5A-9C10-8E2F4B7A1D63}
AppName=Agario
AppVersion={#AppVersion}
AppPublisher=Rokssii
DefaultDirName={autopf}\Agario
DefaultGroupName=Agario
; Текущий пользователь, без запроса прав администратора.
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\out\installer
OutputBaseFilename=Agario-{#AppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\agar_client.exe
VersionInfoVersion={#AppVersion}.0
VersionInfoDescription=Agario {#AppVersion}

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#BinDir}\agar_client.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BinDir}\agar_server.exe"; DestDir: "{app}"; Flags: ignoreversion
; Шесть DLL из официального каталога Redist, не из System32.
Source: "{#CrtDir}\msvcp140.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#CrtDir}\msvcp140_1.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#CrtDir}\msvcp140_2.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#CrtDir}\vcruntime140.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#CrtDir}\vcruntime140_1.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#CrtDir}\concrt140.dll"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Agario"; Filename: "{app}\agar_client.exe"
Name: "{group}\Agario Server"; Filename: "{app}\agar_server.exe"
Name: "{group}\{cm:UninstallProgram,Agario}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Agario"; Filename: "{app}\agar_client.exe"; Tasks: desktopicon

; Журналы, настройки и рекорды появляются уже после установки.
; При удалении их тоже стираем, иначе в папке останется мусор.
[UninstallDelete]
Type: files; Name: "{app}\agar_client.log"
Type: files; Name: "{app}\agar_server.log"
Type: files; Name: "{app}\agar_settings.txt"
Type: files; Name: "{app}\records.txt"
