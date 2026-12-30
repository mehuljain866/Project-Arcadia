@echo off
rem Updates an existing Arcadia OS SD card to the latest version WITHOUT touching games, ROMs, photos, screenshots, videos, saves, or save states.
rem Works completely standalone: if local installer scripts are missing, it downloads them automatically from GitHub.
setlocal
set "S=%~dp0..\more\installer"
if not exist "%S%" set "S=%~dp0more\installer"
if not exist "%S%\update.ps1" set "S=%~dp0installer"
if not exist "%S%\update.ps1" (
    echo Downloading Project Arcadia updater from GitHub...
    set "S=%TEMP%\arcadia-updater"
    if not exist "%S%" mkdir "%S%"
    curl.exe -fsSL "https://raw.githubusercontent.com/mehuljain866/Project-Arcadia/main/more/installer/ArcadiaCard.psm1" -o "%S%\ArcadiaCard.psm1" || (
        echo Failed to download ArcadiaCard.psm1. Check your internet connection.
        pause
        exit /b 1
    )
    curl.exe -fsSL "https://raw.githubusercontent.com/mehuljain866/Project-Arcadia/main/more/installer/update.ps1" -o "%S%\update.ps1" || (
        echo Failed to download update.ps1. Check your internet connection.
        pause
        exit /b 1
    )
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%S%\update.ps1"
