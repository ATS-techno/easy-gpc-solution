@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
cl /nologo /std:c++17 /EHsc /I include src\gpcpp.cpp cli\gpcpp_cli.cpp /Fe:build\gpcpp_cli.exe /Fo:build\
cl /nologo /std:c++17 /EHsc /I include src\gpcpp.cpp tests\gpcpp_tests.cpp /Fe:build\gpcpp_tests.exe /Fo:build\
