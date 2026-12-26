@echo off
cd /d "%~dp0"
cachecraft.exe --cli
if errorlevel 1 pause
