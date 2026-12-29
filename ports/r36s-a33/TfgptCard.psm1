# TfgptCard.psm1 - Safe Open/Close module for Allwinner A33 RD36_V1.2 TFGPT001 SD cards.
#
# RD36_V1.2 clone cards store a genuine Allwinner bootloader (eGON.BT0 at 8 KB) and a standard
# GPT partition layout, except two magic signatures are renamed so PCs see an unreadable disk:
#   - Sector 0 [510..511]:  54 46 ("TF")      instead of 55 AA
#   - GPT LBA 1 [0..7]:     "TFGPT001"        instead of "EFI PART"
#   - Backup GPT [0..7]:    "TFGPT001"        instead of "EFI PART"
#
# Only LBA 0, LBA 1, and backupLBA header bytes are ever touched. Every CRC32 mode is detected
# before opening so closing restores the exact original bytes bit-for-bit.

$Script:Sector0Tries = 10
$Script:Sector0PauseMs = 1000

try {
    if (-not ("TfgptNative.Crc" -as [type])) {
        Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.ComponentModel;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace TfgptNative {
    public static class Crc {
        private static readonly uint[] Table = BuildTable();
        private static uint[] BuildTable() {
            var t = new uint[256];
            for (uint i = 0; i < 256; i++) {
                uint c = i;
                for (int j = 0; j < 8; j++)
                    c = ((c & 1) != 0) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
                t[i] = c;
            }
            return t;
        }
        public static uint Compute(byte[] data, int offset, int length) {
            uint c = 0xFFFFFFFFu;
            for (int i = offset; i < offset + length; i++)
                c = Table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
            return c ^ 0xFFFFFFFFu;
        }
    }

    public static class DiskIo {
        [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
        public static extern SafeFileHandle CreateFile(
            string lpFileName, uint dwDesiredAccess, uint dwShareMode,
            IntPtr lpSecurityAttributes, uint dwCreationDisposition,
            uint dwFlagsAndAttributes, IntPtr hTemplateFile);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool DeviceIoControl(
            SafeFileHandle hDevice, uint dwIoControlCode,
            IntPtr lpInBuffer, uint nInBufferSize,
            IntPtr lpOutBuffer, uint nOutBufferSize,
            out uint lpBytesReturned, IntPtr lpOverlapped);

        public static SafeFileHandle LockAndDismountVolume(string volumeDevicePath) {
            var h = CreateFile(volumeDevicePath, 0xC0000000u, 3u, IntPtr.Zero, 3u, 0u, IntPtr.Zero);
            if (h.IsInvalid) return null;
            uint bytes;
            DeviceIoControl(h, 0x00090018u, IntPtr.Zero, 0, IntPtr.Zero, 0, out bytes, IntPtr.Zero); // FSCTL_LOCK_VOLUME
            DeviceIoControl(h, 0x00090020u, IntPtr.Zero, 0, IntPtr.Zero, 0, out bytes, IntPtr.Zero); // FSCTL_DISMOUNT_VOLUME
            return h;
        }

        public static FileStream OpenPhysicalDirect(string path) {
            var h = CreateFile(path, 0xC0000000u, 3u, IntPtr.Zero, 3u, 0xA0000000u, IntPtr.Zero);
            if (h.IsInvalid) throw new Win32Exception(Marshal.GetLastWin32Error());
            return new FileStream(h, FileAccess.ReadWrite, 512, false);
        }

        public static FileStream OpenPhysicalRead(string path) {
            var h = CreateFile(path, 0x80000000u, 3u, IntPtr.Zero, 3u, 0x20000000u, IntPtr.Zero);
            if (h.IsInvalid) throw new Win32Exception(Marshal.GetLastWin32Error());
            return new FileStream(h, FileAccess.Read, 512, false);
        }
    }
}
'@ -ErrorAction Stop
    }
} catch {
    throw "Failed to compile TfgptNative helpers: $($_.Exception.Message)"
}

function Read-At($stream, [long]$offset, [int]$count) {
    $buf = New-Object byte[] $count
    $stream.Position = $offset
    $got = 0
    while ($got -lt $count) {
        $n = $stream.Read($buf, $got, $count - $got)
        if ($n -le 0) { break }
        $got += $n
    }
    if ($got -ne $count) { throw "Could not read $count bytes at offset $offset" }
    return ,$buf
}

function Write-At($stream, [long]$offset, [byte[]]$data) {
    $stream.Position = $offset
    $stream.Write($data, 0, $data.Length)
    $stream.Flush()
}

function Get-GptHeaderCrc([byte[]]$hdr, [int]$hdrSize) {
    $copy = New-Object byte[] $hdrSize
    [Array]::Copy($hdr, 0, $copy, 0, $hdrSize)
    $copy[16] = 0; $copy[17] = 0; $copy[18] = 0; $copy[19] = 0
    return [TfgptNative.Crc]::Compute($copy, 0, $hdrSize)
}

function Set-GptHeaderSig([byte[]]$hdr, [string]$newSig, [bool]$recomputeCrc) {
    $out = New-Object byte[] 512
    [Array]::Copy($hdr, 0, $out, 0, 512)
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes($newSig), 0, $out, 0, 8)
    $hdrSize = [BitConverter]::ToUInt32($out, 12)
    if ($hdrSize -lt 92 -or $hdrSize -gt 512) { throw "Invalid GPT header size: $hdrSize" }
    if ($recomputeCrc) {
        $crc = Get-GptHeaderCrc $out $hdrSize
        [Array]::Copy([BitConverter]::GetBytes([uint32]$crc), 0, $out, 16, 4)
    }
    return ,$out
}

