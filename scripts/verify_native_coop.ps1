[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9][A-Za-z0-9_-]{0,49}$')][string]$Name,
    [ValidateRange(1024,65000)][int]$Port=17777,
    [switch]$Three,
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9_-]{0,49}$')][string]$RestoreFrom,
    [switch]$Circuit,
    [ValidateRange(0,7)][int]$EarnThrough=0,
    [switch]$Impaired,
    [string]$Editor='M:\Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)
$ErrorActionPreference='Stop'
if ($EarnThrough -and ($Circuit -or $Three)) { throw 'The input route uses a fresh Host and Guest only.' }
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
if ($RestoreFrom) {
    # Restore into a new test directory. Preserve all earlier evidence.
    $previous=Join-Path $root "Saved/NetworkReview/$RestoreFrom"
    foreach ($peer in $profiles) {
        $suffix=if ($EarnThrough) { "$peer/Loop13-Cooperative-ShippingRehearsal/Saved/SaveGames" } else { "$peer/Saved/SaveGames" }
        $null=New-Item -ItemType Directory -Force -Path "$folder/$suffix"
        Copy-Item -LiteralPath "$previous/$peer.expected" -Destination "$folder/$peer.expected"
        Get-ChildItem -LiteralPath "$previous/$suffix" -File | Where-Object { $_.Name -match '^Wad(Coop_[A-Fa-f0-9]+\.sav|Peer_[A-Fa-f0-9_]+\.id)$' } |
            ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination "$folder/$suffix" }
    }
}
foreach ($reload in @($false,$true)) {
    if ($RestoreFrom -and !$reload) { continue }
    $dir=$folder
    if ($reload) {
        $dir="$folder/Reload"
        $null=New-Item -ItemType Directory -Path $dir
    }
    $running=@{}
    try {
        foreach ($peer in $profiles) {
            $profileDir="$folder/$peer"
            if ($EarnThrough) { $profileDir+='/Loop13-Cooperative-ShippingRehearsal' }
            if (!$reload) { $null=New-Item -ItemType Directory -Path $profileDir -Force }
            $options=@($project,'/Game/Maps/WadTown?WadSkipTitle','-game','-unattended','-nop4','-nosplash','-nosound',
                '-NoEOS','-NoSteam','-NoLiveCoding','-nullrhi','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback',
                '-FORCELOGFLUSH','-NoVSync','-MULTIHOME=127.0.0.1','-ExecCmds=t.MaxFPS 45',
                "-UserDir=$profileDir","-abslog=$dir/$peer.log","-WadCoopReview=$peer","-WadCoopDir=$folder","-WadCoopEndpoint=127.0.0.1:$Port")
            if ($peer -eq 'Host') { $options+="-port=$Port" }
            if ($EarnThrough -and !$reload) {
                $options+="-WadCoopEarnThrough=$EarnThrough"
                if ($peer -eq 'Host') {
                    $options+=@('-WadCoopInputs','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport','-WadReviewFireWand','-ResX=640','-ResY=400','-UseFixedTimeStep','-FPS=60')
                    $options=$options -replace 't.MaxFPS 45','t.MaxFPS 60'
                }
            }
            if ($Three) { $options+='-WadCoopThree' }
            if ($reload) { $options+='-WadCoopReload' }
            if ($Circuit) { $options+='-WadCoopCircuit' }
            if ($Impaired -and $peer -ne 'Host') { $options+=@('-PktLag=50','-PktLoss=2') }
            $line=($options | ForEach-Object {'"'+$_+'"'}) -join ' '
            $running[$peer]=Start-Process -FilePath $Editor -ArgumentList $line -WorkingDirectory (Split-Path -Parent $Editor) -WindowStyle Hidden -PassThru
            Write-Host "$peer PID $($running[$peer].Id) $dir"
        }
        $deadline=[DateTime]::UtcNow.AddSeconds($(if($EarnThrough -and !$reload){7200}elseif($Circuit -and !$reload){1800}else{240}))
        do {
            Start-Sleep -Seconds 1
            if ([DateTime]::UtcNow -gt $deadline -or (Test-Path -LiteralPath "$dir/failed")) { throw "Timed out or peer failed. Inspect $dir" }
            if ($EarnThrough -and !$reload -and (Test-Path -LiteralPath "$dir/Host.log") -and
                (Select-String -LiteralPath "$dir/Host.log" -SimpleMatch 'Native WAD port review finished' -Quiet) -and
                !(Test-Path -LiteralPath "$dir/done")) { throw "Input driver stopped before the requested return. Inspect $dir/Host.log" }
            foreach ($peer in $profiles) {
                if ($running[$peer].HasExited -and ($running[$peer].ExitCode -ne 0 -or !(Test-Path -LiteralPath "$dir/$peer.pass"))) {
                    throw "$peer exited without success (code $($running[$peer].ExitCode)). Inspect $dir/$peer.log"
                }
            }
        } while (@($running.Values | Where-Object {!$_.HasExited}).Count)
        foreach ($peer in $profiles) {
            $log=Get-Content -LiteralPath "$dir/$peer.log" -Raw
            $maps=if ($reload) {0} elseif($EarnThrough) { ([regex]::Matches($log,'WAD REVIEW earned map ')).Count } elseif($Circuit) {30} else {1}
            if ($EarnThrough -and !$reload -and ($maps -lt 5 -or ($peer -eq 'Host' -and ([regex]::Matches($log,'WAD REVIEW earned return ')).Count -ne $EarnThrough))) { throw 'Missing earned return evidence' }
            if ($log -notmatch "WAD REVIEW PASS $peer maps=$maps " -or $log -match 'Fatal error:|Ensure condition failed|Assertion failed|LogNet: Error:|LogTemp: Error:') {
                throw "Invalid $peer run. Inspect $dir/$peer.log"
            }
            if ($Impaired -and $peer -ne 'Host' -and ($log -notmatch 'PktLoss set to 2' -or $log -notmatch 'PktLag set to 50')) {
                throw "Missing packet simulation evidence for $peer"
            }
            if (!$reload -and $Three -and $peer -eq 'Scout' -and $log -notmatch 'WAD REVIEW rejected duplicate guest') { throw 'Duplicate name probe did not run' }
            if ($log -match 'WAD COOP arrival timeout:') { throw "One or more arrivals timed out in $dir/$peer.log" }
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
[pscustomobject]@{name=$Name;peers=$profiles;reload=$true;circuit=$Circuit.IsPresent;earnedQuests=$(if($RestoreFrom){0}else{$EarnThrough});restoredFrom=$RestoreFrom;impaired=$Impaired.IsPresent;verified=$true;utc=[datetime]::UtcNow.ToString('o')} |
    ConvertTo-Json | Set-Content -LiteralPath "$folder/result.json"
if ($RestoreFrom) { Write-Host "Verified cold restart from $RestoreFrom in $folder" }
else { Write-Host "Verified session and cold restart in $folder" }
