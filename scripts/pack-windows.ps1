# GreatReader Windows 打包脚本
# 用法（在仓库根目录）:
#   powershell -ExecutionPolicy Bypass -File .\scripts\pack-windows.ps1
# 可选参数:
#   -BuildDir   指定已编译的 Release 目录（默认自动找 / 用 Qt Creator Release 目录名）
#   -QtBinDir   windeployqt 所在目录

param(
    [string]$BuildDir = "",
    [string]$QtBinDir = "D:\major\qt\6.11.0\mingw_64\bin",
    [string]$OutDir = ""
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if (-not $OutDir) {
    $OutDir = Join-Path $Root "dist\GreatReader"
}

function Find-ReleaseBuildDir {
    $candidates = @(
        (Join-Path $Root "build\Desktop_Qt_6_11_0_MinGW_64_bit-Release"),
        (Join-Path $Root "build\Release"),
        (Join-Path $Root "out\build\release")
    )
    foreach ($c in $candidates) {
        $exe = Join-Path $c "GreatReader.exe"
        if (Test-Path $exe) { return $c }
    }
    return ""
}

Write-Host "==> GreatReader pack" -ForegroundColor Cyan

if (-not $BuildDir) {
    $BuildDir = Find-ReleaseBuildDir
}
if (-not $BuildDir -or -not (Test-Path (Join-Path $BuildDir "GreatReader.exe"))) {
    Write-Host @"

未找到 Release 版 GreatReader.exe。
请先在 Qt Creator 中选择 Release 套件并构建，或手动指定:

  .\scripts\pack-windows.ps1 -BuildDir "你的Release构建目录"

"@ -ForegroundColor Yellow
    exit 1
}

$windeployqt = Join-Path $QtBinDir "windeployqt.exe"
if (-not (Test-Path $windeployqt)) {
    Write-Error "找不到 windeployqt: $windeployqt  （用 -QtBinDir 指定 Qt bin 目录）"
}

Write-Host "BuildDir : $BuildDir"
Write-Host "OutDir   : $OutDir"
Write-Host "Qt       : $QtBinDir"

if (Test-Path $OutDir) {
    Remove-Item $OutDir -Recurse -Force
}
New-Item -ItemType Directory -Path $OutDir | Out-Null

Write-Host "==> 复制可执行文件与资源" -ForegroundColor Cyan
Copy-Item (Join-Path $BuildDir "GreatReader.exe") $OutDir
foreach ($name in @("covers", "logo", "resources")) {
    $src = Join-Path $BuildDir $name
    if (Test-Path $src) {
        Copy-Item $src $OutDir -Recurse -Force
    }
}
# 翻译 qm（若存在）
Get-ChildItem $BuildDir -Filter "*.qm" -ErrorAction SilentlyContinue | ForEach-Object {
    Copy-Item $_.FullName $OutDir
}

Write-Host "==> windeployqt 收集 Qt 依赖" -ForegroundColor Cyan
& $windeployqt --release --compiler-runtime --no-translations "$OutDir\GreatReader.exe"
if ($LASTEXITCODE -ne 0) {
    # 部分环境 --no-translations 可用，失败则重试宽松参数
    & $windeployqt --release --compiler-runtime "$OutDir\GreatReader.exe"
    if ($LASTEXITCODE -ne 0) {
        Write-Error "windeployqt 失败，退出码 $LASTEXITCODE"
    }
}

$zipPath = Join-Path $Root "dist\GreatReader-portable.zip"
if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
Write-Host "==> 压缩便携包: $zipPath" -ForegroundColor Cyan
Compress-Archive -Path $OutDir -DestinationPath $zipPath -Force

Write-Host ""
Write-Host "完成。" -ForegroundColor Green
Write-Host "便携目录: $OutDir"
Write-Host "压缩包  : $zipPath"
Write-Host ""
Write-Host "若要做 .exe 安装程序，可把 dist\GreatReader 目录丢进 Inno Setup / NSIS。"
Write-Host "建议安装目录含 Start Menu 快捷方式，并写入卸载信息。"
