# 由 pack-windows.ps1 产物生成可双击安装的 GreatReader-Setup.exe（无需 Inno Setup）
# 用法：先 pack，再运行本脚本

param(
    [string]$DistDir = ""
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if (-not $DistDir) {
    $DistDir = Join-Path $Root "dist"
}

$portableZip = Join-Path $DistDir "GreatReader-portable.zip"
$appDir = Join-Path $DistDir "GreatReader"
if (-not (Test-Path $portableZip)) {
    if (-not (Test-Path (Join-Path $appDir "GreatReader.exe"))) {
        Write-Error "请先运行 scripts\pack-windows.ps1 生成便携包"
    }
    Compress-Archive -Path $appDir -DestinationPath $portableZip -Force
}

$stage = Join-Path $DistDir "setup-stage"
if (Test-Path $stage) {
    Remove-Item $stage -Recurse -Force
}
New-Item -ItemType Directory -Path $stage | Out-Null

Copy-Item $portableZip (Join-Path $stage "GreatReader-portable.zip") -Force

$installPs1 = @'
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$zip = Join-Path $here "GreatReader-portable.zip"
$dest = Join-Path $env:LOCALAPPDATA "Programs\GreatReader"
$temp = Join-Path $env:TEMP ("GreatReaderInstall_" + [guid]::NewGuid().ToString("N"))

Write-Host "正在安装 GreatReader ..." -ForegroundColor Cyan
New-Item -ItemType Directory -Path $temp -Force | Out-Null
Expand-Archive -LiteralPath $zip -DestinationPath $temp -Force

$src = Join-Path $temp "GreatReader"
if (-not (Test-Path (Join-Path $src "GreatReader.exe"))) {
    $found = Get-ChildItem $temp -Recurse -Filter "GreatReader.exe" | Select-Object -First 1
    if (-not $found) { throw "安装包中未找到 GreatReader.exe" }
    $src = $found.Directory.FullName
}

if (Test-Path $dest) {
    Remove-Item $dest -Recurse -Force
}
New-Item -ItemType Directory -Path $dest -Force | Out-Null
Copy-Item -Path (Join-Path $src "*") -Destination $dest -Recurse -Force

$exe = Join-Path $dest "GreatReader.exe"
$shell = New-Object -ComObject WScript.Shell

$programsDir = Join-Path ([Environment]::GetFolderPath("Programs")) "GreatReader"
New-Item -ItemType Directory -Path $programsDir -Force | Out-Null
$startLnk = $shell.CreateShortcut((Join-Path $programsDir "GreatReader.lnk"))
$startLnk.TargetPath = $exe
$startLnk.WorkingDirectory = $dest
$startLnk.Description = "GreatReader"
$startLnk.Save()

$desktopLnk = $shell.CreateShortcut((Join-Path ([Environment]::GetFolderPath("Desktop")) "GreatReader.lnk"))
$desktopLnk.TargetPath = $exe
$desktopLnk.WorkingDirectory = $dest
$desktopLnk.Description = "GreatReader"
$desktopLnk.Save()

$uninstallPs1 = Join-Path $dest "Uninstall.ps1"
@"
`$ErrorActionPreference = 'Stop'
`$dest = '$dest'
`$programsDir = '$programsDir'
`$desktopLnk = Join-Path ([Environment]::GetFolderPath('Desktop')) 'GreatReader.lnk'
if (Test-Path `$desktopLnk) { Remove-Item `$desktopLnk -Force }
if (Test-Path `$programsDir) { Remove-Item `$programsDir -Recurse -Force }
Remove-Item -LiteralPath `$MyInvocation.MyCommand.Path -Force -ErrorAction SilentlyContinue
if (Test-Path `$dest) { Remove-Item `$dest -Recurse -Force }
Write-Host 'GreatReader 已卸载。'
"@ | Set-Content -Path $uninstallPs1 -Encoding UTF8

$uninstallCmd = Join-Path $dest "卸载.cmd"
@"
@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Uninstall.ps1"
pause
"@ | Set-Content -Path $uninstallCmd -Encoding ASCII

try {
    Remove-Item $temp -Recurse -Force -ErrorAction SilentlyContinue
} catch {}

Write-Host ""
Write-Host "安装完成: $dest" -ForegroundColor Green
Write-Host "已创建开始菜单与桌面快捷方式。"
Start-Process $exe
'@
Set-Content -Path (Join-Path $stage "Install.ps1") -Value $installPs1 -Encoding UTF8

$installCmd = @'
@echo off
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install.ps1"
if errorlevel 1 pause
'@
Set-Content -Path (Join-Path $stage "Install.cmd") -Value $installCmd -Encoding ASCII

$setupExe = Join-Path $DistDir "GreatReader-Setup.exe"
$sedPath = Join-Path $stage "setup.sed"

# IExpress SED
$sed = @"
[Version]
Class=IEXPRESS
SEDVersion=3
[Options]
PackagePurpose=InstallApp
ShowInstallProgramWindow=0
HideExtractAnimation=1
UseLongFileName=1
InsideCompressed=0
CAB_FixedSize=0
CAB_ResvCodeSigning=0
RebootMode=N
InstallPrompt=Install GreatReader 1.0.0?
DisplayLicense=
FinishMessage=
TargetName=$setupExe
FriendlyName=GreatReader Setup
AppLaunched=cmd /c Install.cmd
PostInstallCmd=<None>
AdminQuietInstCmd=
UserQuietInstCmd=
SourceFiles=SourceFiles
[Strings]
FILE0="GreatReader-portable.zip"
FILE1="Install.ps1"
FILE2="Install.cmd"
[SourceFiles]
SourceFiles0=$stage
[SourceFiles0]
%FILE0%=
%FILE1%=
%FILE2%=
"@
# SED needs backslashes escaped carefully - use short paths with backslashes
$sed = $sed -replace '/', '\'
Set-Content -Path $sedPath -Value $sed -Encoding ASCII

Write-Host "==> 使用 IExpress 生成安装包" -ForegroundColor Cyan
Write-Host "Target: $setupExe"

$iexpress = Join-Path $env:SystemRoot "System32\iexpress.exe"
if (-not (Test-Path $iexpress)) {
    Write-Error "找不到 iexpress.exe"
}

# /N = use SED, /Q = quiet
$p = Start-Process -FilePath $iexpress -ArgumentList "/N","/Q",$sedPath -Wait -PassThru -NoNewWindow
if ($p.ExitCode -ne 0 -and -not (Test-Path $setupExe)) {
    # 有些系统 /Q 不生效，再试一次交互外的 /N
    $p = Start-Process -FilePath $iexpress -ArgumentList "/N",$sedPath -Wait -PassThru
}

if (-not (Test-Path $setupExe)) {
    Write-Host "IExpress 未能生成 Setup.exe，改为输出手动安装包目录。" -ForegroundColor Yellow
    $manual = Join-Path $DistDir "GreatReader-Setup"
    if (Test-Path $manual) { Remove-Item $manual -Recurse -Force }
    Copy-Item $stage $manual -Recurse
    Write-Host "请解压/打开并运行: $manual\Install.cmd"
    exit 0
}

$sizeMB = [math]::Round((Get-Item $setupExe).Length / 1MB, 1)
Write-Host ""
Write-Host "完成。" -ForegroundColor Green
Write-Host "安装包: $setupExe ($sizeMB MB)"
Write-Host "双击运行即可安装到 %LOCALAPPDATA%\Programs\GreatReader"
