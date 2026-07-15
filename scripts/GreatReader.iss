; GreatReader — Inno Setup 安装脚本（可选）
; 1. 先运行 scripts\pack-windows.ps1 生成 dist\GreatReader
; 2. 安装 Inno Setup: https://jrsoftware.org/isinfo.php
; 3. 用 Inno 打开本文件并编译，得到 dist\GreatReader-Setup.exe

#define MyAppName "GreatReader"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "LGreatCourage"
#define MyAppExeName "GreatReader.exe"
#define MyAppSource "..\dist\GreatReader"

[Setup]
AppId={{A8B3C1D2-E4F5-4678-9ABC-DEF012345678}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
OutputDir=..\dist
OutputBaseFilename=GreatReader-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#MyAppSource}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
