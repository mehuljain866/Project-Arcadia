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
    "gba"          = "Nintendo_-_Game_Boy_Advance"
    "gbc"          = "Nintendo_-_Game_Boy_Color"
    "gb"           = "Nintendo_-_Game_Boy"
    "nes"          = "Nintendo_-_Nintendo_Entertainment_System"
    "snes"         = "Nintendo_-_Super_Nintendo_Entertainment_System"
    "megadrive"    = "Sega_-_Mega_Drive_-_Genesis"
    "psx"          = "Sony_-_PlayStation"
    "mastersystem" = "Sega_-_Master_System_-_Mark_III"
    "gamegear"     = "Sega_-_Game_Gear"
    "pce"          = "NEC_-_PC_Engine_-_TurboGrafx_16"
    "atari2600"    = "Atari_-_2600"
    "atari7800"    = "Atari_-_7800"
    "wonderswan"   = "Bandai_-_WonderSwan_Color"
    "n64"          = "Nintendo_-_Nintendo_64"
    "nds"          = "Nintendo_-_Nintendo_DS"
    "dreamcast"    = "Sega_-_Dreamcast"
    "psp"          = "Sony_-_PlayStation_Portable"
    "sega32x"      = "Sega_-_32X"
}
$romExts = @(".gba",".gbc",".gb",".nes",".sfc",".smc",".md",".bin",".gen",".chd",".pbp",".cue",".iso",".cso",".cdi",".gdi",".nds",".z64",".n64",".v64",".sms",".gg",".pce",".a26",".a78",".ws",".wsc",".32x",".zip")
$tmpDir = Join-Path $env:TEMP "arcadia_usb_covers"
New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null
$downloaded = 0; $skipped = 0; $missing = 0

function Get-NormKey([string]$s) {
    $t = $s -replace '^\d+\s*-\s*', ''
    $t = $t -replace '\s*#\s*[A-Za-z0-9+_-]+\s*$', ''
    $t = $t -replace '\[[^\]]*\]', ' '
    $t = $t -replace '\([^)]*\)', ' '
    $t = $t.ToLowerInvariant()
    $t = $t -replace '\biii\b', '3' -replace '\bii\b', '2' -replace '\biv\b', '4' -replace '\bvi\b', '6' -replace '\bvii\b', '7' -replace '\bviii\b', '8' -replace '\bv\b', '5' -replace '\bi\b', '1'
    $t = $t -replace '\bfire\s*red\b', 'firered' -replace '\bleaf\s*green\b', 'leafgreen'
    $t = $t -replace '\b20(\d\d)\b', '$1'
    $t = $t -replace '[&+]', ' and '
    $t = $t -replace '[^a-z0-9]+', ' '
    return ($t -replace '\s+', ' ').Trim()
}

function Get-RegionPref([string]$raw) {
    if ($raw -match '\((?:USA|U)(?:,|\))') { return 'usa' }
    if ($raw -match '\((?:Europe|E)(?:,|\))') { return 'europe' }
    if ($raw -match '\((?:Italy|I)(?:,|\))') { return 'italy' }
    if ($raw -match '\((?:Japan|J)(?:,|\))') { return 'japan' }
    if ($raw -match '\((?:France|F)(?:,|\))') { return 'france' }
    if ($raw -match '\((?:Germany|G|De)(?:,|\))') { return 'germany' }
    if ($raw -match '\((?:Spain|S|Es)(?:,|\))') { return 'spain' }
    return ''
}

