# build.ps1 - build the desktop application (single file EXE).
#
#   1. builds the native C++ core (gpcpp.dll) with the portable MSYS2 toolchain
#   2. publishes the WPF + WebView2 host as one self-contained EXE
#   3. copies the EXE to ..\..\dist\
#
# Requirements:
#   * .NET 8 SDK   (install: dotnet-install.ps1 -Channel 8.0 -InstallDir %LOCALAPPDATA%\GpcCppToolchain\dotnet)
#   * WebView2 Runtime (already present on Windows 10/11)
#   * the MSYS2 toolchain in %LOCALAPPDATA%\GpcCppToolchain\portable\msys64
#
# Note: keep this file ASCII-only (Windows PowerShell 5.1 misreads BOM-less UTF-8).
param(
    [string]$Configuration = 'Release',
    [switch]$SkipNative
)
$ErrorActionPreference = 'Stop'

$appDir = $PSScriptRoot                              # ...\GPC Templates\app
$projDir = Join-Path $appDir 'GpcWorkstation'         # ...\GPC Templates\app\GpcWorkstation
$templatesDir = Split-Path -Parent $appDir            # ...\GPC Templates
$cppDir = Join-Path $templatesDir 'cpp\gpcpp'

# ---------------------------------------------------------------- 1. native core
if (-not $SkipNative) {
    Write-Host '[1/3] building the native C++ core ...'
    # call it in-process: a nested `powershell -File` would mangle the
    # non-ASCII path (Windows PowerShell 5.1 passes arguments as ANSI)
    & (Join-Path $cppDir 'build.ps1')
    if ($LASTEXITCODE) { throw "native build failed ($LASTEXITCODE)" }
} else {
    Write-Host '[1/3] skipping the native build'
}

$dll = Join-Path $cppDir 'build_release\gpcpp.dll'
if (-not (Test-Path -LiteralPath $dll)) { throw "missing native library: $dll" }

# ---------------------------------------------------------------- 2. publish
$dotnetRoot = Join-Path $env:LOCALAPPDATA 'GpcCppToolchain\dotnet'
$dotnet = Join-Path $dotnetRoot 'dotnet.exe'
if (-not (Test-Path -LiteralPath $dotnet)) {
    $dotnet = 'dotnet'
    Write-Host '[2/3] using the dotnet from PATH'
} else {
    $env:DOTNET_ROOT = $dotnetRoot
    Write-Host "[2/3] using $dotnet"
}

Write-Host "[2/3] using $dotnet (project: $projDir)"
Set-Location -LiteralPath $projDir
& $dotnet publish -c $Configuration
if ($LASTEXITCODE) { throw "dotnet publish failed ($LASTEXITCODE)" }

$publishDir = Join-Path $projDir "bin\$Configuration\net8.0-windows\win-x64\publish"
$exe = Join-Path $publishDir 'EasyGPC_Solution.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "publish output not found: $exe" }

# ---------------------------------------------------------------- 3. deliver
$dist = Join-Path $templatesDir 'dist'
New-Item -ItemType Directory -Force -Path $dist | Out-Null
Copy-Item -LiteralPath $exe -Destination (Join-Path $dist 'EasyGPC_Solution.exe') -Force

$size = [math]::Round((Get-Item -LiteralPath $exe).Length / 1MB, 1)
Write-Host "[3/3] EXE ready: $dist\EasyGPC_Solution.exe ($size MB, single file)"
