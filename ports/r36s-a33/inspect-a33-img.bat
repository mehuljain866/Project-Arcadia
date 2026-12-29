<# :
@echo off
title Project Arcadia - Read-Only A33 Image Inspector
setlocal
set "ARCADIA_IMG=%~1"
powershell -NoProfile -ExecutionPolicy Bypass -Command "Invoke-Expression ([IO.File]::ReadAllText('%~f0'))"
echo.
pause
exit /b
#>

$ErrorActionPreference = 'Stop'
$ImgPath = $env:ARCADIA_IMG
if (-not $ImgPath -or -not (Test-Path -LiteralPath $ImgPath)) {
    $desk = [Environment]::GetFolderPath('Desktop')
    $dl = Join-Path $env:USERPROFILE 'Downloads'
    $cands = @((Join-Path $desk 'A33 R36S CLONEBACKUP.img'))
    $cands += @(Get-ChildItem -LiteralPath $desk -Filter '*.img' -File -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName)
    $cands += @(Get-ChildItem -LiteralPath $dl -Filter '*.img' -File -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName)
    $cands = @($cands | Where-Object { $_ -and (Test-Path -LiteralPath $_) })
    if ($cands.Count -gt 0) { $ImgPath = $cands[0] }
}
if (-not $ImgPath -or -not (Test-Path -LiteralPath $ImgPath)) {
    $ImgPath = (Read-Host 'Drag your .img file here and press Enter').Trim('"')
}
if (-not $ImgPath -or -not (Test-Path -LiteralPath $ImgPath)) {
    Write-Host "File not found: $ImgPath" -ForegroundColor Red
    exit 1
}