function Get-BoxScore([string]$boxName, [string]$pref) {
    $s = 0
    $b = $boxName.ToLowerInvariant()
    if ($pref -and $b -match "\([^)]*$pref") { $s += 50 }
    if ($b -match '\(usa\)') { $s += 20 }
    elseif ($b -match '\(usa, europe\)') { $s += 18 }
    elseif ($b -match '\(usa,') { $s += 16 }
    elseif ($b -match '\(europe\)') { $s += 14 }
    elseif ($b -match '\(world\)') { $s += 12 }
    elseif ($b -match '\(italy\)') { $s += 10 }
    elseif ($b -match '\(japan\)') { $s += 8 }
    if ($b -match '\[') { $s -= 12 }
    if ($b -match 'virtual console|beta|proto|demo|sample|kiosk|alt|rev \d') { $s -= 15 }
    $s -= [int]($boxName.Length / 20)
    return $s
}

function Get-BoxArtIndex([string]$repo) {
    $cacheDir = Join-Path $env:TEMP "arcadia-cover-index"
    New-Item -ItemType Directory -Force -Path $cacheDir | Out-Null
    $cacheFile = Join-Path $cacheDir ($repo + ".txt")
    $names = $null
    if ((Test-Path -LiteralPath $cacheFile) -and ((Get-Item -LiteralPath $cacheFile).LastWriteTime -gt (Get-Date).AddDays(-7))) {
        $names = @(Get-Content -LiteralPath $cacheFile -Encoding UTF8 | Where-Object { $_ })
    }
    if (-not $names -or $names.Count -eq 0) {
        try {
            $treeUrl = "https://api.github.com/repos/libretro-thumbnails/$repo/git/trees/master:Named_Boxarts"
            $resp = Invoke-WebRequest -Uri $treeUrl -UseBasicParsing -TimeoutSec 20 -Headers @{ "User-Agent" = "Project-Arcadia-Covers/2.3" } -ErrorAction Stop
            $json = $resp.Content | ConvertFrom-Json
            $names = @(($json.tree | Where-Object { $_.path -like '*.png' }) | ForEach-Object { [System.IO.Path]::GetFileNameWithoutExtension($_.path) })
            if ($names.Count -gt 0) {
                Set-Content -LiteralPath $cacheFile -Value $names -Encoding UTF8
            }
        } catch {
            return $null
        }
    }
    $exact = @{}
    $loose = @{}
    foreach ($n in $names) {
        $k = Get-NormKey $n
        if (-not $k) { continue }
        if (-not $exact.ContainsKey($k)) { $exact[$k] = New-Object System.Collections.Generic.List[string] }
        $exact[$k].Add($n)
        $kNoAnd = ($k -replace '\band\b', '' -replace '\s+', ' ').Trim()
        if ($kNoAnd -and $kNoAnd -ne $k) {
            if (-not $exact.ContainsKey($kNoAnd)) { $exact[$kNoAnd] = New-Object System.Collections.Generic.List[string] }
            $exact[$kNoAnd].Add($n)
        }
        $kLoose = ($k -replace '\b(advance|soccer|version|edition)\b', '' -replace '\s+', ' ').Trim()
        if ($kLoose) {
            if (-not $loose.ContainsKey($kLoose)) { $loose[$kLoose] = New-Object System.Collections.Generic.List[string] }
            $loose[$kLoose].Add($n)
        }
    }
    return @{ Exact = $exact; Loose = $loose }
}

function Find-IndexedCover($index, [string]$stem) {
    if (-not $index) { return $null }
    $pref = Get-RegionPref $stem
    $k = Get-NormKey $stem
    $kNoAnd = ($k -replace '\band\b', '' -replace '\s+', ' ').Trim()
    $kLoose = ($k -replace '\b(advance|soccer|version|edition)\b', '' -replace '\s+', ' ').Trim()
    $hits = $null
    if ($index.Exact.ContainsKey($k)) { $hits = $index.Exact[$k] }
    elseif ($index.Exact.ContainsKey($kNoAnd)) { $hits = $index.Exact[$kNoAnd] }
    elseif ($index.Loose.ContainsKey($kLoose)) { $hits = $index.Loose[$kLoose] }
    if (-not $hits) { return $null }
    return ($hits | Sort-Object -Descending { Get-BoxScore $_ $pref } | Select-Object -First 1)
}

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