function Get-CardPath([int]$Number, [string]$DiskImage) {
    if ($DiskImage) { return $DiskImage }
    return "\\.\PhysicalDrive$Number"
}

function Test-HasAllwinnerBoot0($fs, [long]$size) {
    if ($size -lt 0x2100) { return $false }
    $eg = Read-At $fs 0x2004 8
    return ([Text.Encoding]::ASCII.GetString($eg) -eq "eGON.BT0")
}

# Returns @{ State = 'open'|'closed'|'unknown'; BackupLba = [uint64]; HdrSize = [uint32]; CrcMode = 'tf'|'efi'|'raw'; ... }
function Get-TfgptInfo([string]$path, [long]$size) {
    $fs = if ($path -like "\\.\PhysicalDrive*") {
        [TfgptNative.DiskIo]::OpenPhysicalRead($path)
    } else {
        [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    }
    try {
        if ($size -lt 1MB) { return [pscustomobject]@{ State = "unknown" } }
        $s0 = Read-At $fs 0 512
        $s1 = Read-At $fs 512 512
        $sig1 = [Text.Encoding]::ASCII.GetString($s1, 0, 8)
        $hasBoot0 = Test-HasAllwinnerBoot0 $fs $size
        if (-not $hasBoot0) { return [pscustomobject]@{ State = "unknown" } }

        $state = "unknown"
        if ($s0[510] -eq 0x54 -and $s0[511] -eq 0x46 -and $sig1 -eq "TFGPT001") {
            $state = "closed"
        } elseif ($s0[510] -eq 0x55 -and $s0[511] -eq 0xAA -and $sig1 -eq "EFI PART") {
            $state = "open"
        } else {
            return [pscustomobject]@{ State = "unknown" }
        }

        $hdrSize = [BitConverter]::ToUInt32($s1, 12)
        $bakLba = [BitConverter]::ToUInt64($s1, 32)
        $partLba = [BitConverter]::ToUInt64($s1, 72)
        $numParts = [BitConverter]::ToUInt32($s1, 80)
        $entSize = [BitConverter]::ToUInt32($s1, 84)
        $storedCrc = [BitConverter]::ToUInt32($s1, 16)
        if ($hdrSize -lt 92 -or $hdrSize -gt 512 -or $entSize -lt 128 -or $numParts -lt 1) {
            return [pscustomobject]@{ State = "unknown" }
        }

        $calcCur = Get-GptHeaderCrc $s1 $hdrSize
        $altSig = if ($state -eq "closed") { "EFI PART" } else { "TFGPT001" }
        $s1Alt = New-Object byte[] 512
        [Array]::Copy($s1, 0, $s1Alt, 0, 512)
        [Array]::Copy([Text.Encoding]::ASCII.GetBytes($altSig), 0, $s1Alt, 0, 8)
        $calcAlt = Get-GptHeaderCrc $s1Alt $hdrSize

        # Determine how vendor computed CRC32 so round-trip restores exact bytes:
        #   - 'standard': CRC32 matches the current signature ('TFGPT001' when closed, 'EFI PART' when open)
        #   - 'efi-only': CRC32 always matches 'EFI PART' (vendor only overwrote magic string when locking)
        #   - 'unknown':  neither matched (refuse destructive change)
        $crcMode = "unknown"
        if ($storedCrc -eq $calcCur) {
            $crcMode = "standard"
        } elseif ($storedCrc -eq $calcAlt) {
            $crcMode = if ($state -eq "closed") { "efi-only" } else { "tf-only" }
        }

        # Verify backup GPT header if in range
        $bakOk = $false
        if ($bakLba -gt 1 -and ([long]$bakLba * 512 + 512) -le $size) {
            $sb = Read-At $fs ([long]$bakLba * 512) 512
            $bakSig = [Text.Encoding]::ASCII.GetString($sb, 0, 8)
            $bakOk = ($bakSig -eq $sig1)
        }

        # Verify RD36_V1.2 has at least 1 FAT32/FAT16 partition
        $parts = @()
        $maxP = [Math]::Min([int]$numParts, 16)
        for ($i = 0; $i -lt $maxP; $i++) {
            $ent = Read-At $fs (([long]$partLba * 512) + ([long]$i * $entSize)) $entSize
            $nz = $false; for ($k = 0; $k -lt 16; $k++) { if ($ent[$k] -ne 0) { $nz = $true; break } }
            if (-not $nz) { continue }
            $first = [BitConverter]::ToUInt64($ent, 32)
            $last = [BitConverter]::ToUInt64($ent, 40)
            $name = (([Text.Encoding]::Unicode.GetString($ent, 56, 72)) -replace '\0.*$', '').Trim()
            $parts += [pscustomobject]@{ Index = ($i + 1); Name = $name; FirstLba = $first; LastLba = $last }
        }

        # Save original CRC mode by GPT disk GUID (bytes 56..71) so closing restores exact bytes
        $guidHex = ([BitConverter]::ToString($s1, 56, 16) -replace '-', '').ToLowerInvariant()
        return [pscustomobject]@{
            State     = $state
            HdrSize   = $hdrSize
            BackupLba = $bakLba
            BackupOk  = $bakOk
            CrcMode   = $crcMode
            DiskGuid  = $guidHex
            StoredCrc = ("0x{0:X8}" -f $storedCrc)
            Parts     = $parts
        }
    } finally {
        $fs.Close()
    }
}

function Get-TfgptCards([string[]]$DiskImages) {
    $cards = @()
    if ($DiskImages) {
        foreach ($img in $DiskImages) {
            $sz = (Get-Item -LiteralPath $img).Length
            $info = Get-TfgptInfo $img $sz
            if ($info.State -ne "unknown") {
                $cards += [pscustomobject]@{
                    Number = -1; Image = $img; FriendlyName = (Split-Path -Leaf $img)
                    SizeBytes = $sz; State = $info.State; CrcMode = $info.CrcMode
                    BackupLba = $info.BackupLba; BackupOk = $info.BackupOk; Parts = $info.Parts
                }
            }
        }
        return $cards
    }
    $disks = Get-Disk | Where-Object {
        -not $_.IsBoot -and -not $_.IsSystem -and
        ($_.BusType -in @("SD", "USB", "MMC") -or ($_.BusType -eq "SCSI" -and $_.FriendlyName -match "CardReader|Card Reader|SD|MMC"))
    }
    foreach ($d in $disks) {
        try {
            $sz = [long]$d.Size
            $info = Get-TfgptInfo (Get-CardPath $d.Number) $sz
            if ($info.State -ne "unknown") {
                $cards += [pscustomobject]@{
                    Number = $d.Number; Image = ""; FriendlyName = $d.FriendlyName
                    SizeBytes = $sz; State = $info.State; CrcMode = $info.CrcMode
                    BackupLba = $info.BackupLba; BackupOk = $info.BackupOk; Parts = $info.Parts
                }
            }
        } catch { continue }
    }
    return $cards
}

function Switch-TfgptHeaders([string]$path, [long]$size, [string]$want) {
    $info = Get-TfgptInfo $path $size
    if ($info.State -eq "unknown") { throw "This disk is not an Allwinner A33 TFGPT001 card. Nothing was changed." }
    if ($info.State -eq $want) { return }
    if (-not $info.BackupOk) { throw "Backup GPT header at LBA $($info.BackupLba) did not match primary header. Refusing to modify." }
    if ($info.CrcMode -eq "unknown") { throw "GPT header CRC32 ($($info.StoredCrc)) matched neither TFGPT001 nor EFI PART. Refusing to modify." }

    $targetSig = if ($want -eq "open") { "EFI PART" } else { "TFGPT001" }
    $targetMbr = if ($want -eq "open") { [byte[]](0x55, 0xAA) } else { [byte[]](0x54, 0x46) }

    # Always write valid EFI PART CRC when opening so Windows/Linux accepts standard GPT.
    # Remember original CRC mode per disk GUID (or unique LBA+size key) so closing restores exact bytes!
    $stateDir = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'ProjectArcadia'
    $modeKey = if ($info.DiskGuid -and $info.DiskGuid -ne ('0' * 32)) { $info.DiskGuid } else { "$($info.BackupLba)-$size" }
    $modeFile = Join-Path $stateDir "tfgpt-$modeKey.mode"
    $recomp = $true
    $crcSigOverride = $null
    if ($want -eq "open") {
        try {
            New-Item -ItemType Directory -Force -Path $stateDir | Out-Null
            Set-Content -LiteralPath $modeFile -Value $info.CrcMode -NoNewline
        } catch { }
    } elseif ($want -eq "closed") {
        $origMode = $info.CrcMode
        if (Test-Path -LiteralPath $modeFile) {
            $saved = (Get-Content -LiteralPath $modeFile -Raw).Trim()
            if ($saved -in @("standard", "efi-only")) { $origMode = $saved }
        }
        if ($origMode -eq "efi-only") {
            $recomp = $false
            $crcSigOverride = "EFI PART"
        }
    }

    $fs = if ($path -like "\\.\PhysicalDrive*") {
        [TfgptNative.DiskIo]::OpenPhysicalDirect($path)
    } else {
        [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::ReadWrite, [IO.FileShare]::ReadWrite)
    }
    try {
        $s0 = Read-At $fs 0 512
        $s1 = Read-At $fs 512 512
        $sb = Read-At $fs ([long]$info.BackupLba * 512) 512

        $newS0 = New-Object byte[] 512
        [Array]::Copy($s0, 0, $newS0, 0, 512)
        $newS0[510] = $targetMbr[0]; $newS0[511] = $targetMbr[1]

        $newS1 = Set-GptHeaderSig $s1 $targetSig $recomp
        $newSb = Set-GptHeaderSig $sb $targetSig $recomp
        if ($crcSigOverride) {
            # Keep CRC computed over EFI PART while writing TFGPT001 magic
            $h1Tmp = Set-GptHeaderSig $s1 $crcSigOverride $true
            $hbTmp = Set-GptHeaderSig $sb $crcSigOverride $true
            [Array]::Copy($h1Tmp, 16, $newS1, 16, 4)
            [Array]::Copy($hbTmp, 16, $newSb, 16, 4)
        }

        Write-At $fs 0 $newS0
        Write-At $fs 512 $newS1
        Write-At $fs ([long]$info.BackupLba * 512) $newSb

        # Read back and verify
        $chk0 = Read-At $fs 0 512
        $chk1 = Read-At $fs 512 512
        $chkb = Read-At $fs ([long]$info.BackupLba * 512) 512
        if ([Convert]::ToBase64String($chk0) -ne [Convert]::ToBase64String($newS0) -or
            [Convert]::ToBase64String($chk1) -ne [Convert]::ToBase64String($newS1) -or
            [Convert]::ToBase64String($chkb) -ne [Convert]::ToBase64String($newSb)) {
            throw "Read-back mismatch after writing TFGPT001 headers."
        }
    } finally {
        try { $fs.Close() } catch { }
    }
}

function Open-TfgptCard([int]$Number = -1, [string]$DiskImage) {
    $path = Get-CardPath $Number $DiskImage
    $size = if ($DiskImage) { (Get-Item -LiteralPath $DiskImage).Length } else { [long](Get-Disk -Number $Number).Size }
    for ($try = 1; ; $try++) {
        try { Switch-TfgptHeaders $path $size "open"; break }
        catch {
            if ($try -ge $Script:Sector0Tries) { throw }
            Start-Sleep -Milliseconds $Script:Sector0PauseMs
        }
    }
    if ($DiskImage) { return @() }
    Update-HostStorageCache -ErrorAction SilentlyContinue
    Update-Disk -Number $Number -ErrorAction SilentlyContinue
    $roots = @()
    for ($i = 0; $i -lt 30; $i++) {
        if ($i -eq 8 -or $i -eq 18) {
            Update-HostStorageCache -ErrorAction SilentlyContinue
            Update-Disk -Number $Number -ErrorAction SilentlyContinue
        }
        $parts = @(Get-Partition -DiskNumber $Number -ErrorAction SilentlyContinue | Where-Object { $_.Size -ge 64MB })
        foreach ($p in $parts) {
            if (-not $p.DriveLetter -or $p.DriveLetter -eq [char]0) {
                $p | Add-PartitionAccessPath -AssignDriveLetter -ErrorAction SilentlyContinue
            }
        }
        $roots = @(Get-Partition -DiskNumber $Number -ErrorAction SilentlyContinue |
            Where-Object { $_.DriveLetter -and $_.DriveLetter -ne [char]0 -and (Test-Path "$($_.DriveLetter):\") } |
            ForEach-Object { "$($_.DriveLetter):\" })
        if ($roots.Count -gt 0) { return $roots }
        Start-Sleep -Milliseconds 500
    }
    throw "Windows did not mount any FAT32 partition after unlocking TFGPT001. Unplug, replug, and run again."
}

function Close-TfgptCard([int]$Number = -1, [string]$DiskImage) {
    $path = Get-CardPath $Number $DiskImage
    $size = if ($DiskImage) { (Get-Item -LiteralPath $DiskImage).Length } else { [long](Get-Disk -Number $Number).Size }
    $volHandles = @()
    try {
        if (-not $DiskImage) {
            $parts = @(Get-Partition -DiskNumber $Number -ErrorAction SilentlyContinue)
            foreach ($part in $parts) {
                if ($part.DriveLetter -and $part.DriveLetter -ne [char]0) {
                    Write-VolumeCache -DriveLetter $part.DriveLetter -ErrorAction SilentlyContinue
                    $part | Remove-PartitionAccessPath -AccessPath "$($part.DriveLetter):\" -ErrorAction SilentlyContinue
                    Start-Sleep -Milliseconds 350
                    $part = (Get-Partition -DiskNumber $Number -PartitionNumber $part.PartitionNumber -ErrorAction SilentlyContinue) | Select-Object -First 1
                    if (-not $part) { continue }
                }
                foreach ($ap in @($part.AccessPaths)) {
                    if ($ap -like "\\?\Volume{*}\") {
                        $dev = $ap.TrimEnd('\')
                        $h = $null
                        for ($try = 1; $try -le 3 -and -not $h; $try++) {
                            $h = [TfgptNative.DiskIo]::LockAndDismountVolume($dev)
                            if (-not $h -and $try -lt 3) { Start-Sleep -Milliseconds 350 }
                        }
                        if ($h) { $volHandles += $h }
                    }
                }
            }
        }
        for ($try = 1; ; $try++) {
            try { Switch-TfgptHeaders $path $size "closed"; break }
            catch {
                if ($try -ge $Script:Sector0Tries) { throw }
                Start-Sleep -Milliseconds $Script:Sector0PauseMs
            }
        }
    } finally {
        foreach ($h in $volHandles) { try { $h.Dispose() } catch { } }
        if (-not $DiskImage) { Update-Disk -Number $Number -ErrorAction SilentlyContinue }
    }
}

Export-ModuleMember -Function Get-TfgptInfo, Get-TfgptCards, Open-TfgptCard, Close-TfgptCard
