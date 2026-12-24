# sync-covers-usb.ps1 - Fetches missing 200x200 box-art covers for Arcadia OS.
# Automatically uses a mounted SD card drive if found; otherwise syncs directly over USB (MTP: "Arcadia OS").
$ErrorActionPreference = "Continue"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
Add-Type -AssemblyName System.Drawing
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

# 1. If an SD card with \nzeus\games\roms is plugged in, use the fast direct script.
$vols = Get-Volume | Where-Object { $_.DriveType -eq 'Removable' -and $_.DriveLetter }
foreach ($v in $vols) {
    if (Test-Path "$($v.DriveLetter):\nzeus\games\roms") {
        Write-Host "[Arcadia Covers] Found SD card at $($v.DriveLetter):"
        & (Join-Path $here "fetch-covers.ps1") -CardDrive "$($v.DriveLetter):"
        exit 0
    }
}

# 2. Otherwise look for "Arcadia OS" connected over USB (MTP).
$shell = New-Object -ComObject Shell.Application
$thisPc = $shell.NameSpace(17) # ssfDRIVES
$dev = $thisPc.Items() | Where-Object { $_.Name -like "*Arcadia*" } | Select-Object -First 1
if (-not $dev) {
    Write-Host "[Arcadia Covers] No SD card or 'Arcadia OS' USB device found."
    Write-Host "Plug in your console (powered on) with the USB cable OR open the SD card with OPEN-CARD.bat, then run sync-covers.bat again."
    exit 1
}

$gamesFolder = $dev.GetFolder.Items() | Where-Object { $_.Name -eq "Games" } | Select-Object -First 1
if (-not $gamesFolder) {
    Write-Host "[Arcadia Covers] Found '$($dev.Name)', but could not open its 'Games' storage folder."
    exit 1
}
$romsFolder = $gamesFolder.GetFolder.Items() | Where-Object { $_.Name -eq "roms" } | Select-Object -First 1
$coversFolder = $gamesFolder.GetFolder.Items() | Where-Object { $_.Name -eq "covers" } | Select-Object -First 1
if (-not $romsFolder) {
    Write-Host "[Arcadia Covers] 'Games\roms' folder not found on device."
    exit 1
}
if (-not $coversFolder) {
    $gamesFolder.GetFolder.NewFolder("covers")
    Start-Sleep -Milliseconds 600
    $coversFolder = $gamesFolder.GetFolder.Items() | Where-Object { $_.Name -eq "covers" } | Select-Object -First 1
}

$map = @{
    "gba"       = "Nintendo_-_Game_Boy_Advance"
    "gbc"       = "Nintendo_-_Game_Boy_Color"
    "gb"        = "Nintendo_-_Game_Boy"
    "nes"       = "Nintendo_-_Nintendo_Entertainment_System"
    "snes"      = "Nintendo_-_Super_Nintendo_Entertainment_System"
    "megadrive" = "Sega_-_Mega_Drive_-_Genesis"
    "psx"       = "Sony_-_PlayStation"
}
$romExts = @(".gba", ".gbc", ".gb", ".nes", ".sfc", ".smc", ".md", ".bin", ".gen", ".chd", ".pbp", ".cue", ".iso", ".zip")
$tmpDir = Join-Path $env:TEMP "arcadia_usb_covers"
New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null
$downloaded = 0; $skipped = 0; $missing = 0