Write-Host "[Arcadia Covers] Scanning '$($dev.Name)' over USB for missing covers..."
$jobs = New-Object System.Collections.Generic.List[object]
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

$sysMissing = New-Object System.Collections.Generic.List[object]
    foreach ($ri in $sysItem.GetFolder.Items()) {
        $ext = [System.IO.Path]::GetExtension($ri.Name).ToLower()
        if ($romExts -notcontains $ext) { continue }
        $stem = [System.IO.Path]::GetFileNameWithoutExtension($ri.Name)
        $pngName = "$stem.png"
        if ($existing.ContainsKey($pngName.ToLower())) {
            $skipped++
            continue
        }
        $sysMissing.Add([PSCustomObject]@{ Stem = $stem; PngName = $pngName })
    }
    if ($sysMissing.Count -eq 0) { continue }
    Write-Host "[Arcadia Covers] Indexing $sys ($($sysMissing.Count) missing)..."
    $idx = Get-BoxArtIndex $repo
    foreach ($rm in $sysMissing) {
        $matchName = Find-IndexedCover $idx $rm.Stem
        $jobs.Add([PSCustomObject]@{ Sys = $sys; Repo = $repo; Stem = $rm.Stem; PngName = $rm.PngName; SysCoverItem = $sysCoverItem; Existing = $existing; Match = $matchName; HasIndex = ($null -ne $idx) })
    }
}

$total = $jobs.Count
Write-Host "[Arcadia Covers] Found $total missing cover(s) ($skipped already cached)."
if ($total -eq 0) {
    Write-Host ""
    Write-Host "[Arcadia Covers] Done: 0 downloaded, $skipped already cached, 0 missing."
    exit 0
}

$showUiProg = $false
try { $showUiProg = -not [Console]::IsOutputRedirected } catch {}
$done = 0
foreach ($job in $jobs) {
    $sys = $job.Sys; $repo = $job.Repo; $stem = $job.Stem; $pngName = $job.PngName
    $sysCoverItem = $job.SysCoverItem; $existing = $job.Existing
    $candidates = New-Object System.Collections.Generic.List[string]
    if ($job.Match) {
        $candidates.Add($job.Match)
    } elseif ($job.HasIndex) {
        $candidates = $null
    } else {
        $safe = ($stem -replace '\s*#\s*[A-Za-z0-9+_-]+\s*$', '') -replace '[&\*/:`"<>?\\|]', '_'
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
        $clean = ($noNum -replace '\s*\[[^\]]*\]\s*', ' ' -replace '\s*\([^)]*\)\s*', ' ' -replace '\s+', ' ').Trim()
        if ($clean -and $clean -ne $noNum) {
            $candidates.Add("$clean (USA)")
            $candidates.Add("$clean (USA, Europe)")
            $candidates.Add("$clean (USA, Australia)")
            $candidates.Add("$clean (Europe)")
            $candidates.Add("$clean (Japan)")
        }
    }

    $ok = $false
    if ($candidates) {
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
                    $downloaded++
                    $ok = $true
                    break
                }
            } catch { }
        }
    }
    $done++
    if ($ok) {
        Write-Host "  [OK $done/$total] $sys/$stem"
    } else {
        Write-Host "  [-- $done/$total] No cover: $sys/$stem"
        $missing++
    }
    if ($showUiProg -and $total -gt 0) {
        $pct = [int](($done * 100) / $total)
        Write-Progress -Activity "Arcadia Covers (USB)" -Status "$done / $total ($pct%) - $sys/$stem" -PercentComplete $pct
    }
}
if ($showUiProg) { Write-Progress -Activity "Arcadia Covers (USB)" -Completed }
Remove-Item $tmpDir -Recurse -Force -ErrorAction SilentlyContinue
Write-Host ""
Write-Host "[Arcadia Covers] Done: $downloaded downloaded, $skipped already cached, $missing missing."
