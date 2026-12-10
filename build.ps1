<#
  RainMem 构建脚本
  用法：.\build.ps1               Release 构建 -> dist\RainMem.exe
        .\build.ps1 -Config Debug
        .\build.ps1 -Clean -Run
#>
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Config = 'Release',
    [switch]$Clean,
    [switch]$Run
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw '没找到 vswhere.exe，请安装 VS 2022 Build Tools。' }
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) { throw '没找到带 x64 MSVC 工具集的 Visual Studio。' }
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
Write-Host "MSVC: $vsPath" -ForegroundColor Cyan

$envDump = cmd /s /c "`"$vcvars`" >nul 2>&1 && set"
foreach ($line in $envDump) {
    if ($line -match '^([^=]+)=(.*)$') {
        [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
    }
}
[Environment]::SetEnvironmentVariable('VSLANG', '1033', 'Process')

$buildDir = Join-Path $root "build\$Config"
if ($Clean -and (Test-Path $buildDir)) { Remove-Item -Recurse -Force $buildDir }

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'cmake 不在 PATH 里，请在 VS 环境里运行（需要 C++ CMake 工具组件）。'
}

cmake -S $root -B $buildDir -G Ninja "-DCMAKE_BUILD_TYPE=$Config"
if ($LASTEXITCODE -ne 0) { throw 'CMake configure 失败。' }

cmake --build $buildDir
if ($LASTEXITCODE -ne 0) { throw '编译失败。' }

$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item (Join-Path $buildDir 'RainMem.exe') $dist -Force
$size = [math]::Round((Get-Item (Join-Path $dist 'RainMem.exe')).Length / 1KB)
Write-Host "完成：$dist\RainMem.exe ($size KB)" -ForegroundColor Green

# 安装包（把刚编好的 RainMem.exe 当负载打进去）
cmake --build $buildDir --target RainMemSetup
if ($LASTEXITCODE -ne 0) { throw '安装包编译失败。' }
$setup = Join-Path $buildDir 'RainMemSetup.exe'
if (Test-Path $setup) {
    Copy-Item $setup $dist -Force
    $ssize = [math]::Round((Get-Item (Join-Path $dist 'RainMemSetup.exe')).Length / 1KB)
    Write-Host "安装包：$dist\RainMemSetup.exe ($ssize KB)" -ForegroundColor Green
}

if ($Run) {
    Get-Process RainMem -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Process (Join-Path $dist 'RainMem.exe')
}