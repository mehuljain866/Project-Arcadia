# fetch-covers.ps1 - Automatically downloads accurate box-art covers for ROMs on an Arcadia OS SD card.
# Uses Libretro Thumbnails (no API key required) and saves 200x200 PNGs to <card>\nzeus\games\covers\<system>\.
param(
    [string]$CardDrive = ""
)
$ErrorActionPreference = "Continue"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
Add-Type -AssemblyName System.Drawing

if (-not $CardDrive) {
    $vols = Get-Volume | Where-Object { $_.DriveType -eq 'Removable' -and $_.DriveLetter }
    foreach ($v in $vols) {
        if (Test-Path "$($v.DriveLetter):\nzeus\games\roms") {
            $CardDrive = "$($v.DriveLetter):"
            break
        }
    }
}
if (-not $CardDrive -or -not (Test-Path "$CardDrive\nzeus\games\roms")) {
    Write-Host "[Arcadia Covers] No Arcadia OS SD card with ROMs found."
    exit 0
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
$downloaded = 0
$skipped = 0
$missing = 0

function Save-SquareCover([byte[]]$bytes, [string]$outPath) {
    $ms = New-Object System.IO.MemoryStream(,$bytes)
    $img = [System.Drawing.Image]::FromStream($ms)
    $size = 200
    $bmp = New-Object System.Drawing.Bitmap($size, $size)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    # Center-crop to square so cover fills Switch tile cleanly
    $srcMin = [Math]::Min($img.Width, $img.Height)
    $sx = [int](($img.Width - $srcMin) / 2)
    $sy = [int](($img.Height - $srcMin) / 2)
    $srcRect = New-Object System.Drawing.Rectangle($sx, $sy, $srcMin, $srcMin)
    $dstRect = New-Object System.Drawing.Rectangle(0, 0, $size, $size)
    $g.DrawImage($img, $dstRect, $srcRect, [System.Drawing.GraphicsUnit]::Pixel)
    $g.Dispose()
    $img.Dispose()
    $ms.Dispose()
    $bmp.Save($outPath, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

foreach ($sys in $map.Keys) {
    $sysDir = Join-Path "$CardDrive\nzeus\games\roms" $sys
    if (-not (Test-Path $sysDir)) { continue }
    $coverDir = Join-Path "$CardDrive\nzeus\games\covers" $sys
    New-Item -ItemType Directory -Force -Path $coverDir | Out-Null
    $repo = $map[$sys]

    Get-ChildItem -Path $sysDir -File | Where-Object { $romExts -contains $_.Extension.ToLower() } | ForEach-Object {
        $stem = [System.IO.Path]::GetFileNameWithoutExtension($_.Name)
        $outPng = Join-Path $coverDir ($stem + ".png")
        if (Test-Path -LiteralPath $outPng) {
            $skipped++
            return
        }
        # Libretro forbids &*/:`"<>?\| in thumbnail filenames (replaced with _)
        $safe = $stem -replace '[&\*/:`"<>?\\|]', '_'
        # Try exact name, then name without leading "1234 - " or "[tag]_" prefix, then "(USA)" variants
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
        # Handle common ROM naming variants (Fire Red -> FireRed, Leaf Green -> LeafGreen, SGB/GBC Enhanced)
        $squash = ($clean -replace 'Fire Red', 'FireRed' -replace 'Leaf Green', 'LeafGreen')
        if ($squash -ne $clean) {
            $candidates.Add("$squash (USA)")
            $candidates.Add("$squash (USA, Europe)")
            $candidates.Add("$squash Version (USA)")
            $candidates.Add("$squash Version (USA, Europe)")
        }
        if ($clean -match 'Fire\s*Red') {
            $candidates.Add("Pokemon - FireRed Version (USA)")
            $candidates.Add("Pokemon - FireRed Version (USA, Europe)")
        }
        if ($clean -match 'Pokemon - Yellow') {
            $candidates.Add("Pokemon - Yellow Version - Special Pikachu Edition (USA, Europe) (CGB+SGB Enhanced)")
            $candidates.Add("Pokemon - Yellow Version - Special Pikachu Edition (USA, Europe) (GBC,SGB Enhanced)")
        }

        $ok = $false
        foreach ($cand in ($candidates | Select-Object -Unique)) {
            $enc = [Uri]::EscapeDataString($cand)
            $url = "https://raw.githubusercontent.com/libretro-thumbnails/$repo/master/Named_Boxarts/$enc.png"
            try {
                $resp = Invoke-WebRequest -Uri $url -UseBasicParsing -TimeoutSec 10 -ErrorAction Stop
                if ($resp.StatusCode -eq 200 -and $resp.Content.Length -gt 1024) {
                    Save-SquareCover -bytes $resp.Content -outPath $outPng
                    Write-Host "  [OK] $sys/$stem"
                    $downloaded++
                    $ok = $true
                    break
                }
            } catch {
                # Try next candidate
            }
        }
        if (-not $ok) {
            Write-Host "  [--] No cover found: $sys/$stem"
            $missing++
        }
    }
}

Write-Host ""
Write-Host "[Arcadia Covers] Done: $downloaded downloaded, $skipped already cached, $missing missing."
