@echo off
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 exit /b 1

setlocal
cd /d "%~dp0.."
python -I -B -X utf8 laras_home\world\world_words.py
if errorlevel 1 exit /b 1
if not exist build\talkroom mkdir build\talkroom
cl /nologo /std:c++17 /O2 /DNDEBUG /MT /EHsc /W4 /Isrc /Fobuild\talkroom\ /Fe:build\talkroom.exe tools\talkroom.cpp src\city_ground.cpp src\city_mind.cpp src\city_mind_news.cpp src\city_mind_act.cpp src\city_focus.cpp src\city_odd.cpp src\city_mind_tell.cpp src\city_citizens.cpp src\city_walkers.cpp src\city_traffic.cpp src\city_net.cpp
if errorlevel 1 exit /b 1
if not "%~1"=="" build\talkroom.exe %*
