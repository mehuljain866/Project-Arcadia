param([switch]$NoPause)
# open-card.ps1 - unscrambles sector 0 of an R36S / NZEUS SD card so Windows shows its drive.
# Always run CLOSE-CARD.bat before taking the SD card out of the PC!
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
        Finish "No R36S card found. Put the console's SD card in the card reader (click Cancel if Windows asks to format it) and run Open Card again." 1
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

    Write-Host ("Opening R36S card: {0}, {1:N1} GB..." -f $card.FriendlyName, ($card.SizeBytes / 1GB))
    $drive = Open-R36sCard -Number $card.Number
    if (-not $drive) { throw "Windows did not assign a drive letter." }

    if (Test-Path -LiteralPath (Join-Path $drive "nzeus")) {
        foreach ($rel in @("videos", "music", "pictures", "nzeus\games\roms\gba", "nzeus\games\cinema\shows", "nzeus\games\cinema\movies", "nzeus\games\web")) {
            New-Item -ItemType Directory -Force -Path (Join-Path $drive $rel) | Out-Null
        }
    }

    Start-Process explorer.exe $drive
    Finish ("Card is now open at $drive.`r`n" +
        "Drop your files into:`r`n" +
        "  - ROMs:     nzeus\games\roms\<system>\ (e.g. gba, psx, nes, snes, gb, gbc, megadrive)`r`n" +
        "  - Videos:   videos\`r`n" +
        "  - Music:    music\`r`n" +
        "  - Pictures: pictures\`r`n`r`n" +
        "IMPORTANT: Close Explorer when done and run CLOSE-CARD.bat BEFORE unplugging the SD card!")
} catch {
    Finish "Could not open the card: $($_.Exception.Message)" 1
}
