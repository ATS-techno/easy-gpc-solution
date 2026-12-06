# build-wasm.ps1 - Emscripten build of the gpcpp JSON API (WebAssembly).
# Usage: powershell -ExecutionPolicy Bypass -File build-wasm.ps1 [-NoSingleFile]
# Note: keep this file ASCII-only (Windows PowerShell 5.1 misreads BOM-less UTF-8).
param([switch]$NoSingleFile)
$ErrorActionPreference = 'Stop'

$emsdk = Join-Path $env:LOCALAPPDATA 'GpcCppToolchain\emsdk\emsdk'
if (-not (Test-Path -LiteralPath (Join-Path $emsdk 'upstream\emscripten\em++.exe'))) {
    throw "Emscripten em++.exe not found under $emsdk"
}

# Non-ASCII project path (Chinese folder names): build from an ASCII mirror.
# $PSScriptRoot = <project>/cpp/gpcpp  ->  <project> is two levels up.
$projectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$mirrorRoot = $null
if ($projectRoot -match '[^\x00-\x7F]') {
    $ascii = $env:TEMP
    if ($ascii -match '[^\x00-\x7F]') { $ascii = 'C:\Windows\Temp' }
    $mirrorRoot = Join-Path $ascii 'gpcpp_wasm_src'
    if (Test-Path -LiteralPath $mirrorRoot) { Remove-Item -LiteralPath $mirrorRoot -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $mirrorRoot | Out-Null
    & robocopy.exe (Join-Path $PSScriptRoot 'include') (Join-Path $mirrorRoot 'include') /E /NJH /NJS /NFL /NDL | Out-Null
    & robocopy.exe (Join-Path $PSScriptRoot 'src') (Join-Path $mirrorRoot 'src') /E /NJH /NJS /NFL /NDL | Out-Null
    $global:LASTEXITCODE = 0
    Write-Host "[wasm] non-ASCII project path detected -> mirroring sources to $mirrorRoot"
}

$srcRoot = if ($mirrorRoot) { $mirrorRoot } else { $PSScriptRoot }
$webOut = Join-Path $projectRoot 'web\wasm'
New-Item -ItemType Directory -Force -Path $webOut | Out-Null

$prevPath = $env:Path
try {
    $env:Path = "$emsdk;$emsdk\node\24.19.0_64bit\bin;$emsdk\upstream\bin;" + (Join-Path $env:LOCALAPPDATA 'GpcCppToolchain\portable\msys64\usr\bin') + ";$prevPath"
    $flags = @(
        '-O3', '-std=c++17',
        '-I', 'include',
        'src\gpcpp.cpp', 'src\gpcpp_api.cpp', 'src\gpcpp_wasm.cpp',
        '-s', 'WASM=1',
        '-s', 'MODULARIZE=1',
        '-s', 'EXPORT_NAME=createGpcppModule',
        '-s', 'ALLOW_MEMORY_GROWTH=1',
        '-s', 'EXPORTED_RUNTIME_METHODS=ccall,cwrap',
        '-s', 'EXPORTED_FUNCTIONS=_gpc_api'
    )
    if (-not $NoSingleFile) {
        # Single file: the wasm is embedded as base64, so the page can load the engine
        # straight from file:// (no fetch of a side-car .wasm, which file:// blocks).
        $flags += @('-s', 'SINGLE_FILE=1')
    }
    Push-Location $srcRoot
    try {
        & (Join-Path $emsdk 'upstream\emscripten\em++.exe') @flags '-o' (Join-Path $webOut 'gpcpp.js')
        if ($LASTEXITCODE) { exit $LASTEXITCODE }
    } finally { Pop-Location }
    if (-not $NoSingleFile) {
        $sidecar = Join-Path $webOut 'gpcpp.wasm'
        if (Test-Path -LiteralPath $sidecar) { Remove-Item -LiteralPath $sidecar -Force }
    }
    Get-ChildItem -LiteralPath $webOut | ForEach-Object { "{0}: {1:N1} KB" -f $_.Name, ($_.Length / 1KB) }
    exit 0
} finally { $env:Path = $prevPath }
