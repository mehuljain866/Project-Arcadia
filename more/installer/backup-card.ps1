# backup-card.ps1 - Safe read-only raw SD card backup to a user-selected .img file.
# NEVER modifies the SD card. Refuses Windows Boot/System disks. Checks free space first.
param(
    [string]$OutFile = "",
    [string]$DiskImage = "",
    [int]$DiskNumber = -1
)
$ErrorActionPreference = "Stop"

# Reading \\.\PhysicalDriveN requires Administrator rights (skip when testing with -DiskImage).
if (-not $DiskImage) {
    $me = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
    if (-not $me.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        $argList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$PSCommandPath`"")
        if ($OutFile) { $argList += @("-OutFile", "`"$OutFile`"") }
        if ($DiskNumber -ge 0) { $argList += @("-DiskNumber", "$DiskNumber") }
        $p = Start-Process -FilePath "powershell.exe" -Verb RunAs -ArgumentList $argList -Wait -PassThru
        exit $p.ExitCode
    }
}

try {
    if (-not ("ArcadiaBackup.RawIo" -as [type])) {
        Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.ComponentModel;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace ArcadiaBackup {
    public static class RawIo {
        [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
        public static extern SafeFileHandle CreateFile(
            string lpFileName, uint dwDesiredAccess, uint dwShareMode,
            IntPtr lpSecurityAttributes, uint dwCreationDisposition,
            uint dwFlagsAndAttributes, IntPtr hTemplateFile);

        public static FileStream OpenReadOnly(string path) {
            // GENERIC_READ | FILE_SHARE_READ | FILE_SHARE_WRITE | OPEN_EXISTING
            var h = CreateFile(path, 0x80000000u, 3u, IntPtr.Zero, 3u, 0x08000000u, IntPtr.Zero);
            if (h.IsInvalid) throw new Win32Exception(Marshal.GetLastWin32Error());
            return new FileStream(h, FileAccess.Read, 4 * 1024 * 1024, false);
        }
    }
}
'@ -ErrorAction Stop
    }
} catch {
    Write-Host "ERROR: Failed to compile raw reader: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

function Prompt-Close([string]$msg, [int]$code) {
    Write-Host ""
    Write-Host $msg
    if (-not $DiskImage) {
        Write-Host ""
        Read-Host "Press Enter to continue" | Out-Null
    }
    exit $code
}

try {
    if (-not $OutFile) {
        Add-Type -AssemblyName System.Windows.Forms
        $dlg = New-Object System.Windows.Forms.SaveFileDialog
        $dlg.Title = "Save SD Card Backup Image"
        $dlg.Filter = "Raw Disk Image (*.img)|*.img|All Files (*.*)|*.*"
        $dlg.FileName = ("Arcadia-SD-Backup-" + (Get-Date -Format "yyyyMMdd-HHmm") + ".img")
        if ($dlg.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) {
            Prompt-Close "Backup cancelled. Nothing was written or modified." 2
        }
        $OutFile = $dlg.FileName
    }

    if ($DiskImage) {
        if (-not (Test-Path -LiteralPath $DiskImage)) { throw "Source image not found: $DiskImage" }
        $srcPath = $DiskImage
        $totalBytes = [long](Get-Item -LiteralPath $DiskImage).Length
        $label = (Split-Path -Leaf $DiskImage)
    } else {
        $disks = @(Get-Disk | Where-Object {
            -not $_.IsBoot -and -not $_.IsSystem -and [long]$_.Size -gt 0 -and
            ($_.BusType -in @("SD", "USB", "MMC") -or ($_.BusType -eq "SCSI" -and $_.FriendlyName -match "CardReader|Card Reader|SD|MMC"))
        } | Sort-Object Number)
        if ($disks.Count -eq 0) {
            Prompt-Close "No removable SD card found. Plug in your SD card and try again." 1
        }
        $sel = $null
        if ($DiskNumber -ge 0) {
            $sel = $disks | Where-Object { $_.Number -eq $DiskNumber } | Select-Object -First 1
        }
        if (-not $sel) {
            if ($disks.Count -eq 1) {
                $sel = $disks[0]
            } else {
                Write-Host "Select the SD card to BACK UP (read-only):"
                for ($i = 0; $i -lt $disks.Count; $i++) {
                    Write-Host ("  [{0}] Disk {1}: {2} ({3:N2} GiB, {4})" -f ($i + 1), $disks[$i].Number, $disks[$i].FriendlyName, ([double]$disks[$i].Size / 1GB), $disks[$i].BusType)
                }
                $pick = Read-Host "Enter number (1-$($disks.Count))"
                if (-not ($pick -match '^[0-9]+$') -or [int]$pick -lt 1 -or [int]$pick -gt $disks.Count) {
                    Prompt-Close "Cancelled. Nothing was backed up." 2
                }
                $sel = $disks[[int]$pick - 1]
            }
        }
        if ($sel.IsBoot -or $sel.IsSystem) {
            throw "Refusing to access Disk $($sel.Number) because Windows marks it Boot/System."
        }
        $srcPath = "\\.\PhysicalDrive$($sel.Number)"
        $totalBytes = [long]$sel.Size
        $label = "Disk $($sel.Number) - $($sel.FriendlyName)"
    }

    # Pre-flight free space check at destination
    $destDir = Split-Path -Parent $OutFile
    if (-not $destDir) { $destDir = (Get-Location).Path }
    if (-not (Test-Path -LiteralPath $destDir)) {
        New-Item -ItemType Directory -Force -Path $destDir | Out-Null
    }
    $rootDrive = [IO.Path]::GetPathRoot((Resolve-Path -LiteralPath $destDir).Path)
    $free = [long]([IO.DriveInfo]::new($rootDrive)).AvailableFreeSpace
    $need = $totalBytes + 256MB
    if ($free -lt $need) {
        throw ("Not enough free space on {0}: need {1:N2} GiB, only {2:N2} GiB free." -f $rootDrive, ([double]$need / 1GB), ([double]$free / 1GB))
    }

    Write-Host "=========================================================="
    Write-Host "  Project Arcadia — Read-Only SD Card Backup"
    Write-Host "=========================================================="
    Write-Host ("Source      : {0} ({1:N2} GiB)" -f $label, ([double]$totalBytes / 1GB))
    Write-Host ("Destination : {0}" -f $OutFile)
    Write-Host "Your SD card is ONLY READ and will never be modified."
    Write-Host ""

    $partFile = "$OutFile.incomplete"
    if (Test-Path -LiteralPath $partFile) { Remove-Item -LiteralPath $partFile -Force }

    $in = if ($DiskImage) {
        [IO.File]::Open($srcPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    } else {
        [ArcadiaBackup.RawIo]::OpenReadOnly($srcPath)
    }
    $out = [IO.File]::Create($partFile)
    $sha = [Security.Cryptography.SHA256]::Create()
    $buf = New-Object byte[] (4 * 1024 * 1024)
    $copied = [long]0
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $lastPct = -1
    try {
        while ($copied -lt $totalBytes) {
            $toRead = [int][Math]::Min([long]$buf.Length, ($totalBytes - $copied))
            $n = $in.Read($buf, 0, $toRead)
            if ($n -le 0) { break }
            $out.Write($buf, 0, $n)
            [void]$sha.TransformBlock($buf, 0, $n, $null, 0)
            $copied += $n
            $pct = [int](($copied * 100) / $totalBytes)
            if ($pct -ne $lastPct -or $copied -eq $totalBytes) {
                $lastPct = $pct
                $sec = [Math]::Max($sw.Elapsed.TotalSeconds, 0.05)
                $mbps = ($copied / 1MB) / $sec
                $bars = [int](($pct * 24) / 100)
                $bar = ("#" * $bars) + ("-" * (24 - $bars))
                Write-Host -NoNewline ("`r  Backup [{0}] {1,3}%  ({2:N2}/{3:N2} GiB @ {4:N1} MB/s)   " -f $bar, $pct, ([double]$copied / 1GB), ([double]$totalBytes / 1GB), $mbps)
                Write-Progress -Activity "Backing up SD card (read-only)" -Status ("{0}% ({1:N2}/{2:N2} GiB @ {3:N1} MB/s)" -f $pct, ([double]$copied / 1GB), ([double]$totalBytes / 1GB), $mbps) -PercentComplete $pct
            }
        }
        Write-Host ""
        Write-Progress -Activity "Backing up SD card (read-only)" -Completed
        $out.Flush()
    } catch {
        $out.Dispose(); $out = $null
        $in.Dispose(); $in = $null
        Remove-Item -LiteralPath $partFile -Force -ErrorAction SilentlyContinue
        throw
    } finally {
        if ($out) { $out.Dispose() }
        if ($in) { $in.Dispose() }
    }

    if ($copied -ne $totalBytes) {
        Remove-Item -LiteralPath $partFile -Force -ErrorAction SilentlyContinue
        throw "Incomplete read: copied $copied of $totalBytes bytes. Card may have disconnected."
    }

    [void]$sha.TransformFinalBlock([byte[]]@(), 0, 0)
    $hex = ([BitConverter]::ToString($sha.Hash) -replace '-', '').ToLowerInvariant()
    $sha.Dispose()

    Move-Item -LiteralPath $partFile -Destination $OutFile -Force
    Set-Content -LiteralPath "$OutFile.sha256" -Value "$hex  $(Split-Path -Leaf $OutFile)" -Encoding ASCII
    Prompt-Close ("Backup complete!`n  File  : $OutFile`n  SHA256: $hex`n  Time  : {0:N1} s" -f $sw.Elapsed.TotalSeconds) 0
} catch {
    Prompt-Close ("Backup failed safely: $($_.Exception.Message)`nYour SD card was NOT modified.") 1
}
