@echo off
rem Fetches missing game cover art for Arcadia OS (works via USB cable / MTP OR SD card reader).
set "S=%~dp0..\more\installer"
if not exist "%S%" set "S=%~dp0more\installer"
if not exist "%S%" set "S=%~dp0installer"
powershell -NoProfile -ExecutionPolicy Bypass -File "%S%\sync-covers-usb.ps1"
echo.
pause
