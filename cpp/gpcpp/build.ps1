param([string]$BuildType = 'Release', [string]$Static = 'ON')
# build.ps1 - native build script (Windows / portable MSYS2 UCRT64 toolchain).
# Usage: powershell -ExecutionPolicy Bypass -File build.ps1 [-BuildType Debug] [-Static OFF]
# Note: keep this file ASCII-only (Windows PowerShell 5.1 misreads BOM-less UTF-8).
$ErrorActionPreference = 'Stop'
$toolBin = Join-Path $env:LOCALAPPDATA 'GpcCppToolchain\portable\msys64\ucrt64\bin'
foreach ($t in 'g++.exe', 'cmake.exe', 'ninja.exe', 'ctest.exe') {
    if (-not (Test-Path -LiteralPath (Join-Path $toolBin $t))) { throw "Toolchain tool not found: $toolBin\$t" }
}

# Non-ASCII project paths (e.g. Chinese folder names) make g++ receive mojibake
# source paths and fail. Mirror the project into an ASCII temp dir when needed;
# build artifacts are copied back to the real project dir afterwards.
$srcDir = $PSScriptRoot
$mirrorRoot = $null
if ($srcDir -match '[^\x00-\x7F]') {
    $ascii = $env:TEMP
    if ($ascii -match '[^\x00-\x7F]') { $ascii = 'C:\Windows\Temp' }
    $hash = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'CMakeLists.txt') -Algorithm MD5).Hash
    $mirrorRoot = Join-Path $ascii ("gpcpp_build_" + $hash)
    if (Test-Path -LiteralPath $mirrorRoot) { Remove-Item -LiteralPath $mirrorRoot -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $mirrorRoot | Out-Null
    # robocopy handles long/Unicode paths reliably; /NJH /NJS = quiet.
    $rcArgs = @($PSScriptRoot, $mirrorRoot, '/E', '/XD', 'build', 'build_release', 'build_debug', 'build_ucrt64', 'build_cmake', '.git', '__pycache__', '/XF', 'compile_api.bat', '/NFL', '/NDL', '/NJH', '/NJS')
    & robocopy.exe @rcArgs | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy failed with code $LASTEXITCODE" }
    $global:LASTEXITCODE = 0
    $srcDir = $mirrorRoot
    Write-Host "[build] non-ASCII project path detected -> mirroring to $mirrorRoot"
}

$buildDir = Join-Path $srcDir ("build_" + $BuildType.ToLower())
$prevPath = $env:Path
try {
    # g++ child processes (cc1plus etc.) need the toolchain dir on PATH.
    $env:Path = "$toolBin;$prevPath"
    $cfg = @('-S', $srcDir, '-B', $buildDir, '-G', 'Ninja', "-DCMAKE_BUILD_TYPE=$BuildType", "-DCMAKE_CXX_COMPILER=$toolBin\g++.exe", "-DCMAKE_MAKE_PROGRAM=$toolBin\ninja.exe")
    if ($Static -eq 'ON') { $cfg += '-DCMAKE_EXE_LINKER_FLAGS=-static' }
    & "$toolBin\cmake.exe" @cfg
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & "$toolBin\cmake.exe" --build $buildDir
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & "$toolBin\ctest.exe" --test-dir $buildDir --output-on-failure
    $rc = $LASTEXITCODE
    if ($mirrorRoot) {
        $outDir = Join-Path $PSScriptRoot ("build_" + $BuildType.ToLower())
        New-Item -ItemType Directory -Force -Path $outDir | Out-Null
        foreach ($f in (Get-ChildItem -LiteralPath $buildDir -Filter '*.exe')) { Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $outDir $f.Name) -Force }
        foreach ($f in (Get-ChildItem -LiteralPath $buildDir -Filter '*.dll')) { Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $outDir $f.Name) -Force }
        $liba = Join-Path $buildDir 'libgpcpp.a'
        if (Test-Path -LiteralPath $liba) { Copy-Item -LiteralPath $liba -Destination (Join-Path $outDir 'libgpcpp.a') -Force }
        Write-Host "[build] artifacts copied back to $outDir"
    }
    exit $rc
} finally { $env:Path = $prevPath }
