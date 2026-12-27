@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Update-Game.ps1"
if errorlevel 1 (pause & exit /b 1)
"%~dp0Build-Game.bat" %*
