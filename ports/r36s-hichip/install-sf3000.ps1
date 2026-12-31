# install-sf3000.ps1 — EXPERIMENTAL spare-card installer for Data Frog SF3000 (HiChip HC16xx).
#
# Uses:
#   - Normal OPEN (unscrambled) FAT32 MBR (NEVER scrambles sector 0!)
#   - Plain unwrapped uImage files built from SiarheiVolkau/linux-hichip (sf3000_defconfig + sf3000.dts,
#     GC9503X 480x854 DSI rotation=90, 4KB pages, DRM fbdev emulation, nzeus-deck fatroot initramfs)
#   - Your SF3000 stock card's own cubegm\Bubbles.scr (read-only, stock card untouched)
#   - Project Arcadia v2.2 nzroot.img (with dynamic aspect-fit scaling for 854x480) & nzdata.img
#
# Usage:
#   powershell -NoProfile -ExecutionPolicy Bypass -File install-sf3000.ps1
#   (optional params for automated testing: -TargetRoot, -StockRoot, -WorkDir)
param(
    [string]$TargetRoot = "",
    [string]$StockRoot  = "",
    [string]$WorkDir    = ""
)
$ErrorActionPreference = "Stop"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$Repo         = "mehuljain866/Project-Arcadia"
$BootSfUrl    = "https://github.com/$Repo/releases/download/boot-sf3000-v2.2.3"
$RootGzUrl    = "https://github.com/$Repo/releases/download/v2.2/nzroot.img.gz"
$DataUrl      = "https://github.com/$Repo/releases/download/v2.0/nzdata.img"
$LogoUrl      = "https://github.com/$Repo/releases/download/boot-v2.1.5/xgame-logo.bmp"
$VerUrl       = "https://github.com/$Repo/releases/download/boot-v2.1.5/VERSION"

$ExpRootGzSha = "3a193a7aefefc401481035d120a92e1f1396288866fd5ed131e4a41947d19dd0"
$ExpRootSha   = "6a440aa232f5db3d3571df26b0ba4a4df777097da73b05a8facf961476df3ce7"
$ExpDataSha   = "d23a49458046f79661527e317b8378d2e0335299644125eff6ec633dd384f0e4"
$ExpLogoSha   = "7c5ea403a7fe29259c7298caaa6bf8bfd0a951f6bd98853c0300eaa3be8d3d2d"
$ExpVerSha    = "3a77df4590478c29555f95643f180260ad36d462dc2be4a5cc5eafde418ed494"

function Get-Sha([string]$p) { return (Get-FileHash -Algorithm SHA256 -LiteralPath $p).Hash.ToLower() }

function Test-UImageMagic([string]$p) {
    if (-not (Test-Path -LiteralPath $p)) { return $false }
    $b = New-Object byte[] 4
    $fs = [IO.File]::OpenRead($p)
    try { if ($fs.Read($b, 0, 4) -ne 4) { return $false } } finally { $fs.Close() }
    return ($b[0] -eq 0x27 -and $b[1] -eq 0x05 -and $b[2] -eq 0x19 -and $b[3] -eq 0x56)
}

function Test-FdtMagic([string]$p) {
    if (-not (Test-Path -LiteralPath $p)) { return $false }
    $b = New-Object byte[] 4
    $fs = [IO.File]::OpenRead($p)
    try { if ($fs.Read($b, 0, 4) -ne 4) { return $false } } finally { $fs.Close() }
    return ($b[0] -eq 0xD0 -and $b[1] -eq 0x0D -and $b[2] -eq 0xFE -and $b[3] -eq 0xED)
}

