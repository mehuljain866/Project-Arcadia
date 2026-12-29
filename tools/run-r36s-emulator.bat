@echo off
title Project Arcadia - R36S Hardware Emulator
setlocal
set "EXE=%~dp0..\R36S Emulator.exe"
if exist "%EXE%" (
    start "" "%EXE%"
    exit /b 0
)
if exist "C:\Users\mehul\D\Projects\Project Arcadia\R36S Emulator.exe" (
    start "" "C:\Users\mehul\D\Projects\Project Arcadia\R36S Emulator.exe"
    exit /b 0
)
echo Build R36S Emulator.exe first via csc.exe (see src\r36s-emulator\R36SEmulator.cs).
pause
