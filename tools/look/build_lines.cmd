@echo off
setlocal
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~2"
cl /nologo /W3 /O2 /EHsc /std:c++17 /MT /I"%~1\src" "%~1\tools\voice_lines.cpp" "%~1\src\machine_places.cpp" /Fe:voice_lines.exe
