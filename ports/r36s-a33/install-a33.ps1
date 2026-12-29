# install-a33.ps1 — One-click Windows SD card overlay installer for Allwinner A33 (GA36-MB).
# Safe by design: ONLY writes to removable SD card drives, NEVER modifies bootloader,
# kernel, script.bin, or .dtb files, and refuses fixed PC drives (like C:\).
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

Write-Host "=========================================================="
Write-Host "  Project Arcadia — Allwinner A33 One-Click Card Installer"
Write-Host "=========================================================="
Write-Host "Never modifies your bootloader, kernel, script.bin, or .dtb."
Write-Host ""

# 1. Verify required overlay files sit beside this script
foreach ($req in @("console.conf", "install-overlay.sh", "Project Arcadia.sh", "bin\arcadia-home", "bin\nano_j2me_libretro.so")) {
    if (-not (Test-Path -LiteralPath (Join-Path $here $req))) {
        Write-Host "ERROR: Missing required file: $req" -ForegroundColor Red
        Write-Host "Extract the full Project-Arcadia-A33-Overlay-v2.1.6.zip before running install-a33.bat."
        exit 1
    }
}

# 2. List ONLY removable drives (never C:\ or internal disks)
$drives = @(Get-CimInstance Win32_LogicalDisk -Filter "DriveType=2" | Sort-Object DeviceID)
if ($drives.Count -eq 0) {
    Write-Host "No removable SD card drive letter found." -ForegroundColor Yellow
    Write-Host "Plug in your Allwinner A33 microSD card (with a working stock EmuELEC OS) and try again."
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
Write-Host ""
Write-Host "Installing overlay files to $targetRoot ..."

# 3. Copy complete arcadia-a33/ bundle (never touches boot files)
$pkgDst = Join-Path $targetRoot "arcadia-a33"
New-Item -ItemType Directory -Force -Path $pkgDst | Out-Null
Get-ChildItem -LiteralPath $here -Force | Where-Object { $_.Name -notin @("install-a33.bat", "install-a33.ps1") } | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $pkgDst -Recurse -Force
}
Write-Host "  + Copied overlay bundle -> $pkgDst"

# 4. Place ready-to-launch "Project Arcadia.sh" in Ports folder (so no SSH needed!)
$portsCandidates = @(
    (Join-Path $targetRoot "ports"),
    (Join-Path $targetRoot "roms\ports"),
    (Join-Path $targetRoot "ROMS\ports")
)
$portsDst = $null
foreach ($c in $portsCandidates) {
    $parent = Split-Path -Parent $c
    if ((Test-Path $c) -or ($parent -ne $targetRoot.TrimEnd('\') -and (Test-Path $parent))) {
        New-Item -ItemType Directory -Force -Path $c | Out-Null
        $portsDst = $c
        break
    }
}
if (-not $portsDst) {
    $portsDst = Join-Path $targetRoot "ports"
    New-Item -ItemType Directory -Force -Path $portsDst | Out-Null
}
Copy-Item -LiteralPath (Join-Path $here "Project Arcadia.sh") -Destination (Join-Path $portsDst "Project Arcadia.sh") -Force
Write-Host "  + Installed menu launcher -> $(Join-Path $portsDst 'Project Arcadia.sh')"

# 5. Drop native .arc games into ports\arcadia-native if native dir exists
$nativeSrc = Join-Path $here "bin\native"
if (Test-Path $nativeSrc) {
    $nativeDst = Join-Path $portsDst "arcadia-native"
    New-Item -ItemType Directory -Force -Path $nativeDst | Out-Null
    Copy-Item -Path (Join-Path $nativeSrc "*.arc") -Destination $nativeDst -Force
    $cnt = (Get-ChildItem $nativeDst -Filter "*.arc").Count
    Write-Host "  + Copied $cnt native .arc games -> $nativeDst"
}

# 6. Copy nano_j2me core if a RetroArch cores folder is already visible on the card
foreach ($coreDir in @(".config\retroarch\cores", "retroarch\cores", "cores")) {
    $full = Join-Path $targetRoot $coreDir
    if (Test-Path $full) {
        Copy-Item -LiteralPath (Join-Path $here "bin\nano_j2me_libretro.so") -Destination (Join-Path $full "nano_j2me_libretro.so") -Force
        if (Test-Path (Join-Path $here "bin\nano_j2me_libretro.info")) {
            Copy-Item -LiteralPath (Join-Path $here "bin\nano_j2me_libretro.info") -Destination (Join-Path $full "nano_j2me_libretro.info") -Force
        }
        Write-Host "  + Installed nano_j2me_libretro.so -> $full"
        break
    }
}

Write-Host ""
Write-Host "DONE! Your stock bootloader, kernel, script.bin, and .dtb were NOT touched." -ForegroundColor Green
Write-Host ""
Write-Host "Next steps on your Allwinner A33 handheld:"
Write-Host "  1. Safely eject the SD card and put it back in the console."
Write-Host "  2. Power on -> open the 'Ports' section -> launch 'Project Arcadia'."
Write-Host "     (Or via SSH/terminal: sh /storage/arcadia-a33/install-overlay.sh)"
Write-Host "  3. If anything fails, share /tmp/arcadia-overlay-install.log on GitHub Issues."
