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

foreach ($sys in $map.Keys) {
    $sysDir = Join-Path "$CardDrive\nzeus\games\roms" $sys
    if (-not (Test-Path $sysDir)) { continue }
    $coverDir = Join-Path "$CardDrive\nzeus\games\covers" $sys
    New-Item -ItemType Directory -Force -Path $coverDir | Out-Null
    $repo = $map[$sys]
    $missingRoms = New-Object System.Collections.Generic.List[object]

    Get-ChildItem -Path $sysDir -File | Where-Object { $romExts -contains $_.Extension.ToLower() } | ForEach-Object {
        $stem = [System.IO.Path]::GetFileNameWithoutExtension($_.Name)
        $outPng = Join-Path $coverDir ($stem + ".png")
        if (Test-Path -LiteralPath $outPng) {
            $skipped++
            return
        }
        $missingRoms.Add([PSCustomObject]@{ Stem = $stem; OutPng = $outPng })
    }
    if ($missingRoms.Count -eq 0) { continue }

    Write-Host "[Arcadia Covers] Indexing $sys ($($missingRoms.Count) missing)..."
    $idx = Get-BoxArtIndex $repo
    foreach ($rm in $missingRoms) {
        $matchName = Find-IndexedCover $idx $rm.Stem
        $jobs.Add([PSCustomObject]@{ Sys = $sys; Repo = $repo; Stem = $rm.Stem; OutPng = $rm.OutPng; Match = $matchName; HasIndex = ($null -ne $idx) })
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

    $candidates = New-Object System.Collections.Generic.List[string]
    if ($job.Match) {
        $candidates.Add($job.Match)
    } elseif ($job.HasIndex) {
        # Index loaded cleanly and this title had no match (e.g. custom ROM hack) - skip wasted 404 probes.
        return "MISS|$($job.Sys)/$($job.Stem)"
    } else {
        $safe = ($job.Stem -replace '\s*#\s*[A-Za-z0-9+_-]+\s*$', '') -replace '[&\*/:`"<>?\\|]', '_'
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
        $clean = ($noNum -replace '\s*\[[^\]]*\]\s*', ' ' -replace '\s*\([^)]*\)\s*', ' ' -replace '\s+', ' ').Trim()
        if ($clean -and $clean -ne $noNum) {
            $candidates.Add("$clean (USA)")
            $candidates.Add("$clean (USA, Europe)")
            $candidates.Add("$clean (USA, Australia)")
            $candidates.Add("$clean (Europe)")
            $candidates.Add("$clean (Japan)")
        }
        $squash = ($clean -replace 'Fire Red', 'FireRed' -replace 'Leaf Green', 'LeafGreen')
        if ($squash -ne $clean) {
            $candidates.Add("$squash (USA)")
            $candidates.Add("$squash (USA, Europe)")
            $candidates.Add("$squash Version (USA)")
        }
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
