param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name='L22Finish-20261207-01'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($Name -notmatch '^L22Finish-[A-Za-z0-9-]+$'){throw 'Use a unique L22Finish- name'}
$package=(Resolve-Path -LiteralPath $PackageRoot).Path
$exe=Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
$archive=Join-Path $root 'ReviewArtifacts/L22Crossing-20261206-01/Checkpoints/Fixed'
$evidence=Join-Path $root "ReviewArtifacts/$Name"
$profile=Join-Path $root "Saved/Loop13-${Name}Profile"
foreach($path in @($profile,$evidence)){if(Test-Path -LiteralPath $path){throw 'L22 finish requires new isolated directories'}}
New-Item -ItemType Directory -Path "$profile/Saved/SaveGames",$evidence | Out-Null
Copy-Item -Path "$archive/*" -Destination "$profile/Saved/SaveGames"
$sources=@(Get-ChildItem -LiteralPath $archive -File | ForEach-Object {@{name=$_.Name;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash}})
$sourcePaths=@((& git -c core.safecrlf=false -C $root diff --name-only -- Plugins/AmuletsAndArmorPort/Source),(& git -C $root ls-files --others --exclude-standard -- Plugins/AmuletsAndArmorPort/Source)) | ForEach-Object {$_} | Where-Object {$_ -match '\.(cpp|h)$'} | Sort-Object -Unique
$manifest=[ordered]@{scope='Actual earned L22 point72 continuation through journal, plate and original Town return; independent same-build reload; not a fresh campaign';sourceCommit=(& git -C $root rev-parse HEAD).Trim();sourceDirtyAtBuild=($sourcePaths.Count -gt 0);candidateSourceFiles=@($sourcePaths | ForEach-Object {@{path=$_;sha256=(Get-FileHash -LiteralPath (Join-Path $root $_)).Hash}});sourceArchive=$archive;sourceFiles=$sources;profile=$profile;runnerSha256=(Get-FileHash -LiteralPath $PSCommandPath).Hash;executableSha256=(Get-FileHash -LiteralPath $exe).Hash;archives=@(Get-ChildItem -LiteralPath (Join-Path $package 'UnrealAA/Content/Paks') -File | Get-FileHash | Select-Object Path,Hash);freshCampaignLaunches=0;journeyLaunches=1;startedUtc=[DateTime]::UtcNow.ToString('o')}
$manifest | ConvertTo-Json -Depth 7 | Set-Content "$evidence/Invocation.json" -Encoding UTF8
function Frozen {
    if((Get-FileHash -LiteralPath $exe).Hash -ne $manifest.executableSha256){throw 'Executable changed between phases'}
    foreach($file in $sources){if((Get-FileHash -LiteralPath (Join-Path $archive $file.name)).Hash -ne $file.sha256){throw 'Original archived source changed'}}
    foreach($file in $manifest.archives){if((Get-FileHash -LiteralPath $file.Path).Hash -ne $file.Hash){throw 'Packaged content changed'}}
}
function Run-Phase([string]$Label,[bool]$Reload) {
    Frozen
    $map=if($Reload){'WadTown'}else{'L22'}
    $slot=if($Reload){'NativeWadL22FinishTown'}else{'NativeWadL22CrossingVerified'}
    $mode=if($Reload){'l22finishreload'}else{'l22finish'}
    $renderer=if($Reload){'-RenderOffscreen'}else{'-nullrhi'}
    $result=if($Reload){'L22Finish-reload.json'}else{'L22Finish-journey.json'}
    $log=Join-Path $root "Saved/Logs/$Name-$Label.log";$output=Join-Path $evidence "$Label.png"
    $options=@("/Game/Maps/$map`?WadLoad=$slot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound',$renderer,'-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))","-abslog=$($log.Replace('\','/'))",'-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview $mode $($output.Replace('\','/')) 512")
    $arguments=($options | ForEach-Object {'"'+$_+'"'}) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $arguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle;$deadline=[DateTime]::UtcNow.AddMinutes($(if($Reload){3}else{8}))
    @{processId=$game.Id;slot=$slot;mode=$mode;startedUtc=[DateTime]::UtcNow.ToString('o');rendered=$Reload} | ConvertTo-Json | Set-Content "$evidence/$Label-process.json" -Encoding UTF8
    try{while(!$game.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline){throw 'Bounded first-quest phase deadline exceeded'}};$exitCode=$game.ExitCode}
    finally{if(!$game.HasExited){Stop-Process -Id $game.Id -Force}}
    $text=Get-Content -LiteralPath $log -Raw
    Get-Content -LiteralPath $log | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} | ForEach-Object {$_.TrimEnd()} | Set-Content "$evidence/$Label-events.log" -Encoding UTF8
    $resultPath=Join-Path $evidence $result
    if(!(Test-Path -LiteralPath $resultPath)){
        @{passed=$false;complete=$false;phase=$Label;exitCode=$exitCode;reason='Native route ended before independent completion witness';log=$log} | ConvertTo-Json | Set-Content "$evidence/Review.json" -Encoding UTF8
        throw "$Label ended without a completion witness; see $log"
    }
    $proof=Get-Content -LiteralPath $resultPath -Raw | ConvertFrom-Json
    if($exitCode -ne 0 -or !$proof.passed -or !$proof.complete -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or $text -notmatch 'Native WAD port review finished'){throw "$Label did not pass; see $log"}
    if(!$Reload -and $text -notmatch 'turned in the journal for ten gold'){throw 'Missing original controller first-quest completion marker'}
    Frozen
    Write-Output "Passed first-quest $Label"
}
Run-Phase 'Journey' $false
Run-Phase 'Reload' $true
@{passed=$true;complete=$true;freshCampaignLaunches=0;journeyLaunches=1;independentReload=$true;sameExecutableAndContent=$true;sourceArchiveUnchanged=$true;scope='Earned remaining L22 route and first-quest turn-in/reload only; no full campaign claim'} | ConvertTo-Json | Set-Content "$evidence/Review.json" -Encoding UTF8
