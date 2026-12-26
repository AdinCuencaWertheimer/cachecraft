@echo off
cd /d "%~dp0"
cachecraft.exe
if errorlevel 1 pause
