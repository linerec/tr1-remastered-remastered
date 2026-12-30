@echo off
setlocal
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~2"
cl /nologo /W4 /WX /O2 /fp:fast /EHsc /std:c++17 /MT /LD /I"%~1\src" "%~dp0meter.cpp" "%~1\src\vorbis.c" /Fe:meter.dll
