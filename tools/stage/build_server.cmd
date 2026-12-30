@echo off
rem The stage server (tools\stage): the films in the browser, with hands on their joints. Private: it reads the player's own game.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d %~dp0..\..
if not exist build\stage mkdir build\stage
cl /nologo /c /std:c++17 /O2 /MT /W3 /wd4505 /EHsc /MP6 /Fobuild\stage\ tools\stage\server.cpp tools\stage\town.cpp tools\stage\home.cpp tools\stage\lara.cpp tools\stage\props.cpp tools\stage\quiet.cpp src\film_stage.cpp src\city_gl.cpp src\city_hurt.cpp src\speech.cpp src\sha256.cpp src\vorbis.c > build\stage\cl.log 2>&1
if errorlevel 1 (findstr /c:"error" build\stage\cl.log & exit /b 1)
link /nologo /OUT:build\stage\stage_server.exe build\stage\*.obj > build\stage\link.log 2>&1
if errorlevel 1 (type build\stage\link.log & exit /b 1)
echo linked