function Download-File([string]$url, [string]$dest) {
    if (Test-Path -LiteralPath $dest) { return }
    $leaf = Split-Path -Leaf $dest
    Write-Progress -Activity "Downloading Project Arcadia (SF3000 experimental)" -Status $leaf -PercentComplete -1
    Write-Host "  Downloading $leaf..."
    $curl = Get-Command curl.exe -ErrorAction SilentlyContinue
    if ($curl) {
        & $curl.Source -fSL --retry 2 --progress-bar -o "$dest.part" $url
        if ($LASTEXITCODE -ne 0) { throw "Download failed for $url (exit $LASTEXITCODE)" }
    } else {
        Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile "$dest.part"
    }
    Move-Item -LiteralPath "$dest.part" -Destination $dest -Force
    Write-Progress -Activity "Downloading Project Arcadia (SF3000 experimental)" -Completed
}

function Expand-Gzip([string]$gzPath, [string]$outPath) {
    $leaf = Split-Path -Leaf $gzPath
    $total = (Get-Item -LiteralPath $gzPath).Length
    Write-Host "  Decompressing $leaf..."
    $in = [IO.File]::OpenRead($gzPath)
    try {
        $gz = New-Object IO.Compression.GZipStream($in, [IO.Compression.CompressionMode]::Decompress)
        try {
            $out = [IO.File]::Create("$outPath.part")
            try {
                $buf = New-Object byte[] (1MB)
                while (($n = $gz.Read($buf, 0, $buf.Length)) -gt 0) {
                    $out.Write($buf, 0, $n)
                    $pct = if ($total -gt 0) { [int][math]::Min(100, ($in.Position * 100.0) / $total) } else { 0 }
                    Write-Progress -Activity "Decompressing $leaf" -Status "$pct%" -PercentComplete $pct
                }
            } finally { $out.Close() }
        } finally { $gz.Dispose() }
    } finally { $in.Close() }
    Write-Progress -Activity "Decompressing $leaf" -Completed
    Move-Item -LiteralPath "$outPath.part" -Destination $outPath -Force
}

function Copy-WithProgress([string]$src, [string]$dst) {
    $leaf = Split-Path -Leaf $dst
    $total = (Get-Item -LiteralPath $src).Length
    $in = [IO.File]::OpenRead($src)
    $out = [IO.File]::Create("$dst.part")
    try {
        $buf = New-Object byte[] (1MB)
        $done = 0L
        while (($n = $in.Read($buf, 0, $buf.Length)) -gt 0) {
            $out.Write($buf, 0, $n)
            $done += $n
            $pct = if ($total -gt 0) { [int][math]::Min(100, ($done * 100.0) / $total) } else { 100 }
            Write-Progress -Activity "Copying to SD card" -Status ("{0} ({1}%)" -f $leaf, $pct) -PercentComplete $pct
        }
    } finally {
        $out.Close()
        $in.Close()
    }
    Write-Progress -Activity "Copying to SD card" -Completed
}

Write-Host "============================================================"
Write-Host "  Project Arcadia — Data Frog SF3000 Installer (EXPERIMENTAL)"
Write-Host "  HiChip HC16xx | GC9503X 480x854 DSI | Plain uImage | Open MBR"
Write-Host "  WARNING: Awaiting first physical SF3000 hardware boot test."
Write-Host "  Always use a SPARE blank FAT32 SD card; keep your stock card safe."
Write-Host "============================================================"
Write-Host ""

if (-not $WorkDir) {
    $WorkDir = Join-Path $PSScriptRoot "arcadia-sf3000-cache"
}
New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null