function Save-SquareCover([byte[]]$bytes, [string]$outPath) {
    $ms = New-Object System.IO.MemoryStream(,$bytes)
    $img = [System.Drawing.Image]::FromStream($ms)
    $bmp = New-Object System.Drawing.Bitmap(200, 200)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    $srcMin = [Math]::Min($img.Width, $img.Height)
    $sx = [int](($img.Width - $srcMin) / 2); $sy = [int]($img.Height - $srcMin) / 2
    $g.DrawImage($img, (New-Object System.Drawing.Rectangle(0, 0, 200, 200)), (New-Object System.Drawing.Rectangle($sx, $sy, $srcMin, $srcMin)), [System.Drawing.GraphicsUnit]::Pixel)
    $g.Dispose(); $img.Dispose(); $ms.Dispose()
    $bmp.Save($outPath, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

Write-Host "[Arcadia Covers] Syncing covers over USB with '$($dev.Name)'..."
foreach ($sysItem in $romsFolder.GetFolder.Items()) {
    $sys = $sysItem.Name.ToLower()
    if (-not $map.ContainsKey($sys)) { continue }
    $repo = $map[$sys]
    $sysCoverItem = $coversFolder.GetFolder.Items() | Where-Object { $_.Name.ToLower() -eq $sys } | Select-Object -First 1
    if (-not $sysCoverItem) {
        $coversFolder.GetFolder.NewFolder($sys)
        Start-Sleep -Milliseconds 600
        $sysCoverItem = $coversFolder.GetFolder.Items() | Where-Object { $_.Name.ToLower() -eq $sys } | Select-Object -First 1
    }
    $existing = @{}
    foreach ($ci in $sysCoverItem.GetFolder.Items()) { $existing[$ci.Name.ToLower()] = $true }

    foreach ($ri in $sysItem.GetFolder.Items()) {
        $ext = [System.IO.Path]::GetExtension($ri.Name).ToLower()
        if ($romExts -notcontains $ext) { continue }
        $stem = [System.IO.Path]::GetFileNameWithoutExtension($ri.Name)
        $pngName = "$stem.png"
        if ($existing.ContainsKey($pngName.ToLower())) {
            $skipped++
            continue
        }
        $safe = $stem -replace '[&\*/:`"<>?\\|]', '_'
        $candidates = New-Object System.Collections.Generic.List[string]
        $candidates.Add($safe)
        $noNum = ($safe -replace '^\d+\s*-\s*', '' -replace '^\[[^\]]+\][_\s-]*', '').Trim()
        $noNumSp = ($noNum -replace '_', ' ' -replace '\s+', ' ').Trim()
        if ($noNum -ne $safe) { $candidates.Add($noNum) }
        if ($noNumSp -and $noNumSp -ne $noNum) {
            $ti = (Get-Culture).TextInfo.ToTitleCase($noNumSp.ToLower())
            $candidates.Add($noNumSp)
            $candidates.Add("$ti (USA)")
            $candidates.Add("$ti (USA, Europe)")
            $candidates.Add("$ti (Europe)")
            $candidates.Add("$ti (Japan)")
        }
        $clean = ($noNum -replace '\s*\([^)]*\)\s*', ' ' -replace '\s+', ' ').Trim()
        if ($clean -and $clean -ne $noNum) {
            $candidates.Add("$clean (USA)")
            $candidates.Add("$clean (USA, Europe)")
            $candidates.Add("$clean (USA, Australia)")
        }

        $ok = $false
        foreach ($cand in ($candidates | Select-Object -Unique)) {
            $enc = [Uri]::EscapeDataString($cand)
            $url = "https://raw.githubusercontent.com/libretro-thumbnails/$repo/master/Named_Boxarts/$enc.png"
            try {
                $resp = Invoke-WebRequest -Uri $url -UseBasicParsing -TimeoutSec 10 -ErrorAction Stop
                if ($resp.StatusCode -eq 200 -and $resp.Content.Length -gt 1024) {
                    $localPng = Join-Path $tmpDir $pngName
                    Save-SquareCover -bytes $resp.Content -outPath $localPng
                    $sysCoverItem.GetFolder.CopyHere($localPng, 16)
                    Start-Sleep -Milliseconds 350
                    $existing[$pngName.ToLower()] = $true
                    Write-Host "  [OK] $sys/$stem"
                    $downloaded++
                    $ok = $true
                    break
                }
            } catch { }
        }
        if (-not $ok) {
            Write-Host "  [--] No cover found: $sys/$stem"
            $missing++
        }
    }
}
Remove-Item $tmpDir -Recurse -Force -ErrorAction SilentlyContinue
Write-Host ""
Write-Host "[Arcadia Covers] Done: $downloaded downloaded, $skipped already cached, $missing missing."
