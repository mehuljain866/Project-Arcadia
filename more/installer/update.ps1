# update.ps1 - Safe in-place OS updater for existing Arcadia OS SD cards.
# Updates ONLY nzeus\nzroot.img (and nzeus\VERSION).
# Preserves EVERYTHING else:
#   - nzeus\nzdata.img  (emulators, cores, saves, save states, settings)
#   - nzeus\games\      (all ROMs and cover art)
#   - nzeus\videos\     (all videos)
#   - pictures\         (all photos and screenshots)
#   - nzeus\backup\     (stock console backup)
$ErrorActionPreference = "Stop"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

# Unlocking/closing the R36S scrambled boot sector requires Administrator rights once.
$me = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
if (-not $me.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell -Verb RunAs -ArgumentList @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$PSCommandPath`"")
    exit
}

Import-Module (Join-Path $here "ArcadiaCard.psm1") -Force

$RepoOwner = "mehuljain866"
$RepoName  = "Project-Arcadia"
$ApiUrl    = "https://api.github.com/repos/$RepoOwner/$RepoName/releases/latest"
$RawBase   = "https://raw.githubusercontent.com/$RepoOwner/$RepoName/main"

$releaseRoot = Split-Path -Parent $here
if (-not (Test-Path (Join-Path $releaseRoot "card"))) { $releaseRoot = Split-Path -Parent $releaseRoot }
$localImg = Join-Path $releaseRoot "card\nzeus\nzroot.img"

function Finish([string]$text) {
    # Always close & re-scramble sector 0 BEFORE pausing for Enter, so clicking
    # the window X button after reading this message can never leave the card open.
    if ($script:openedCard -and $script:card) {
        try {
            Close-R36sCard -Number $script:card.Number
            $script:openedCard = $false
        } catch {
            Write-Host ""
            Write-Host ("WARNING: Could not close the SD card automatically ({0})." -f $_.Exception.Message)
            Write-Host "Close any File Explorer windows and run CLOSE-CARD.bat before unplugging!"
        }
    }
    Write-Host ""
    Write-Host $text
    Write-Host ""
    Read-Host "Press Enter to close" | Out-Null
    exit
}

function Get-FileSha256([string]$path) {
    return (Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash.ToLower()
}

function Copy-WithProgress([string]$from, [string]$to) {
    $fi = Get-Item -LiteralPath $from
    $total = $fi.Length
    $leaf = Split-Path -Leaf $to
    $in = [IO.File]::OpenRead($from)
    $out = [IO.File]::Create($to)
    $buf = New-Object byte[] (4 * 1024 * 1024)
    $copied = [long]0
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $lastPct = -1
    try {
        while (($n = $in.Read($buf, 0, $buf.Length)) -gt 0) {
            $out.Write($buf, 0, $n)
            $copied += $n
            $pct = [int](($copied * 100) / $total)
            if ($pct -ne $lastPct -or $copied -eq $total) {
                $lastPct = $pct
                $sec = [Math]::Max($sw.Elapsed.TotalSeconds, 0.05)
                $mbps = ($copied / 1MB) / $sec
                $bars = [int](($pct * 24) / 100)
                $bar = ("#" * $bars) + ("-" * (24 - $bars))
                Write-Host -NoNewline ("`r  {0} [{1}] {2,3}%  ({3:N0}/{4:N0} MB @ {5:N1} MB/s)   " -f $leaf, $bar, $pct, ($copied / 1MB), ($total / 1MB), $mbps)
                Write-Progress -Activity "Writing $leaf to SD card" -Status ("{0}% ({1:N0}/{2:N0} MB @ {3:N1} MB/s)" -f $pct, ($copied / 1MB), ($total / 1MB), $mbps) -PercentComplete $pct
            }
        }
        Write-Host ""
        Write-Progress -Activity "Writing $leaf to SD card" -Completed
    } finally {
        $out.Dispose()
        $in.Dispose()
    }
}

$openedCard = $false
$card = $null
$tmpDir = Join-Path $env:TEMP ("arcadia-update-" + [Guid]::NewGuid().ToString("N").Substring(0, 8))

