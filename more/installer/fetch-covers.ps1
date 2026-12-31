# fetch-covers.ps1 - Fast MULTITHREADED box-art cover fetcher for Project Arcadia SD cards.
# Uses 8 concurrent workers (RunspacePool + HttpClient keep-alive) & Libretro Thumbnails (no API key).
param(
    [string]$CardDrive = "",
    [int]$Threads = 8
)
$ErrorActionPreference = "Continue"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
[Net.ServicePointManager]::DefaultConnectionLimit = 16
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
$skipped = 0
$jobs = New-Object System.Collections.Generic.List[object]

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
        $jobs.Add([PSCustomObject]@{ Sys = $sys; Repo = $repo; Stem = $stem; OutPng = $outPng })
    }
}

$total = $jobs.Count
Write-Host "[Arcadia Covers] Found $total missing cover(s) ($skipped already cached). Using $Threads parallel workers..."
if ($total -eq 0) {
    Write-Host "[Arcadia Covers] Done: 0 downloaded, $skipped already cached, 0 missing."
    exit 0
}

$workerScript = {
    param($job)
    Add-Type -AssemblyName System.Drawing
    Add-Type -AssemblyName System.Net.Http
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

    $safe = $job.Stem -replace '[&\*/:`"<>?\\|]', '_'
    $candidates = New-Object System.Collections.Generic.List[string]
    $candidates.Add($safe)
    $noNum = ($safe -replace '^\d+\s*-\s*', '' -replace '^\[[^\]]+\][_\s-]*', '').Trim()
    $noNumSp = ($noNum -replace '_', ' ' -replace '\s+', ' ').Trim()
    if ($noNum -ne $safe) { $candidates.Add($noNum) }
    if ($noNumSp -and $noNumSp -ne $noNum) {
        $ti = [Globalization.CultureInfo]::InvariantCulture.TextInfo.ToTitleCase($noNumSp.ToLower())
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
    $squash = ($clean -replace 'Fire Red', 'FireRed' -replace 'Leaf Green', 'LeafGreen')
    if ($squash -ne $clean) {
        $candidates.Add("$squash (USA)")
        $candidates.Add("$squash (USA, Europe)")
        $candidates.Add("$squash Version (USA)")
    }

    $handler = New-Object System.Net.Http.HttpClientHandler
    $client = New-Object System.Net.Http.HttpClient($handler)
    $client.Timeout = [TimeSpan]::FromSeconds(8)
    $client.DefaultRequestHeaders.UserAgent.ParseAdd("Project-Arcadia-Covers/2.3")
    try {
        foreach ($cand in ($candidates | Select-Object -Unique)) {
            $enc = [Uri]::EscapeDataString($cand)
            $url = "https://raw.githubusercontent.com/libretro-thumbnails/$($job.Repo)/master/Named_Boxarts/$enc.png"
            try {
                $resp = $client.GetAsync($url).GetAwaiter().GetResult()
                if ($resp.IsSuccessStatusCode) {
                    $bytes = $resp.Content.ReadAsByteArrayAsync().GetAwaiter().GetResult()
                    if ($bytes.Length -gt 1024) {
                        $ms = New-Object System.IO.MemoryStream(,$bytes)
                        $img = [System.Drawing.Image]::FromStream($ms)
                        $size = 200
                        $bmp = New-Object System.Drawing.Bitmap($size, $size)
                        $g = [System.Drawing.Graphics]::FromImage($bmp)
                        $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                        $srcMin = [Math]::Min($img.Width, $img.Height)
                        $sx = [int](($img.Width - $srcMin) / 2)
                        $sy = [int](($img.Height - $srcMin) / 2)
                        $g.DrawImage($img, (New-Object System.Drawing.Rectangle(0, 0, $size, $size)), (New-Object System.Drawing.Rectangle($sx, $sy, $srcMin, $srcMin)), [System.Drawing.GraphicsUnit]::Pixel)
                        $g.Dispose(); $img.Dispose(); $ms.Dispose()
                        $bmp.Save($job.OutPng, [System.Drawing.Imaging.ImageFormat]::Png)
                        $bmp.Dispose()
                        return "OK|$($job.Sys)/$($job.Stem)"
                    }
                }
            } catch {}
        }
        return "MISS|$($job.Sys)/$($job.Stem)"
    } finally {
        $client.Dispose()
        $handler.Dispose()
    }
}

$maxT = [Math]::Max(1, [Math]::Min(16, $Threads))
$pool = [RunspaceFactory]::CreateRunspacePool(1, $maxT)
$pool.Open()
$handles = New-Object System.Collections.Generic.List[object]

foreach ($j in $jobs) {
    $ps = [PowerShell]::Create()
    $ps.RunspacePool = $pool
    $null = $ps.AddScript($workerScript).AddArgument($j)
    $handles.Add([PSCustomObject]@{ PS = $ps; AR = $ps.BeginInvoke() })
}

$downloaded = 0
$missing = 0
$done = 0
$showUiProg = $false
try { $showUiProg = -not [Console]::IsOutputRedirected } catch {}
foreach ($h in $handles) {
    $res = ""
    try { $res = [string]($h.PS.EndInvoke($h.AR) | Select-Object -First 1) } catch { $res = "MISS|error" }
    $h.PS.Dispose()
    $done++
    if ($res.StartsWith("OK|")) {
        $downloaded++
        $label = $res.Substring(3)
        Write-Host "  [OK $done/$total] $label"
    } else {
        $missing++
        $label = $res.Substring(5)
        Write-Host "  [-- $done/$total] No cover: $label"
    }
    if ($showUiProg -and $total -gt 0) {
        $pct = [int](($done * 100) / $total)
        Write-Progress -Activity "Arcadia Covers ($maxT threads)" -Status "$done / $total ($pct%) - $label" -PercentComplete $pct
    }
}
if ($showUiProg) { Write-Progress -Activity "Arcadia Covers ($maxT threads)" -Completed }
$pool.Close()
$pool.Dispose()

Write-Host ""
Write-Host "[Arcadia Covers] Done: $downloaded downloaded, $skipped already cached, $missing missing ($maxT threads)."
