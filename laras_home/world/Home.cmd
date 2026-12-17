@echo off
setlocal
python -B -I "%~dp0world.py" --setup
if errorlevel 1 pause
