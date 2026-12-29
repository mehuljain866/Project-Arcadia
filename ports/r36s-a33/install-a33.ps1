# install-a33.ps1 — One-click Windows SD card overlay installer for Allwinner A33 (GA36-MB & RD36_V1.2 TFGPT001).
# Safe by design:
#   - Auto-detects locked RD36_V1.2 TFGPT001 cards (via TfgptCard.psm1) -> unlocks -> installs -> restores TFGPT001 losslessly!
#   - Also supports standard removable FAT32 A33 cards (EmuELEC / goodluckOS).
#   - NEVER modifies bootloader (eGON.BT0), kernel, script.bin, .dtb, or squashfs OS partitions.
#   - Refuses fixed PC drives (like C:\).
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

Write-Host "=================================================================="
Write-Host "  Project Arcadia — Allwinner A33 One-Click Card Installer"
Write-Host "  Supports: GA36-MB (FAT32) & RD36_V1.2 (TFGPT001 Batocera-style)"
Write-Host "=================================================================="
Write-Host "Never modifies your bootloader, kernel, script.bin, .dtb, or OS."
Write-Host ""

# 1. Verify required overlay files sit beside this script
foreach ($req in @("console.conf", "install-overlay.sh", "Project Arcadia.sh", "bin\arcadia-home", "bin\nano_j2me_libretro.so")) {
    if (-not (Test-Path -LiteralPath (Join-Path $here $req))) {
        Write-Host "ERROR: Missing required file: $req" -ForegroundColor Red
        Write-Host "Extract the full Project-Arcadia-A33-Overlay-v2.1.6.zip before running install-a33.bat."
        exit 1
    }
}

