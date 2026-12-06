@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "C:\Users\Amatsukaze\Documents\OpenScience\projects\homelab\GPC Templates\cpp\gpcpp"
cmake -S . -B build_cmake -G "NMake Makefiles"
if errorlevel 1 exit /b 1
cmake --build build_cmake
if errorlevel 1 exit /b 1
ctest --test-dir build_cmake --output-on-failure
