# NzeusCard.psm1 - legacy compatibility shim forwarding to ArcadiaCard.psm1.
# Kept so older downloaded copies of Project Arcadia Manager / update.bat continue to work.
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$target = Join-Path $here "ArcadiaCard.psm1"
if (-not (Test-Path $target)) {
    $url = "https://raw.githubusercontent.com/mehuljain866/Project-Arcadia/main/more/installer/ArcadiaCard.psm1"
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $target -TimeoutSec 30 | Out-Null
    } catch {
        throw "ArcadiaCard.psm1 not found alongside NzeusCard.psm1 and download failed: $($_.Exception.Message)"
    }
}
Import-Module $target -Force -Global

# Re-export renamed ArcadiaCard functions under legacy names
$aliases = @{
    "Set-NzeusTestHook"           = "Set-ArcadiaTestHook"
    "Invoke-NzeusSaveBoardFile"   = "Invoke-ArcadiaSaveBoardFile"
    "Invoke-NzeusNewCard"         = "Invoke-ArcadiaNewCard"
    "Get-NzeusFileList"           = "Get-ArcadiaFileList"
    "Get-NzeusGamesSize"          = "Get-ArcadiaGamesSize"
    "Remove-NzeusGames"           = "Remove-ArcadiaGames"
    "Install-NzeusFiles"          = "Install-ArcadiaFiles"
    "Test-NzeusFiles"             = "Test-ArcadiaFiles"
    "Uninstall-NzeusFiles"        = "Uninstall-ArcadiaFiles"
    "Invoke-NzeusInstall"         = "Invoke-ArcadiaInstall"
    "Get-NzeusNoStockReason"      = "Get-ArcadiaNoStockReason"
    "Invoke-NzeusUninstall"       = "Invoke-ArcadiaUninstall"
    "Invoke-NzeusCollectLogs"     = "Invoke-ArcadiaCollectLogs"
    "Initialize-NzeusGamesFolder" = "Initialize-ArcadiaGamesFolder"
    "Invoke-NzeusAddGames"        = "Invoke-ArcadiaAddGames"
}
foreach ($k in $aliases.Keys) {
    Set-Alias -Name $k -Value $aliases[$k] -Scope Global
}
Export-ModuleMember -Alias * -Function *
