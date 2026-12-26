@echo off
rem Safely closes an R36S / Project Arcadia SD card and restores its boot-sector format before unplugging it.
set "S=%~dp0..\more\installer"
if not exist "%S%" set "S=%~dp0more\installer"
if not exist "%S%" set "S=%~dp0installer"
powershell -NoProfile -ExecutionPolicy Bypass -File "%S%\close-card.ps1"
