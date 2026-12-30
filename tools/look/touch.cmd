@echo off
setlocal
set tree=%~dp0..\..
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set flags=/nologo /std:c++17 /W3 /O2 /MT /EHsc /D_CRT_SECURE_NO_WARNINGS /I"%tree%\src" /external:I"%tree%\lib\jolt" /external:W0
if "%1"=="moves" goto moves
cl %flags% /Fe:touch.exe "%tree%\tools\look\touch.cpp" "%tree%\build\jolt.lib" /link user32.lib
exit /b %errorlevel%
:moves
cl %flags% /MP3 /DCITY_CLIMB_TEST /DHER_OVER /DHER_STRIDE /DTOYS_OFFLINE /Fe:moves.exe "%tree%\tools\look\moves.cpp" "%tree%\src\toys.cpp" "%tree%\src\city_physics.cpp" "%tree%\build\jolt.lib" /link user32.lib
