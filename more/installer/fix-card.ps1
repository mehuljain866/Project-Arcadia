$ErrorActionPreference = "Stop"

# Re-launch in a foreground Administrator PowerShell window if not already elevated
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process -FilePath "powershell.exe" -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit
}

$scriptDir = $PSScriptRoot
$release = Split-Path (Split-Path $scriptDir -Parent) -Parent
$logPath = if ($release -match '\\AppData\\Local$') { Join-Path $env:TEMP "arcadia-fix-card-log.txt" } else { Join-Path $release "fix-card-log.txt" }
$boardFile = Join-Path $scriptDir "your-console\Bubbles.scr"
$rescue = $false
if (-not (Test-Path -LiteralPath $boardFile)) {
    $boardFile = Join-Path $scriptDir "rescue-board.scr"
    $rescue = $true
}

try { Start-Transcript -LiteralPath $logPath -Force | Out-Null } catch {}

try {
    Import-Module (Join-Path $scriptDir "ArcadiaCard.psm1") -Force
    Write-Host "=== Project Arcadia Card Diagnostic & Clean Flash ==="
    Write-Host "Release folder : $release"
    Write-Host "Board file     : $boardFile"
    Write-Host ""

    $disks = @(Get-NewCardDisks)
    if ($disks.Count -eq 0) {
        Write-Host "No SD card found! Make sure the card is plugged in, then run FIX-CARD.bat again."
        throw "No SD card found."
    }

    $target = $disks[0]
    if ($disks.Count -gt 1) {
        Write-Host "Found multiple removable/card disks:"
        for ($i = 0; $i -lt $disks.Count; $i++) {
            $d = $disks[$i]
            Write-Host ("  [{0}] Disk {1}: {2} ({3:N1} GB)" -f ($i + 1), $d.Number, $d.FriendlyName, ($d.SizeBytes / 1GB))
        }
        $pick = Read-Host "Enter number (1-$($disks.Count))"
        $idx = ([int]$pick) - 1
        if ($idx -lt 0 -or $idx -ge $disks.Count) { throw "Invalid selection." }
        $target = $disks[$idx]
    }

    $num = [int]$target.Number
    $rawDisk = Get-Disk -Number $num
    if ($rawDisk.IsBoot -or $rawDisk.IsSystem) {
        throw "Refusing to touch Disk $num because Windows marks it Boot/System."
    }

    Write-Host ("Selected Disk {0}: {1} ({2}, {3:N1} GB, IsReadOnly={4})" -f $num, $rawDisk.FriendlyName, $rawDisk.BusType, ($rawDisk.Size / 1GB), $rawDisk.IsReadOnly)
    Write-Host ""

    # 1. Clear software/policy write-protect flags
    $polPath = "HKLM:\SYSTEM\CurrentControlSet\Control\StorageDevicePolicies"
    if (Test-Path $polPath) {
        $prop = Get-ItemProperty -Path $polPath -Name "WriteProtect" -ErrorAction SilentlyContinue
        if ($null -ne $prop -and $prop.WriteProtect -ne 0) {
            Write-Host "Clearing Windows StorageDevicePolicies WriteProtect registry flag..."
            Set-ItemProperty -Path $polPath -Name "WriteProtect" -Value 0
        }
    }

    Write-Progress -Activity "Project Arcadia Card Repair" -Status "Step 1/3: Clearing read-only flags..." -PercentComplete 15
    Write-Host "Running diskpart: attributes disk clear readonly + detail disk..."
    $dpTemp = Join-Path $env:TEMP "nzeus_dp_ro.txt"
    @(
        "select disk $num"
        "attributes disk clear readonly"
        "detail disk"
    ) | Set-Content -LiteralPath $dpTemp -Encoding ASCII
    $dpOut = & diskpart /s $dpTemp 2>&1
    Remove-Item -LiteralPath $dpTemp -Force -ErrorAction SilentlyContinue
    $dpOut | ForEach-Object { Write-Host $_ }

    try {
        Set-Disk -Number $num -IsReadOnly $false -ErrorAction Stop
    } catch {
        Write-Host "Set-Disk -IsReadOnly `$false returned: $($_.Exception.Message)"
    }

    Start-Sleep -Seconds 1
    $rawDisk = Get-Disk -Number $num
    Write-Host ""
    Write-Host ("After clearing readonly -> IsReadOnly = {0}" -f $rawDisk.IsReadOnly)

    if ($rawDisk.IsReadOnly) {
        Write-Host ""
        Write-Host "=== HARDWARE WRITE-PROTECT DETECTED ===" -ForegroundColor Yellow
        Write-Host "Even as Administrator, Disk $num ($($rawDisk.FriendlyName)) is STILL read-only."
        Write-Host "Diskpart/CMD cannot override hardware write protection."
        if ($rawDisk.BusType -eq "SCSI" -or $rawDisk.FriendlyName -match "Realtek|CardReader") {
            Write-Host "-> Check the tiny LOCK slider on the full-size SD adapter (slide it UP toward the gold contacts),"
            Write-Host "   OR unplug from the laptop slot and plug the microSD into your USB adapter and run FIX-CARD.bat again."
        } else {
            Write-Host "-> This microSD card itself has locked permanently read-only (hardware end-of-life failure)."
            Write-Host "   Swap in a new microSD card and run FIX-CARD.bat or install-new-card.bat."
        }
    } else {
        Write-Host ""
        Write-Host ("Disk {0} ({1}, {2:N1} GB) is WRITABLE." -f $num, $rawDisk.FriendlyName, ($rawDisk.Size / 1GB)) -ForegroundColor Green
        $missingImgs = @("nzroot.img", "nzdata.img") | Where-Object { -not (Test-Path -LiteralPath (Join-Path $release "card\nzeus\$_")) }
        if ($missingImgs.Count -gt 0) {
            Write-Host ""
            Write-Host ("Read-only check complete. Skipping ERASE/flash because OS image file(s) are missing in {0}:" -f (Join-Path $release "card\nzeus")) -ForegroundColor Yellow
            Write-Host ("  Missing: " + ($missingImgs -join ", "))
            Write-Host "  Download nzroot.img.gz (v2.2.3) and nzdata.img (v2.0) from GitHub Releases,"
            Write-Host "  extract nzroot.img into card\nzeus\, then run FIX-CARD.bat again. Nothing was erased."
        } else {
            $confirm = Read-Host "This will ERASE everything on Disk $num and flash Project Arcadia OS + ROMs. Type ERASE to continue (or Enter to cancel)"
            if ($confirm -ne "ERASE") {
                Write-Host "Cancelled. Nothing was erased."
            } else {
                Write-Progress -Activity "Project Arcadia Card Repair" -Status "Step 2/3: Cleaning disk partition table..." -PercentComplete 40
                Write-Host "Running diskpart clean on Disk $num..."
                $dpClean = Join-Path $env:TEMP "nzeus_dp_clean.txt"
                @(
                    "select disk $num"
                    "clean"
                ) | Set-Content -LiteralPath $dpClean -Encoding ASCII
                $cleanOut = & diskpart /s $dpClean 2>&1
                Remove-Item -LiteralPath $dpClean -Force -ErrorAction SilentlyContinue
                $cleanOut | ForEach-Object { Write-Host $_ }

                if ($LASTEXITCODE -ne 0) {
                    throw "diskpart clean failed (exit $LASTEXITCODE): the card/reader may be write-protected or failing."
                }

                Start-Sleep -Seconds 2
                Write-Host ""
                Write-Progress -Activity "Project Arcadia Card Repair" -Status "Step 3/3: Flashing Project Arcadia OS..." -PercentComplete 60
                Write-Host "Flashing Project Arcadia OS (with offline MPlayer, emulators, embedded DS, and bundled ROMs)..."
                $res = Invoke-ArcadiaNewCard -Number $num -Release $release -BoardFile $boardFile -Rescue:$rescue
                Write-Progress -Activity "Project Arcadia Card Repair" -Completed
                Write-Host ""
                Write-Host $res
            }
        }
    }
} catch {
    Write-Host ""
    Write-Host ("ERROR: {0}" -f $_.Exception.Message) -ForegroundColor Red
} finally {
    try { Stop-Transcript | Out-Null } catch {}
    Write-Host ""
    Write-Host "Saved log to: $logPath"
    Read-Host "Press Enter to close"
}
