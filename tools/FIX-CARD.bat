@echo off
set "S=%~dp0..\more\installer"
if not exist "%S%" set "S=%~dp0more\installer"
if not exist "%S%" set "S=%~dp0installer"
powershell -NoProfile -ExecutionPolicy Bypass -File "%S%\fix-card.ps1"
