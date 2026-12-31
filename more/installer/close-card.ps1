param([switch]$NoPause)
# close-card.ps1 - flushes writes and restores the R36S scrambled boot sector so the console can boot.
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$me = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
if (-not $me.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell -Verb RunAs -ArgumentList @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$PSCommandPath`"")
    exit
}
Import-Module (Join-Path $here "ArcadiaCard.psm1") -Force
function Finish([string]$text, [int]$code = 0) {
    Write-Host ""
    Write-Host $text
    if (-not $NoPause) { Write-Host ""; Read-Host "Press Enter to close" | Out-Null }
    exit $code
}
try {
    $cards = @(Get-R36sCards)
    if ($cards.Count -eq 0) {
        Finish "No R36S card found. Make sure the SD card is still inserted." 1
    }
    if ($cards.Count -eq 1) {
        $card = $cards[0]
    } elseif ($NoPause) {
        Finish "More than one R36S card is plugged in. Keep only the target card inserted and try again." 1
    } else {
        Write-Host "More than one R36S card is plugged in:"
        for ($i = 0; $i -lt $cards.Count; $i++) { Write-Host ("  {0}. {1}, {2:N1} GB" -f ($i + 1), $cards[$i].FriendlyName, ($cards[$i].SizeBytes / 1GB)) }
        $pick = Read-Host "Type the number of the card to use"
        if (-not ($pick -match '^[0-9]+$') -or [int]$pick -lt 1 -or [int]$pick -gt $cards.Count) { Finish "No card chosen. Nothing was changed." }
        $card = $cards[[int]$pick - 1]
    }

    Write-Host ("Checking for missing cover art...")
    $coverScript = Join-Path $here "fetch-covers.ps1"
    if (Test-Path $coverScript) {
        try { & $coverScript } catch { Write-Host "[Arcadia Covers] Skipped: $($_.Exception.Message)" }
    }

    Write-Host ("Closing R36S card: {0}, {1:N1} GB..." -f $card.FriendlyName, ($card.SizeBytes / 1GB))
    Close-R36sCard -Number $card.Number
    Finish "Done! R36S boot-sector format restored. You can now safely eject/unplug the SD card and put it in your console."
} catch {
    Finish "Could not close the card cleanly: $($_.Exception.Message) Keep the card plugged in, close any Explorer windows using it, and try Close Card again." 1
}
