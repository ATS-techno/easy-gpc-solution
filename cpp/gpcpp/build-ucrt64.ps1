$toolBin = Join-Path $env:LOCALAPPDATA 'GpcCppToolchain\portable\msys64\ucrt64\bin'
$cmake = Join-Path $toolBin 'cmake.exe'
if (-not (Test-Path -LiteralPath $cmake -PathType Leaf)) {
    throw "MSYS2 UCRT64 CMake was not found at $cmake"
}

$buildDir = Join-Path $PSScriptRoot 'build_ucrt64'
$previousPath = $env:Path
try {
    $env:Path = "$toolBin;$previousPath"
    & $cmake -S $PSScriptRoot -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_COMPILER=$toolBin\g++.exe" "-DCMAKE_MAKE_PROGRAM=$toolBin\ninja.exe" '-DCMAKE_EXE_LINKER_FLAGS=-static'
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $cmake --build $buildDir
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & (Join-Path $toolBin 'ctest.exe') --test-dir $buildDir --output-on-failure
    exit $LASTEXITCODE
} finally {
    $env:Path = $previousPath
}
