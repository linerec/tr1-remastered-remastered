@echo off
rem Removes the Tomb Raider I Remastered Remastered mod and restores the game's original tomb1.dll. Close the game first.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0files\uninstall.ps1" %*
echo.
pause