function Install-OverlayToRoot([string]$targetRoot) {
    Write-Host ""
    Write-Host "Installing Project Arcadia A33 overlay to $targetRoot ..."

    # Copy complete arcadia-a33/ bundle (never touches boot files)
    $pkgDst = Join-Path $targetRoot "arcadia-a33"
    New-Item -ItemType Directory -Force -Path $pkgDst | Out-Null
    Get-ChildItem -LiteralPath $here -Force | Where-Object {
        $_.Name -notin @("install-a33.bat", "install-a33.ps1", "tfgpt-card.bat", "TfgptCard.psm1", "inspect-a33-img.bat")
    } | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $pkgDst -Recurse -Force
    }
    Write-Host "  + Copied overlay bundle -> $pkgDst"

    # Place "Project Arcadia.sh" into the right Ports folder (Batocera roms\ports, EmuELEC ports, or root ports)
    $portsDirs = New-Object System.Collections.Generic.List[string]
    foreach ($c in @((Join-Path $targetRoot "roms\ports"), (Join-Path $targetRoot "ROMS\ports"), (Join-Path $targetRoot "ports"))) {
        $parent = Split-Path -Parent $c
        if ((Test-Path -LiteralPath $c) -or ($parent -ne $targetRoot.TrimEnd('\') -and (Test-Path -LiteralPath $parent))) {
            New-Item -ItemType Directory -Force -Path $c | Out-Null
            if (-not $portsDirs.Contains($c)) { $portsDirs.Add($c) }
        }
    }
    if ($portsDirs.Count -eq 0) {
        $fallback = Join-Path $targetRoot "ports"
        New-Item -ItemType Directory -Force -Path $fallback | Out-Null
        $portsDirs.Add($fallback)
    }

    $nativeSrc = Join-Path $here "bin\native"
    foreach ($pd in $portsDirs) {
        # Guarantee Unix LF line endings on launcher script so Batocera/EmuELEC shell runs it cleanly
        $shRaw = [IO.File]::ReadAllText((Join-Path $here "Project Arcadia.sh")).Replace("`r`n", "`n")
        [IO.File]::WriteAllText((Join-Path $pd "Project Arcadia.sh"), $shRaw, (New-Object Text.UTF8Encoding($false)))
        Write-Host "  + Installed menu launcher -> $(Join-Path $pd 'Project Arcadia.sh')"

        if (Test-Path -LiteralPath $nativeSrc) {
            $nativeDst = Join-Path $pd "arcadia-native"
            New-Item -ItemType Directory -Force -Path $nativeDst | Out-Null
            Copy-Item -Path (Join-Path $nativeSrc "*.arc") -Destination $nativeDst -Force
            $cnt = (Get-ChildItem -LiteralPath $nativeDst -Filter "*.arc").Count
            Write-Host "  + Copied $cnt native .arc games -> $nativeDst"
        }
    }

    # Copy nano_j2me core if a RetroArch cores folder is visible on the card
    foreach ($coreDir in @(".config\retroarch\cores", "retroarch\cores", "cores", "bios\cores")) {
        $full = Join-Path $targetRoot $coreDir
        if (Test-Path -LiteralPath $full) {
            Copy-Item -LiteralPath (Join-Path $here "bin\nano_j2me_libretro.so") -Destination (Join-Path $full "nano_j2me_libretro.so") -Force
            if (Test-Path -LiteralPath (Join-Path $here "bin\nano_j2me_libretro.info")) {
                Copy-Item -LiteralPath (Join-Path $here "bin\nano_j2me_libretro.info") -Destination (Join-Path $full "nano_j2me_libretro.info") -Force
            }
            Write-Host "  + Installed nano_j2me_libretro.so -> $full"
            break
        }
    }
}

# 2. First check for a locked RD36_V1.2 TFGPT001 SD card (requires Admin only when present)
$tfgptPsm = Join-Path $here "TfgptCard.psm1"
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
$tfCards = @()
if ((Test-Path -LiteralPath $tfgptPsm) -and $isAdmin) {
    Import-Module $tfgptPsm -Force
    try { $tfCards = @(Get-TfgptCards) } catch { $tfCards = @() }
}

if ($tfCards.Count -gt 0) {
    $card = $tfCards[0]
    Write-Host ("Detected RD36_V1.2 Allwinner A33 TFGPT001 card: Disk {0} - {1} ({2:N1} GB, state={3})" -f $card.Number, $card.FriendlyName, ($card.SizeBytes / 1GB), $card.State) -ForegroundColor Cyan
    $ans = Read-Host "Unlock TFGPT001, install Arcadia overlay onto its data partition, and re-lock safely? (Type Y to continue)"
    if ($ans -ne "Y" -and $ans -ne "y") { Write-Host "Cancelled. Nothing was changed."; exit 0 }

    $wasClosed = ($card.State -eq "closed")
    try {
        $roots = @(Open-TfgptCard -Number $card.Number)
        Write-Host ("Mounted partition(s): " + ($roots -join ", "))
        # Pick the data/games partition: prefer one with roms\, else largest mounted FAT32 partition (> 256 MB)
        $best = $null
        $bestScore = [long]-1
        foreach ($r in $roots) {
            $di = [IO.DriveInfo]::new($r)
            $score = $di.TotalSize
            if ((Test-Path -LiteralPath (Join-Path $r "roms")) -or (Test-Path -LiteralPath (Join-Path $r "ROMS"))) {
                $score += 1000000000000L
            }
            if ($score -gt $bestScore) { $bestScore = $score; $best = $r }
        }
        if (-not $best) { throw "Could not find a writable FAT32 data partition on the TFGPT001 card." }
        Write-Host "Selected data partition: $best" -ForegroundColor Green
        Install-OverlayToRoot $best
    } finally {
        if ($wasClosed) {
            Write-Host "Restoring TF + TFGPT001 lock safely (lossless CRC32)..."
            Close-TfgptCard -Number $card.Number
            Write-Host "Card re-locked cleanly!" -ForegroundColor Green
        }
    }
    Write-Host ""
    Write-Host "DONE! Your stock bootloader, kernel, squashfs OS, and TFGPT001 CRC32 are intact." -ForegroundColor Green
    Write-Host "Put the card back in your RD36_V1.2 console -> refresh gamelist -> Ports -> Project Arcadia."
    exit 0
}

# 3. Standard removable FAT32 SD card path (EmuELEC / goodluckOS / GA36-MB)
$drives = @(Get-CimInstance Win32_LogicalDisk -Filter "DriveType=2" | Sort-Object DeviceID)
if ($drives.Count -eq 0) {
    Write-Host "No removable FAT32 SD card drive found." -ForegroundColor Yellow
    if (-not $isAdmin -and (Test-Path -LiteralPath $tfgptPsm)) {
        Write-Host "If your card is a locked RD36_V1.2 TFGPT001 card, re-run install-a33.bat as Administrator!" -ForegroundColor Cyan
        $elev = Read-Host "Re-launch as Administrator to detect TFGPT001 cards? (Y/N)"
        if ($elev -eq "Y" -or $elev -eq "y") {
            Start-Process -FilePath "powershell.exe" -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
            exit 0
        }
    }
    Write-Host "Plug in your Allwinner A33 microSD card and try again."
    exit 1
}

Write-Host "Detected removable SD card drive(s):"
for ($i = 0; $i -lt $drives.Count; $i++) {
    $d = $drives[$i]
    $gb = if ($d.Size) { "{0:N1} GB" -f ($d.Size / 1GB) } else { "unknown size" }
    $free = if ($d.FreeSpace) { "{0:N1} GB free" -f ($d.FreeSpace / 1GB) } else { "" }
    $lbl = if ($d.VolumeName) { $d.VolumeName } else { "(no label)" }
    $hint = ""
    if (Test-Path (Join-Path "$($d.DeviceID)\" "script.bin")) { $hint += " [script.bin found]" }
    if ((Test-Path (Join-Path "$($d.DeviceID)\" "roms")) -or (Test-Path (Join-Path "$($d.DeviceID)\" "ROMS"))) { $hint += " [roms/]" }
    Write-Host ("  {0}. {1}\  {2}  ({3}, {4}){5}" -f ($i + 1), $d.DeviceID, $lbl, $gb, $free, $hint)
}

Write-Host ""
if ($drives.Count -eq 1) {
    $pick = "1"
    $ans = Read-Host ("Install Project Arcadia A33 overlay onto {0}\ ? (Type Y to continue)" -f $drives[0].DeviceID)
    if ($ans -ne "Y" -and $ans -ne "y") { Write-Host "Cancelled. Nothing was changed."; exit 0 }
} else {
    $pick = Read-Host "Enter the number of your A33 SD card drive (or press Enter to cancel)"
    if (-not ($pick -match '^[0-9]+$') -or [int]$pick -lt 1 -or [int]$pick -gt $drives.Count) {
        Write-Host "Cancelled. Nothing was changed."
        exit 0
    }
}

$targetRoot = "$($drives[[int]$pick - 1].DeviceID)\"
Install-OverlayToRoot $targetRoot

Write-Host ""
Write-Host "DONE! Your stock bootloader, kernel, script.bin, and .dtb were NOT touched." -ForegroundColor Green
Write-Host ""
Write-Host "Next steps on your Allwinner A33 handheld:"
Write-Host "  1. Safely eject the SD card and put it back in the console."
Write-Host "  2. Power on -> open the 'Ports' section -> launch 'Project Arcadia'."
Write-Host "     (Or via SSH/terminal: sh /storage/arcadia-a33/install-overlay.sh)"
Write-Host "  3. If anything fails, share /tmp/arcadia-overlay-install.log on GitHub Issues."
