@echo off
rem Installs the Tomb Raider I Remastered Remastered mod into Tomb Raider I-III Remastered. Close the game first. See README.txt.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0files\install.ps1" %*
echo.
pause
