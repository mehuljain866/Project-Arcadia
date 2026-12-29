@echo off
rem Opens an R36S / Project Arcadia SD card in Windows File Explorer so you can copy ROMs, videos, music, or pictures.
rem Always run CLOSE-CARD.bat before unplugging the SD card! (CLOSE-CARD.bat also fetches missing box art.)
set "S=%~dp0..\more\installer"
if not exist "%S%\open-card.ps1" set "S=%~dp0more\installer"
if not exist "%S%\open-card.ps1" set "S=%~dp0installer"
powershell -NoProfile -ExecutionPolicy Bypass -File "%S%\open-card.ps1"