# 1. Pick SPARE FAT32 target card (never modify stock card!)
if (-not $TargetRoot) {
    $drives = @(Get-CimInstance Win32_LogicalDisk -Filter "DriveType=2" | Where-Object { $_.FileSystem -eq "FAT32" })
    if ($drives.Count -eq 0) {
        throw "No removable FAT32 SD card found. Format a SPARE 8 GB+ SD card as FAT32 (normal MBR) first and re-run."
    }
    Write-Host "Removable FAT32 drives found:"
    for ($i = 0; $i -lt $drives.Count; $i++) {
        $d = $drives[$i]
        $gb = [math]::Round($d.Size / 1GB, 1)
        $fgb = [math]::Round($d.FreeSpace / 1GB, 1)
        Write-Host ("  [{0}] {1}\  ({2} GB total, {3} GB free, Label: {4})" -f ($i + 1), $d.DeviceID, $gb, $fgb, $d.VolumeName)
    }
    $sel = Read-Host "Pick the SPARE blank FAT32 SD card number to install onto"
    $idx = 0
    if (-not [int]::TryParse($sel, [ref]$idx) -or $idx -lt 1 -or $idx -gt $drives.Count) { throw "Invalid selection." }
    $TargetRoot = "$($drives[$idx - 1].DeviceID)\"
}
if (-not (Test-Path -LiteralPath $TargetRoot)) { throw "Target path not found: $TargetRoot" }

# Refuse to overwrite an existing stock card
if (Test-Path -LiteralPath (Join-Path $TargetRoot "cubegm\vmlinux.uImage")) {
    if (-not (Test-Path -LiteralPath (Join-Path $TargetRoot "nzeus\sf3000-card"))) {
        throw "Refusing to overwrite what looks like your STOCK card! Use a SPARE blank FAT32 SD card."
    }
}

# 2. Obtain stock SF3000 Bubbles.scr (read-only)
$boardSrc = ""
if ($StockRoot) {
    $boardSrc = Join-Path $StockRoot "cubegm\Bubbles.scr"
} else {
    Write-Host ""
    Write-Host "Now give the path to your original SF3000 stock card's Bubbles.scr (read-only, stock card stays untouched)."
    $inp = Read-Host "Enter path to stock card drive (e.g. E:\) or Bubbles.scr file"
    $inp = $inp.Trim('"').Trim()
    if (Test-Path -LiteralPath $inp -PathType Container) {
        $boardSrc = Join-Path $inp "cubegm\Bubbles.scr"
    } else {
        $boardSrc = $inp
    }
}
if (-not (Test-FdtMagic $boardSrc)) {
    throw "Invalid or missing Bubbles.scr ($boardSrc — expected D0 0D FE ED device tree magic). Nothing was changed."
}
Write-Host "[OK] Valid SF3000 Bubbles.scr: $boardSrc"

# 3. Ensure boot files & OS images are present and SHA-256 verified
$vmlinux = Join-Path $WorkDir "vmlinux.uImage"
$avp     = Join-Path $WorkDir "avp.uImage"
$logo    = Join-Path $WorkDir "xgame-logo.bmp"
$ver     = Join-Path $WorkDir "VERSION"
$sumsTxt = Join-Path $WorkDir "SHA256SUMS-sf3000"
$rootGz  = Join-Path $WorkDir "nzroot.img.gz"
$rootImg = Join-Path $WorkDir "nzroot.img"
$dataImg = Join-Path $WorkDir "nzdata.img"

Write-Host ""
Write-Host "Checking/downloading pinned files..."
Download-File "$BootSfUrl/SHA256SUMS"     $sumsTxt
Download-File "$BootSfUrl/vmlinux.uImage" $vmlinux
Download-File "$BootSfUrl/avp.uImage"     $avp
Download-File $LogoUrl                    $logo
Download-File $VerUrl                     $ver

if (-not (Test-UImageMagic $vmlinux)) { throw "vmlinux.uImage does not have plain uImage magic (27 05 19 56)!" }
if (-not (Test-UImageMagic $avp))     { throw "avp.uImage does not have plain uImage magic (27 05 19 56)!" }

$sums = Get-Content -LiteralPath $sumsTxt
foreach ($fn in @("vmlinux.uImage", "avp.uImage")) {
    $line = $sums | Where-Object { $_ -match "\s+$fn$" } | Select-Object -First 1
    if (-not $line) { throw "SHA256SUMS missing entry for $fn" }
    $exp = ($line -split '\s+')[0].ToLower()
    $got = Get-Sha (Join-Path $WorkDir $fn)
    if ($got -ne $exp) { throw "SHA-256 mismatch for $fn! got=$got exp=$exp" }
    Write-Host "[SHA OK] $fn"
}
if ((Get-Sha $logo) -ne $ExpLogoSha) { throw "SHA-256 mismatch for xgame-logo.bmp!" }
if ((Get-Sha $ver)  -ne $ExpVerSha)  { throw "SHA-256 mismatch for VERSION!" }

