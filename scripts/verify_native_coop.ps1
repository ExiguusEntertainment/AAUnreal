[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9][A-Za-z0-9_-]{0,49}$')][string]$Name,
    [ValidateRange(1024,65000)][int]$Port=17777,
    [switch]$Three,
    [switch]$Four,
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9_-]{0,49}$')][string]$RestoreFrom,
    [ValidateRange(0,6)][int]$AfterQuest=0,
    [switch]$Circuit,
    [ValidateRange(0,7)][int]$EarnThrough=0,
    [switch]$Impaired,
    [switch]$Rendered,
    [switch]$Dungeon,
    [string]$Editor='M:\Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)
$ErrorActionPreference='Stop'
if ($Four) { $Three=$true }
if ($Dungeon -and ($Three -or $Circuit -or $EarnThrough -or $RestoreFrom -or $Rendered)) { throw 'Dungeon review uses a fresh pair for L30.' }
if ($Rendered -and ($Three -or $Circuit -or $EarnThrough -or $RestoreFrom)) { throw 'Rendered review uses a fresh pair for L30.' }
if ($EarnThrough -and ($Circuit -or $Three)) { throw 'The input route uses a Host and Guest only.' }
if ($AfterQuest -and (!$RestoreFrom -or $AfterQuest -ge $EarnThrough)) { throw 'Specify -RestoreFrom and an earned target beyond -AfterQuest.' }
$root=Split-Path -Parent $PSScriptRoot
$folder=(Join-Path $root "Saved/NetworkReview/$Name").Replace('\','/')
if (Test-Path -LiteralPath $folder) { throw "Choose a new review name, preserving $folder" }
$null=New-Item -ItemType Directory -Path $folder
$profiles=@('Host','Guest')
if ($Three) { $profiles+='Scout' }
if ($Four) { $profiles+='Knight' }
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
    $checkpoint=$previous
    if ($AfterQuest) {
        $returns=@(Select-String -LiteralPath "$previous/Host.log" -Pattern 'WAD REVIEW earned return (\d+) ')
        $visit=-1
        for ($i=0;$i -lt $returns.Count;$i++) {
            # A paid replay of an earlier quest keeps the active shop tier.
            # Both characters must still match its receipts on loading.
            $completed=1+[int]$returns[$i].Matches[0].Groups[1].Value
            if ($completed -gt $AfterQuest) { break }
            $receipt="$previous/Return-$i/Host.expected"
            if (Test-Path -LiteralPath $receipt) {
                if ((Get-Content -LiteralPath $receipt -Raw) -match "\btier=$AfterQuest\b") { $visit=$i }
            } elseif ($completed -eq $AfterQuest) { $visit=$i }
        }
        if ($visit -lt 0) { throw "Missing earlier return for quest $AfterQuest" }
        if (Test-Path -LiteralPath "$previous/Return-$visit") { $checkpoint="$previous/Return-$visit" }
        elseif ($visit -ne $returns.Count-1) { throw 'No checkpoint for this earlier return.' }
    }
    foreach ($peer in $profiles) {
        $suffix=if ($EarnThrough) { "$peer/Loop13-Cooperative-ShippingRehearsal/Saved/SaveGames" } else { "$peer/Saved/SaveGames" }
        $null=New-Item -ItemType Directory -Force -Path "$folder/$suffix"
        $receipt=if ($AfterQuest) { 'initial' } else { 'expected' }
        Copy-Item -LiteralPath "$checkpoint/$peer.expected" -Destination "$folder/$peer.$receipt"
        $saveSource=if ($peer -eq 'Host' -and $checkpoint -ne $previous) { $checkpoint } else { "$previous/$suffix" }
        Get-ChildItem -LiteralPath $saveSource -File | Where-Object { $_.Name -match '^Wad(Coop_[A-Fa-f0-9]+\.sav|Peer_[A-Fa-f0-9_]+\.id)$' } |
            ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination "$folder/$suffix" }
    }
}
foreach ($reload in @($false,$true)) {
    if ($RestoreFrom -and !$AfterQuest -and !$reload) { continue }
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
            if ($Rendered -and !$reload) {
                $options=$options -replace '^-nullrhi$','-RenderOffscreen'
                $options+=@('-WadCoopRendered','-ResX=960','-ResY=600','-windowed')
            }
            if ($peer -eq 'Host') { $options+="-port=$Port" }
            if ($EarnThrough -and !$reload) {
                $options+="-WadCoopEarnThrough=$EarnThrough"
                if ($AfterQuest) { $options+="-WadCoopAfterQuest=$AfterQuest" }
                if ($peer -eq 'Host') {
                    $options+=@('-WadCoopInputs','-FixedSeed','-benchmark','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport','-WadReviewFireWand','-ResX=640','-ResY=400','-UseFixedTimeStep','-FPS=60')
                    $options=$options -replace 't.MaxFPS 45','t.MaxFPS 0'
                }
            }
            if ($Three) { $options+='-WadCoopThree' }
            if ($Four) { $options+='-WadCoopFour' }
            if ($reload) { $options+='-WadCoopReload' }
            if ($Dungeon) { $options+='-WadCoopDungeon' }
            if ($Circuit) { $options+='-WadCoopCircuit' }
            if ($Impaired -and $peer -ne 'Host') { $options+=@('-PktLag=50','-PktLoss=2') }
            $line=($options | ForEach-Object {'"'+$_+'"'}) -join ' '
            $running[$peer]=Start-Process -FilePath $Editor -ArgumentList $line -WorkingDirectory (Split-Path -Parent $Editor) -WindowStyle Hidden -PassThru
            Write-Host "$peer PID $($running[$peer].Id) $dir"
        }
        $deadline=[DateTime]::UtcNow.AddSeconds($(if($EarnThrough -and !$reload){10800}elseif($Circuit -and !$reload){1800}else{240}))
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
            if ($EarnThrough -and !$reload) {
                if ($maps -lt 1) { throw "No earned levels for $peer" }
                if ($peer -eq 'Host') {
                    $quests=@([regex]::Matches($log,'WAD REVIEW earned return (\d+) ') | ForEach-Object { [int]$_.Groups[1].Value } | Where-Object { $_ -ge $AfterQuest } | Select-Object -Unique)
                    if (($quests -join ',') -ne (($AfterQuest..($EarnThrough-1)) -join ',')) { throw 'Incorrect earned return sequence' }
                }
            }
            if ($log -notmatch "WAD REVIEW PASS $peer maps=$maps " -or $log -match 'Fatal error:|Ensure condition failed|Assertion failed|LogNet: Error:|LogTemp: Error:') {
                throw "Invalid $peer run. Inspect $dir/$peer.log"
            }
            if ($Impaired -and $peer -ne 'Host' -and ($log -notmatch 'PktLoss set to 2' -or $log -notmatch 'PktLag set to 50')) {
                throw "Missing packet simulation evidence for $peer"
            }
            if (!$reload -and $Three -and $peer -eq 'Scout' -and $log -notmatch 'WAD REVIEW rejected duplicate guest') { throw 'Duplicate name probe did not run' }
            if ($Dungeon -and !$reload) {
                if ($peer -eq 'Host' -and $log -notmatch 'Cast Pull for 200 mana') { throw 'Missing server spell proof' }
                if ($peer -eq 'Guest' -and $log -notmatch 'WAD REVIEW guest Pull confirmed mana') { throw 'Missing guest mana proof' }
            }
            if ($Dungeon -and $reload) {
                if ($log -notmatch 'WAD REVIEW shared L30 authority=\d door147=72\.25 light14=173') { throw "Missing restored world for $peer" }
                if ($peer -eq 'Host' -and $log -notmatch 'WAD REVIEW restored guest position') { throw 'Missing restored guest location' }
            }
            if (!$reload -and !$EarnThrough -and !$Dungeon -and $peer -ne 'Host') {
                $returns=if ($Circuit) {7} else {1}
                if (([regex]::Matches($log,'WAD REVIEW read personal quest result ')).Count -ne $returns) { throw "Missing personal results for $peer" }
                if ($peer -eq 'Scout' -and $log -notmatch 'WAD REVIEW simultaneous guest requests bought one potion') { throw 'Missing guest purchase proof' }
            }
            if (!$reload -and $Four -and $peer -eq 'Host' -and $log -notmatch 'WAD REVIEW two clients claimed the same drop, one item granted') { throw 'Missing pickup contention evidence' }
            if ($log -match 'WAD COOP arrival timeout:') { throw "One or more arrivals timed out in $dir/$peer.log" }
            if ($Rendered -and !$reload) {
                foreach ($view in 'Setup','Town','L30') {
                    if ((Get-Item -LiteralPath "$dir/$peer-$view.png").Length -lt 1024) { throw "Invalid $peer screenshot for $view" }
                }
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
[pscustomobject]@{name=$Name;peers=$profiles;reload=$true;circuit=$Circuit.IsPresent;earnedQuests=$(if($RestoreFrom -and !$AfterQuest){0}else{$EarnThrough-$AfterQuest});afterQuest=$AfterQuest;restoredFrom=$RestoreFrom;impaired=$Impaired.IsPresent;rendered=$Rendered.IsPresent;dungeon=$Dungeon.IsPresent;verified=$true;utc=[datetime]::UtcNow.ToString('o')} |
    ConvertTo-Json | Set-Content -LiteralPath "$folder/result.json"
if ($RestoreFrom -and !$AfterQuest) { Write-Host "Verified cold restart from $RestoreFrom in $folder" }
else { Write-Host "Verified session and cold restart in $folder" }
