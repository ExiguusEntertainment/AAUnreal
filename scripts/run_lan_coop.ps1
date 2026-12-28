# Interactive helper for two or more development PCs on a trusted LAN.
# No discovery packets, external address lookups or system setting changes.
[CmdletBinding()]
param([switch]$Check)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot

function Test-PrivateLanAddress([System.Net.IPAddress]$Address) {
    if ($Address.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork) { return $false }
    $octets=$Address.GetAddressBytes()
    return ($octets[0] -eq 10 -or
        ($octets[0] -eq 172 -and $octets[1] -ge 16 -and $octets[1] -le 31) -or
        ($octets[0] -eq 192 -and $octets[1] -eq 168))
}

function Get-LocalLanOptions {
    foreach ($adapter in [System.Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
        if ($adapter.OperationalStatus -ne 'Up' -or $adapter.NetworkInterfaceType -eq 'Loopback') { continue }
        $properties=$adapter.GetIPProperties()
        foreach ($entry in $properties.UnicastAddresses) {
            if (Test-PrivateLanAddress $entry.Address) {
                [pscustomobject]@{
                    Name=$adapter.Name
                    Endpoint=$entry.Address.ToString()+':7777'
                    Gateway=($properties.GatewayAddresses.Count -gt 0)
                }
            }
        }
    }
}

foreach ($file in @('UnrealAA.uproject','scripts/run_game.ps1','Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll')) {
    if (!(Test-Path -LiteralPath (Join-Path $root $file) -PathType Leaf)) {
        throw "Missing $file. Build UnrealAAEditor Win64 Development on the Networking branch first."
    }
}

Write-Host 'Use matching Networking builds on the same trusted LAN.'
if ((Get-Command git.exe -ErrorAction SilentlyContinue) -and (Test-Path -LiteralPath (Join-Path $root '.git'))) {
    $revision=git.exe -C $root rev-parse --short=12 HEAD
    if ($LASTEXITCODE -eq 0) { Write-Host "Checkout revision $revision. Rebuild after changing code." }
}
Write-Host 'HOST  Press Alt+H at character selection. Pick a name and class, then Enter.'
$choices=@(Get-LocalLanOptions | Sort-Object -Property @{Expression='Gateway';Descending=$true},Name,Endpoint)
if ($choices.Count -eq 0) {
    Write-Host 'No private IPv4 address found on an active adapter. Check your network before hosting.'
} else {
    Write-Host 'If hosting, give the other players the address for your shared network.'
    foreach ($choice in $choices) { Write-Host ("  {0,-23} {1}" -f $choice.Endpoint,$choice.Name) }
}
Write-Host 'JOIN  Press Alt+J. Enter a different name, Tab to the address and type the HOST address.'
Write-Host 'Use the same name, profile and host address next time to reconnect.'
Write-Host 'COM   Type /party to see who joined. The host picks the quest in Town Hall.'
if ($Check) { return }
& (Join-Path $PSScriptRoot 'run_game.ps1')