if (-not (Test-Path -LiteralPath $rootImg) -or (Get-Sha $rootImg) -ne $ExpRootSha) {
    Download-File $RootGzUrl $rootGz
    if ((Get-Sha $rootGz) -ne $ExpRootGzSha) { throw "SHA-256 mismatch for nzroot.img.gz!" }
    Expand-Gzip $rootGz $rootImg
    if ((Get-Sha $rootImg) -ne $ExpRootSha) { throw "SHA-256 mismatch for extracted nzroot.img!" }
}
Write-Host "[SHA OK] nzroot.img"

if (-not (Test-Path -LiteralPath $dataImg) -or (Get-Sha $dataImg) -ne $ExpDataSha) {
    Download-File $DataUrl $dataImg
    if ((Get-Sha $dataImg) -ne $ExpDataSha) { throw "SHA-256 mismatch for nzdata.img!" }
}
Write-Host "[SHA OK] nzdata.img"

# 4. Free-space check
$need = (Get-Item $rootImg).Length + (Get-Item $dataImg).Length + 150MB
$driveInfo = [IO.DriveInfo]::new([IO.Path]::GetPathRoot((Resolve-Path -LiteralPath $TargetRoot).Path))
if ($driveInfo.AvailableFreeSpace -lt $need) {
    throw ("Not enough free space on {0}: need {1:N1} GB, have {2:N1} GB." -f $TargetRoot, ($need / 1GB), ($driveInfo.AvailableFreeSpace / 1GB))
}

# 5. Copy to spare FAT32 card (leaving MBR OPEN / unscrambled!)
$dstCube  = Join-Path $TargetRoot "cubegm"
$dstNzeus = Join-Path $TargetRoot "nzeus"
New-Item -ItemType Directory -Force -Path $dstCube, $dstNzeus | Out-Null

$copies = @(
    @($boardSrc, (Join-Path $dstCube  "Bubbles.scr")),
    @($vmlinux,  (Join-Path $dstCube  "vmlinux.uImage")),
    @($avp,      (Join-Path $dstCube  "avp.uImage")),
    @($logo,     (Join-Path $dstCube  "xgame-logo.bmp")),
    @($rootImg,  (Join-Path $dstNzeus "nzroot.img")),
    @($dataImg,  (Join-Path $dstNzeus "nzdata.img")),
    @($ver,      (Join-Path $dstNzeus "VERSION"))
)
foreach ($c in $copies) {
    $srcP = $c[0]; $dstP = $c[1]
    Write-Host "  Copying $(Split-Path -Leaf $dstP)..."
    Copy-WithProgress $srcP $dstP
    if ((Get-Sha "$dstP.part") -ne (Get-Sha $srcP)) { throw "Verify failed while copying $(Split-Path -Leaf $dstP)!" }
    Move-Item -LiteralPath "$dstP.part" -Destination $dstP -Force
}

Set-Content -LiteralPath (Join-Path $dstNzeus "new-card") -Value "Set up by install-sf3000.ps1: Project Arcadia SF3000 experimental (open MBR, plain uImage)."
Set-Content -LiteralPath (Join-Path $dstNzeus "sf3000-card") -Value "Open-MBR SF3000 card — DO NOT scramble sector 0."

Write-Host ""
Write-Host "[DONE] Eject the spare SD card safely, put it in your SF3000, and power on."
Write-Host "       Your MBR was left OPEN (unscrambled) and your stock card was not touched."
Write-Host "       NOTE: Experimental build — awaiting first physical SF3000 hardware boot test."