$out = New-Object System.Collections.Generic.List[string]
$fs = [IO.File]::Open($ImgPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
try {
    $len = $fs.Length
    $out.Add('=== Project Arcadia A33 Image Report (Read-Only) ===')
    $out.Add("File: $(Split-Path -Leaf $ImgPath)")
    $out.Add(("Size: {0:N0} bytes ({1:N2} GiB)" -f $len, ($len / 1GB)))

    function ReadAt([long]$off, [int]$n) {
        if ($off -lt 0 -or ($off + $n) -gt $len) { return $null }
        $b = New-Object byte[] $n
        $fs.Position = $off
        $got = 0
        while ($got -lt $n) {
            $r = $fs.Read($b, $got, $n - $got)
            if ($r -le 0) { break }
            $got += $r
        }
        if ($got -ne $n) { return $null }
        return ,$b
    }

    function Asc([byte[]]$b, [int]$o, [int]$n) {
        if (-not $b -or ($o + $n) -gt $b.Length) { return '' }
        return ([Text.Encoding]::ASCII.GetString($b, $o, $n) -replace '[^\x20-\x7E]', '.')
    }

    $s0 = ReadAt 0 512
    $s1 = ReadAt 512 512
    $key = [byte[]](0xEF, 0xBE, 0xAD, 0xDE)
    $s0x = New-Object byte[] 512
    for ($i = 0; $i -lt 512; $i++) { $s0x[$i] = $s0[$i] -bxor $key[$i % 4] }

    $out.Add(("Sector0 sig [510-511]: {0:X2} {1:X2}" -f $s0[510], $s0[511]))
    $out.Add(("Sector0 XOR DEADBEEF [510-511]: {0:X2} {1:X2}" -f $s0x[510], $s0x[511]))
    $out.Add(("Sector0[444-445]: {0:X2} {1:X2} | GPT[0..7]: {2}" -f $s0[444], $s0[445], (Asc $s1 0 8)))

    $eg8  = ReadAt 0x2000 32
    $eg28 = ReadAt 0x28000 32
    $eg19 = ReadAt 0x1300000 32
    $out.Add(("Allwinner 8KB magic:   {0}" -f (Asc $eg8 4 8)))
    $out.Add(("Allwinner 160KB magic: {0}" -f (Asc $eg28 0 16)))
    $out.Add(("Allwinner 19MB magic:  {0}" -f (Asc $eg19 0 16)))

    $mbr = $null
    $label = 'none'
    if ($s0[510] -eq 0x55 -and $s0[511] -eq 0xAA) { $mbr = $s0; $label = 'plain' }
    elseif ($s0x[510] -eq 0x55 -and $s0x[511] -eq 0xAA) { $mbr = $s0x; $label = 'XOR-DEADBEEF' }
    elseif ($s0[510] -eq 0x54 -and $s0[511] -eq 0x46) { $label = 'TF-protective-MBR (Allwinner RD36_V1.2)' }
    $out.Add("MBR detected: $label")

    function ProbeFs([long]$poff) {
        $psig = ReadAt $poff 512
        $e4 = ReadAt ($poff + 0x400) 256
        $fsHint = 'unknown'
        if ($psig -and (Asc $psig 0x52 5) -eq 'FAT32') { $fsHint = 'FAT32' }
        elseif ($psig -and (Asc $psig 0x36 3) -eq 'FAT') { $fsHint = 'FAT16' }
        elseif ($psig -and (Asc $psig 3 5) -eq 'EXFAT') { $fsHint = 'exFAT' }
        elseif ($e4 -and $e4[0x38] -eq 0x53 -and $e4[0x39] -eq 0xEF) { $fsHint = 'ext2/3/4' }
        elseif ($psig -and ((Asc $psig 0 4) -in @('hsqs', 'sqsh'))) { $fsHint = 'squashfs' }
        $lbl = ''
        if ($fsHint -eq 'FAT32') { $lbl = (Asc $psig 0x47 11).Trim() }
        elseif ($fsHint -eq 'ext2/3/4') { $lbl = (Asc $e4 0x78 16).Trim('.', ' ') }
        return @{ fs = $fsHint; lbl = $lbl }
    }

    $gptSig = Asc $s1 0 8
    if ($gptSig -eq 'TFGPT001' -or $gptSig -eq 'EFI PART') {
        $hdrSize = [BitConverter]::ToUInt32($s1, 12)
        $partLba = [BitConverter]::ToUInt64($s1, 72)
        $numParts = [BitConverter]::ToUInt32($s1, 80)
        $entSize = [BitConverter]::ToUInt32($s1, 84)
        $bakLba = [BitConverter]::ToUInt64($s1, 32)
        $out.Add(("GPT detected: sig='{0}' hdrSize={1} backupLBA={2} entriesLBA={3} count={4} entrySize={5}" -f $gptSig, $hdrSize, $bakLba, $partLba, $numParts, $entSize))
        if ($bakLba -gt 0 -and ([long]$bakLba * 512 + 512) -le $len) {
            $sb = ReadAt ([long]$bakLba * 512) 512
            if ($sb) { $out.Add(("Backup GPT sig: '{0}'" -f (Asc $sb 0 8))) }
        }
        $maxShow = [Math]::Min([int]$numParts, 32)
        if ($entSize -ge 128 -and $entSize -le 512 -and $partLba -ge 1) {
            for ($i = 0; $i -lt $maxShow; $i++) {
                $ent = ReadAt (([long]$partLba * 512) + ([long]$i * $entSize)) $entSize
                if (-not $ent) { break }
                $nzType = $false
                for ($k = 0; $k -lt 16; $k++) { if ($ent[$k] -ne 0) { $nzType = $true; break } }
                if (-not $nzType) { continue }
                $first = [BitConverter]::ToUInt64($ent, 32)
                $last = [BitConverter]::ToUInt64($ent, 40)
                $cnt = if ($last -ge $first) { ($last - $first + 1) } else { 0 }
                $nameRaw = [Text.Encoding]::Unicode.GetString($ent, 56, 72)
                $pname = ($nameRaw -replace '\0.*$', '').Trim()
                $pf = ProbeFs ([long]$first * 512)
                $out.Add(("GPT Part {0}: name='{1}' startLBA={2} ({3:N1} MB) size={4:N1} MB fs={5} label='{6}'" -f ($i + 1), $pname, $first, ([double]$first * 512 / 1MB), ([double]$cnt * 512 / 1MB), $pf.fs, $pf.lbl))
            }
        }
    } elseif ($mbr) {
        for ($p = 0; $p -lt 4; $p++) {
            $o = 446 + $p * 16
            $tp = $mbr[$o + 4]
            $lba = [BitConverter]::ToUInt32($mbr, $o + 8)
            $cnt = [BitConverter]::ToUInt32($mbr, $o + 12)
            if ($tp -eq 0 -and $cnt -eq 0) { continue }
            $pf = ProbeFs ([long]$lba * 512)
            $out.Add(("Part {0}: type=0x{1:X2} startLBA={2} ({3:N1} MB) size={4:N1} MB fs={5} label='{6}'" -f ($p + 1), $tp, $lba, ([double]$lba * 512 / 1MB), ([double]$cnt * 512 / 1MB), $pf.fs, $pf.lbl))
        }
    }

    $z = ReadAt 0 65536
    $nz = 0
    foreach ($by in $z) { if ($by -ne 0) { $nz++ } }
    $out.Add("First 64KB non-zero bytes: $nz / 65536")
} finally {
    $fs.Close()
}

$rep = Join-Path ([Environment]::GetFolderPath('Desktop')) 'a33-report.txt'
$out | Set-Content -LiteralPath $rep -Encoding UTF8
$out | ForEach-Object { Write-Host $_ }
Write-Host ''
Write-Host "Saved report to: $rep" -ForegroundColor Green