try {
    # 1. Detect R36S / Arcadia OS SD card
    $cards = @(Get-R36sCards)
    if ($cards.Count -eq 0) {
        Finish "No R36S / Arcadia OS SD card found. Plug in your SD card and run update.bat again."
    }
    if ($cards.Count -eq 1) {
        $card = $cards[0]
    } else {
        Write-Host "More than one R36S card is plugged in:"
        for ($i = 0; $i -lt $cards.Count; $i++) {
            Write-Host ("  {0}. {1}, {2:N1} GB" -f ($i + 1), $cards[$i].FriendlyName, ($cards[$i].SizeBytes / 1GB))
        }
        $pick = Read-Host "Type the number of the card to update"
        if (-not ($pick -match '^[0-9]+$') -or [int]$pick -lt 1 -or [int]$pick -gt $cards.Count) {
            Finish "No card chosen. Nothing was changed."
        }
        $card = $cards[[int]$pick - 1]
    }

    # 2. Check latest version and nzroot.img download URL from GitHub Releases
    Write-Host ""
    Write-Host "Checking GitHub for the latest Project Arcadia release..."
    $sourceImg = $null
    $downloadedTemp = $false
    $targetVersion = ""
    $expectedSha = ""
    $assetIsGz = $false
    $downloadUrl = $null

    function Fetch-UrlText([string]$url, [int]$timeoutSec = 20) {
        if (Get-Command curl.exe -ErrorAction SilentlyContinue) {
            for ($try = 1; $try -le 3; $try++) {
                $out = & curl.exe -4 -fsSL --connect-timeout $timeoutSec --max-time ($timeoutSec + 25) -H "User-Agent: Arcadia-Updater" "$url" 2>$null
                if ($LASTEXITCODE -eq 0 -and $out) { return ($out -join "`n") }
                Start-Sleep -Seconds (2 * $try)
            }
        }
        $resp = Invoke-WebRequest -Uri $url -Headers @{ "User-Agent" = "Arcadia-Updater" } -UseBasicParsing -TimeoutSec $timeoutSec
        if ($resp.Content -is [byte[]]) { return [System.Text.Encoding]::UTF8.GetString($resp.Content) }
        return [string]$resp.Content
    }

    $osTagHint = ""
    try {
        $vJsonText = Fetch-UrlText "$RawBase/more/version.json" 12
        $vObj = $vJsonText | ConvertFrom-Json
        if ($vObj.os_tag) { $osTagHint = "$($vObj.os_tag)".Trim() }
        if ($vObj.os_sha256) { $expectedSha = "$($vObj.os_sha256)".Trim().ToLower() }
    } catch { }

    $apiUrls = @($ApiUrl)
    if ($osTagHint) {
        $apiUrls = @("https://api.github.com/repos/$RepoOwner/$RepoName/releases/tags/$osTagHint", $ApiUrl)
    }

    try {
        $rel = $null
        $asset = $null
        $sumAsset = $null
        foreach ($tryUrl in $apiUrls) {
            try {
                $relJson = Fetch-UrlText $tryUrl 20
                $candRel = $relJson | ConvertFrom-Json
                $candAsset = $candRel.assets | Where-Object { $_.name -eq "nzroot.img.gz" -or $_.name -eq "nzroot.img" } | Select-Object -First 1
                if ($candAsset) {
                    $rel = $candRel
                    $asset = $candAsset
                    $sumAsset = $candRel.assets | Where-Object { $_.name -eq "nzroot.img.sha256" -or $_.name -eq "SHA256SUMS" } | Select-Object -First 1
                    break
                } elseif (-not $rel) {
                    $rel = $candRel
                }
            } catch { }
        }
        if (-not $rel) { throw "No GitHub release metadata returned." }
        $targetVersion = "$($rel.tag_name)".Trim()
        # Only trust version.json's os_sha256 hint when it matches this exact release tag
        if ($osTagHint -and $targetVersion -ne $osTagHint) {
            $expectedSha = ""
        }
        if ($asset) {
            $assetIsGz = ($asset.name -like "*.gz")
            $downloadUrl = $asset.browser_download_url
            Write-Host ("Latest OS release: {0}  ({1}: {2:N0} MB)" -f $targetVersion, $asset.name, ($asset.size / 1MB))
            if ($sumAsset) {
                try {
                    $sumText = Fetch-UrlText $sumAsset.browser_download_url 20
                    if ($sumText -match '([0-9a-fA-F]{64}).*nzroot\.img') {
                        $expectedSha = $Matches[1].ToLower()
                    } elseif ($sumText -match '^([0-9a-fA-F]{64})\s*$') {
                        $expectedSha = $Matches[1].ToLower()
                    }
                } catch {
                    Write-Host "Note: Could not fetch release checksum file ($($_.Exception.Message))."
                }
            }
        } else {
            $assetIsGz = $false
            Write-Host "Note: Release $targetVersion does not have an nzroot.img / nzroot.img.gz asset attached."
        }
    } catch {
        Write-Host "GitHub API timed out ($($_.Exception.Message)). Trying direct release link..."
        $fallbackTag = if ($osTagHint) { "download/$osTagHint" } else { "latest/download" }
        $directGz  = "https://github.com/$RepoOwner/$RepoName/releases/$fallbackTag/nzroot.img.gz"
        $directSha = "https://github.com/$RepoOwner/$RepoName/releases/$fallbackTag/nzroot.img.sha256"
        try {
            $sumText = Fetch-UrlText $directSha 20
            if ($sumText -match '([0-9a-fA-F]{64})') { $expectedSha = $Matches[1].ToLower() }
            $downloadUrl = $directGz
            $assetIsGz = $true
            if (-not $targetVersion) { $targetVersion = if ($osTagHint) { $osTagHint } else { "latest" } }
        } catch {
            Write-Host "Could not reach GitHub Releases ($($_.Exception.Message))."
        }
    }

    if (-not $downloadUrl -and -not (Test-Path -LiteralPath $localImg)) {
        $hint = if ($releaseRoot -notmatch '\\AppData\\Local$') {
            "Or place nzroot.img in:`n  $localImg`nand run update.bat again."
        } else {
            "Check your internet connection and try again, or download nzroot.img.gz manually from:`n  https://github.com/$RepoOwner/$RepoName/releases/latest"
        }
        Finish ("Could not download nzroot.img from GitHub Releases.`n$hint")
    }

    if ($downloadUrl -and ($expectedSha -notmatch '^[0-9a-f]{64}$')) {
        Finish "Refusing to download OS update without a verified SHA-256 checksum. Try again later or check your internet connection."
    }

    # 3. Open the card to check installed version and confirm it is an existing Arcadia OS card
    $drive = Open-R36sCard -Number $card.Number
    $openedCard = $true
    $nzDir = Join-Path $drive "nzeus"
    $cardImg = Join-Path $nzDir "nzroot.img"
    if (-not (Test-Path -LiteralPath $cardImg)) {
        Finish "This card does not have Arcadia OS installed yet (nzeus\nzroot.img missing). Use install.bat or install-new-card.bat for a first-time install."
    }

    $verFile = Join-Path $nzDir "VERSION"
    $curVer = if (Test-Path -LiteralPath $verFile) { (Get-Content -LiteralPath $verFile -Raw).Trim() } else { "unknown" }
    if (-not $targetVersion) {
        $localVerFile = Join-Path $releaseRoot "card\nzeus\VERSION"
        $targetVersion = if (Test-Path -LiteralPath $localVerFile) { (Get-Content -LiteralPath $localVerFile -Raw).Trim() } else { "local" }
    }

    Write-Host ""
    Write-Host ("Card found:       {0}, {1:N1} GB ({2})" -f $card.FriendlyName, ($card.SizeBytes / 1GB), $drive)
    Write-Host ("Installed OS:     {0}" -f $curVer)
    Write-Host ("Latest release:   {0}" -f $targetVersion)
    Write-Host ("Source:           {0}" -f $(if ($downloadUrl) { "GitHub Release download" } else { "Local card\nzeus\nzroot.img" }))

    # Compare installed version AND checksum (when published) so we skip unnecessary downloads!
    $alreadyCurrent = $false
    if ($expectedSha) {
        Write-Host "Checking installed OS checksum on SD card..."
        $installedSha = Get-FileSha256 $cardImg
        if ($installedSha -eq $expectedSha) {
            $alreadyCurrent = $true
        }
    } elseif ($curVer -and $targetVersion -and ($curVer -eq $targetVersion)) {
        $alreadyCurrent = $true
    }

    if ($alreadyCurrent) {
        Write-Host ""
        Write-Host ("Your Arcadia OS is already up to date ({0})!" -f $curVer)
        $force = Read-Host "Press Enter to close, or type R to re-download and repair the OS (keeps all data)"
        if ($force -ne "R" -and $force -ne "r") {
            Finish "No update needed. All games, saves, videos, and photos remain untouched."
        }
    } else {
        Write-Host ""
        Write-Host "KEPT SAFE (never touched):"
        Write-Host "  - Games, ROMs, and cover art (nzeus\games\)"
        Write-Host "  - Saves, save states, emulators, settings (nzeus\nzdata.img)"
        Write-Host "  - Videos (nzeus\videos\)"
        Write-Host "  - Photos and screenshots (pictures\)"
        Write-Host ""
        $ok = Read-Host "Type Y and press Enter to update ONLY the OS (nzroot.img)"
        if ($ok -ne "Y" -and $ok -ne "y") {
            Finish "Cancelled. Nothing on your SD card was changed."
        }
    }

    # 4. Download nzroot.img (or nzroot.img.gz) into temp folder
    if ($downloadUrl) {
        New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null
        $sourceImg = Join-Path $tmpDir "nzroot.img"
        $downloadedTemp = $true
        Write-Host ""
        if ($assetIsGz) {
            $gzPath = Join-Path $tmpDir "nzroot.img.gz"
            Write-Host "Downloading latest nzroot.img.gz from GitHub..."
            & curl.exe -4 -fL --retry 5 --retry-delay 3 --connect-timeout 20 -C - --progress-bar -o "$gzPath" "$downloadUrl"
            if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $gzPath)) {
                throw "Download failed (curl exit $LASTEXITCODE)."
            }
            Write-Host "Decompressing nzroot.img.gz..."
            $gin = [IO.File]::OpenRead($gzPath)
            $gzTotal = [Math]::Max(1L, $gin.Length)
            $gzs = New-Object IO.Compression.GZipStream($gin, [IO.Compression.CompressionMode]::Decompress)
            $gout = [IO.File]::Create($sourceImg)
            $gLastPct = -1
            try {
                $gbuf = New-Object byte[] (4 * 1024 * 1024)
                while (($gn = $gzs.Read($gbuf, 0, $gbuf.Length)) -gt 0) {
                    $gout.Write($gbuf, 0, $gn)
                    $gpct = [int][Math]::Min(100, ($gin.Position * 100) / $gzTotal)
                    if ($gpct -ne $gLastPct) {
                        $gLastPct = $gpct
                        $gbars = [int](($gpct * 24) / 100)
                        $gbar = ("#" * $gbars) + ("-" * (24 - $gbars))
                        Write-Host -NoNewline ("`r  Extract [{0}] {1,3}%  ({2:N0} MB out)   " -f $gbar, $gpct, ($gout.Length / 1MB))
                        Write-Progress -Activity "Decompressing nzroot.img.gz" -Status ("{0}% ({1:N0} MB extracted)" -f $gpct, ($gout.Length / 1MB)) -PercentComplete $gpct
                    }
                }
                Write-Host ""
                Write-Progress -Activity "Decompressing nzroot.img.gz" -Completed
            } finally {
                $gout.Dispose(); $gzs.Dispose(); $gin.Dispose()
            }
            Remove-Item -LiteralPath $gzPath -Force -ErrorAction SilentlyContinue
        } else {
            Write-Host "Downloading latest nzroot.img from GitHub..."
            & curl.exe -4 -fL --retry 5 --retry-delay 3 --connect-timeout 20 -C - --progress-bar -o "$sourceImg" "$downloadUrl"
            if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $sourceImg)) {
                throw "Download failed (curl exit $LASTEXITCODE)."
            }
        }
        $srcSize = (Get-Item -LiteralPath $sourceImg).Length
        if ($srcSize -lt 100MB) {
            throw "Downloaded nzroot.img is unexpectedly small ($srcSize bytes)."
        }
    } else {
        $sourceImg = $localImg
    }

    # 5. Verify source SHA-256 (required for every online download — fail closed!)
    Write-Host "Computing SHA-256 of update image..."
    Write-Progress -Activity "Verifying update image" -Status "Computing SHA-256 checksum..." -PercentComplete 50
    $srcSha = Get-FileSha256 $sourceImg
    Write-Progress -Activity "Verifying update image" -Completed
    if ($downloadUrl -and ($expectedSha -notmatch '^[0-9a-f]{64}$')) {
        throw "No verified SHA-256 checksum available for downloaded update image. Aborting without touching the SD card."
    }
    if ($expectedSha -and $srcSha -ne $expectedSha) {
        throw "Downloaded image SHA-256 mismatch! Expected $expectedSha, got $srcSha."
    }

    # 6. Check free space on card (writing nzroot.img.part alongside existing nzroot.img)
    $srcBytes = (Get-Item -LiteralPath $sourceImg).Length
    $driveLetter = $drive.TrimEnd('\').TrimEnd(':')
    $freeBytes = (Get-PSDrive -Name $driveLetter).Free
    $needBytes = $srcBytes + 64MB
    if ($freeBytes -lt $needBytes) {
        # Safe fallback: remind user to free temporary space on card so atomic .part swap works safely
        throw ("Not enough free space on SD card for safe atomic update. Free: {0:N1} GB, Needed: {1:N1} GB." -f ($freeBytes / 1GB), ($needBytes / 1GB))
    }

    # 7. Write nzroot.img.part with live progress bar, verify SHA-256, then atomically replace nzroot.img
    $partImg = "$cardImg.part"
    if (Test-Path -LiteralPath $partImg) { Remove-Item -LiteralPath $partImg -Force }
    Write-Host ""
    Write-Host "Copying updated OS image to SD card (don't unplug the card)..."
    Copy-WithProgress -from $sourceImg -to $partImg

    Write-Host "Verifying copied image on SD card (SHA-256)..."
    Write-Progress -Activity "Verifying SD card write" -Status "Computing SHA-256 of nzroot.img.part..." -PercentComplete 50
    $cardSha = Get-FileSha256 $partImg
    Write-Progress -Activity "Verifying SD card write" -Completed
    if ($cardSha -ne $srcSha) {
        Remove-Item -LiteralPath $partImg -Force -ErrorAction SilentlyContinue
        throw "Verification failed on SD card (card write mismatch). Your existing OS was NOT overwritten."
    }

    Move-Item -LiteralPath $partImg -Destination $cardImg -Force

    # Update VERSION file
    if ($targetVersion -and $targetVersion -ne "local") {
        [IO.File]::WriteAllText($verFile, "$targetVersion`n")
    }

    # Log the update cleanly
    $logFile = Join-Path $nzDir "install-log.txt"
    Add-Content -LiteralPath $logFile -Value ("{0:yyyy-MM-dd HH:mm:ss}  updated OS only to {1} (nzroot.img sha256={2}; games/saves/media preserved)" -f (Get-Date), $targetVersion, $srcSha.Substring(0, 12))

    # Optional: refresh local helper scripts silently when run from a folder with more\installer
    try {
        foreach ($helper in @("OPEN-CARD.bat", "CLOSE-CARD.bat", "sync-covers.bat", "FIX-CARD.bat", "collect-logs.bat")) {
            $dstHelper = Join-Path $releaseRoot $helper
            $dstTool   = Join-Path $releaseRoot "tools\$helper"
            if (Test-Path -LiteralPath $dstTool) {
                & curl.exe -fsSL "$RawBase/tools/$helper" -o $dstTool 2>$null
            } elseif (Test-Path -LiteralPath $dstHelper) {
                & curl.exe -fsSL "$RawBase/tools/$helper" -o $dstHelper 2>$null
            }
        }
    } catch { }

    Close-R36sCard -Number $card.Number
    $openedCard = $false
    Finish ("Done! Updated Project Arcadia OS from {0} to {1}.`nAll your ROMs, covers, saves, save states, videos, photos, and screenshots were kept untouched.`nYou can safely remove the SD card and boot your console." -f $curVer, $targetVersion)
} catch {
    Finish ("Update stopped safely: $($_.Exception.Message)`nYour existing games, saves, photos, and videos were not modified.")
} finally {
    if ($openedCard -and $card) {
        try { Close-R36sCard -Number $card.Number } catch { }
    }
    if ($downloadedTemp -and (Test-Path -LiteralPath $tmpDir)) {
        Remove-Item -LiteralPath $tmpDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}
