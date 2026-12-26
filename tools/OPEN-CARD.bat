@echo off
rem Opens an R36S / Project Arcadia SD card in Windows File Explorer so you can copy ROMs, videos, music, or pictures.
rem Always run CLOSE-CARD.bat before unplugging the SD card!
set "S=%~dp0..\more\installer"
if not exist "%S%" set "S=%~dp0more\installer"
if not exist "%S%" set "S=%~dp0installer"
powershell -NoProfile -ExecutionPolicy Bypass -File "%S%\open-card.ps1"
echo.
echo Checking for missing game cover art...
powershell -NoProfile -ExecutionPolicy Bypass -File "%S%\fetch-covers.ps1"
