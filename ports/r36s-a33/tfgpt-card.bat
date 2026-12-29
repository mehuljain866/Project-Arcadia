<# :
@echo off
title Project Arcadia - Allwinner A33 TFGPT001 Open / Close Tool
setlocal
set "ARCADIA_DIR=%~dp0"
set "ARCADIA_SELF=%~f0"
set "ARCADIA_MODE=%~1"
powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process powershell -Verb RunAs -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-Command',\"`$env:ARCADIA_DIR='%ARCADIA_DIR%'; `$env:ARCADIA_MODE='%ARCADIA_MODE%'; Invoke-Expression ([IO.File]::ReadAllText('%ARCADIA_SELF%'))\""
exit /b
#>

$ErrorActionPreference = 'Stop'
$here = if ($env:ARCADIA_DIR) { $env:ARCADIA_DIR.TrimEnd('\') } else { (Get-Location).Path }
$psm = Join-Path $here 'TfgptCard.psm1'
if (-not (Test-Path -LiteralPath $psm)) {
    Write-Host "ERROR: TfgptCard.psm1 not found beside tfgpt-card.bat ($here)." -ForegroundColor Red
    Read-Host 'Press Enter to close'
    exit 1
}
Import-Module $psm -Force

Write-Host '================================================================'
Write-Host '  Project Arcadia ? Allwinner A33 (RD36_V1.2 TFGPT001) Card Tool'
Write-Host '================================================================'
Write-Host 'ONLY use on a SPARE cloned SD card first (keep your original safe!).'
Write-Host ''

$cards = @(Get-TfgptCards)
if ($cards.Count -eq 0) {
    Write-Host 'No Allwinner A33 TFGPT001 SD card detected.' -ForegroundColor Yellow
    Write-Host 'Insert your cloned SD card (click Cancel if Windows asks to format), then try again.'
    Read-Host 'Press Enter to close'
    exit 1
}

$card = $cards[0]
if ($cards.Count -gt 1) {
    for ($i = 0; $i -lt $cards.Count; $i++) {
        $c = $cards[$i]
        Write-Host ("  [{0}] Disk {1}: {2} ({3:N1} GB, state={4})" -f ($i + 1), $c.Number, $c.FriendlyName, ($c.SizeBytes / 1GB), $c.State)
    }
    $pick = Read-Host 'Enter card number'
    $idx = [int]$pick - 1
    if ($idx -lt 0 -or $idx -ge $cards.Count) { exit 1 }
    $card = $cards[$idx]
}

Write-Host ("Found: Disk {0} - {1} ({2:N1} GB)" -f $card.Number, $card.FriendlyName, ($card.SizeBytes / 1GB))
Write-Host ("State: {0} | CRC mode: {1} | Backup GPT ok: {2}" -f $card.State, $card.CrcMode, $card.BackupOk)
Write-Host ''
$ch = ''
if ($env:ARCADIA_MODE -eq 'open') { $ch = '1' }
elseif ($env:ARCADIA_MODE -eq 'close') { $ch = '2' }
else {
    Write-Host 'Options:'
    Write-Host '  1. OPEN card  (unlock TFGPT001 -> EFI PART so Windows mounts BATOCERA + GAMES)'
    Write-Host '  2. CLOSE card (flush & restore TF + TFGPT001 so the console can boot)'
    $ch = Read-Host 'Type 1 or 2'
}

try {
    if ($ch -eq '1') {
        $roots = @(Open-TfgptCard -Number $card.Number)
        Write-Host ''
        Write-Host ("OPENED! Mounted drive(s): " + ($roots -join ', ')) -ForegroundColor Green
        $report = New-Object System.Collections.Generic.List[string]
        $report.Add("=== RD36_V1.2 Mounted Layout Report ===")
        foreach ($r in $roots) {
            $lbl = ''
            try { $lbl = (Get-Volume -DriveLetter $r[0] -ErrorAction SilentlyContinue).FileSystemLabel } catch { }
            $report.Add("Drive $r (label='$lbl'):")
            Get-ChildItem -LiteralPath $r -Force -ErrorAction SilentlyContinue | Select-Object -First 40 | ForEach-Object {
                $report.Add("  " + $(if ($_.PSIsContainer) { "[DIR]  " } else { "[FILE] " }) + $_.Name)
            }
            Start-Process explorer.exe $r
        }
        $repPath = Join-Path ([Environment]::GetFolderPath('Desktop')) 'a33-folders.txt'
        $report | Set-Content -LiteralPath $repPath -Encoding UTF8
        Write-Host "Saved top-level folder list to: $repPath"
        Write-Host 'IMPORTANT: Run option 2 (CLOSE card) BEFORE unplugging the SD card!' -ForegroundColor Yellow
    } elseif ($ch -eq '2') {
        Close-TfgptCard -Number $card.Number
        Write-Host ''
        Write-Host 'CLOSED! TF + TFGPT001 restored with verified CRC32. Safe to unplug and boot!' -ForegroundColor Green
    } else {
        Write-Host 'Cancelled. Nothing was changed.'
    }
} catch {
    Write-Host ("ERROR: $($_.Exception.Message)") -ForegroundColor Red
}
Write-Host ''
Read-Host 'Press Enter to close'
