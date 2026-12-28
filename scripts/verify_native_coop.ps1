[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9][A-Za-z0-9_-]{0,49}$')][string]$Name,
    [ValidateRange(1024,65000)][int]$Port=17777,
    [switch]$Three,
    [switch]$Circuit,
    [switch]$Impaired,
    [string]$Editor='M:\Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$folder=(Join-Path $root "Saved/NetworkReview/$Name").Replace('\','/')
if (Test-Path -LiteralPath $folder) { throw "Choose a new review name, preserving $folder" }
$null=New-Item -ItemType Directory -Path $folder
$profiles=@('Host','Guest')
if ($Three) { $profiles+='Scout' }
$project=Join-Path $root 'UnrealAA.uproject'
function Measure-CoopInputs {
    foreach($file in @($Editor,$project,$PSCommandPath,(Join-Path $root 'Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll')) +
        @(Get-ChildItem -LiteralPath (Join-Path $root 'Plugins/AmuletsAndArmorPort/Source') -File -Recurse | Sort-Object FullName | ForEach-Object {$_.FullName})) {
        (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
    }
}
$before=@(Measure-CoopInputs)
$before | Set-Content -LiteralPath "$folder/inputs.txt"
foreach ($reload in @($false,$true)) {
    $dir=$folder
    if ($reload) {
        $dir="$folder/Reload"
        $null=New-Item -ItemType Directory -Path $dir
    }
    $running=@{}
    try {
        foreach ($peer in $profiles) {
            $profileDir="$folder/$peer"
            if (!$reload) { $null=New-Item -ItemType Directory -Path $profileDir }
            $options=@($project,'/Game/Maps/WadTown?WadSkipTitle','-game','-unattended','-nop4','-nosplash','-nosound',
                '-NoEOS','-NoSteam','-NoLiveCoding','-nullrhi','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback',
                '-FORCELOGFLUSH','-NoVSync','-MULTIHOME=127.0.0.1','-ExecCmds=t.MaxFPS 45',
                "-UserDir=$profileDir","-abslog=$dir/$peer.log","-WadCoopReview=$peer","-WadCoopDir=$folder","-WadCoopEndpoint=127.0.0.1:$Port")
            if ($peer -eq 'Host') { $options+="-port=$Port" }
            if ($Three) { $options+='-WadCoopThree' }
            if ($reload) { $options+='-WadCoopReload' }
            if ($Circuit) { $options+='-WadCoopCircuit' }
            if ($Impaired -and $peer -ne 'Host') { $options+=@('-PktLag=50','-PktLoss=2') }
            $line=($options | ForEach-Object {'"'+$_+'"'}) -join ' '
            $running[$peer]=Start-Process -FilePath $Editor -ArgumentList $line -WorkingDirectory (Split-Path -Parent $Editor) -WindowStyle Hidden -PassThru
            Write-Host "$peer PID $($running[$peer].Id) $dir"
        }
        $deadline=[DateTime]::UtcNow.AddSeconds($(if($Circuit -and !$reload){1800}else{240}))
        do {
            Start-Sleep -Seconds 1
            if ([DateTime]::UtcNow -gt $deadline -or (Test-Path -LiteralPath "$dir/failed")) { throw "Timed out or peer failed. Inspect $dir" }
            foreach ($peer in $profiles) {
                if ($running[$peer].HasExited -and ($running[$peer].ExitCode -ne 0 -or !(Test-Path -LiteralPath "$dir/$peer.pass"))) {
                    throw "$peer exited without success. Inspect $dir/$peer.log"
                }
            }
        } while (@($running.Values | Where-Object {!$_.HasExited}).Count)
        foreach ($peer in $profiles) {
            $log=Get-Content -LiteralPath "$dir/$peer.log" -Raw
            $maps=if ($reload) {0} elseif($Circuit) {30} else {1}
            if ($log -notmatch "WAD REVIEW PASS $peer maps=$maps " -or $log -match 'Fatal error:|Ensure condition failed|Assertion failed|LogNet: Error:|LogTemp: Error:') {
                throw "Invalid $peer run. Inspect $dir/$peer.log"
            }
            Write-Host "$peer passed $maps maps"
        }
    }
    finally {
        foreach ($proc in $running.Values) {
            if (!$proc.HasExited) { Stop-Process -InputObject $proc -Force -ErrorAction SilentlyContinue; $null=$proc.WaitForExit(15000) }
            $proc.Dispose()
        }
    }
}
$after=@(Measure-CoopInputs)
if (($before -join ',') -ne ($after -join ',')) { throw 'Source or modules changed during verification.' }
[pscustomobject]@{name=$Name;peers=$profiles;reload=$true;circuit=$Circuit.IsPresent;impaired=$Impaired.IsPresent;verified=$true;utc=[datetime]::UtcNow.ToString('o')} |
    ConvertTo-Json | Set-Content -LiteralPath "$folder/result.json"
Write-Host "Verified session and cold restart in $folder"
