param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name='Preparation-20261206-01',
    [string]$SourceProfile='Saved/Loop13GroundingProgressionDiagnostic-01',
    [ValidateRange(0,2)][int]$PriorEarlierQuestLaunches=0
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($Name -notmatch '^Preparation-[A-Za-z0-9-]+$'){throw 'Use a unique Preparation- name'}
$package=(Resolve-Path -LiteralPath $PackageRoot).Path
$exe=Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
$profile=Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence=Join-Path $root "ReviewArtifacts/$Name"
if(Test-Path -LiteralPath $profile){throw 'Preparation requires a new isolated profile'}
$source=(Resolve-Path -LiteralPath (Join-Path $SourceProfile 'Saved/SaveGames')).Path
$sourceSave=Join-Path $source 'NativeWadCampaignTown5Review.sav'
if(!(Test-Path -LiteralPath $sourceSave)){throw 'Missing actual earned Lost City return'}
New-Item -ItemType Directory -Path "$profile/Saved/SaveGames",$evidence | Out-Null
Copy-Item -Path "$source/*" -Destination "$profile/Saved/SaveGames"
$sourceFiles=@((git -c core.safecrlf=false -C $root diff --name-only -- Plugins/AmuletsAndArmorPort/Source),(git -C $root ls-files --others --exclude-standard -- Plugins/AmuletsAndArmorPort/Source)) | ForEach-Object {$_} | Where-Object {$_ -match '\.(cpp|h|cs)$'} | Sort-Object -Unique
$hashes=@($sourceFiles | ForEach-Object {[pscustomobject]@{path=$_;sha256=(Get-FileHash -LiteralPath (Join-Path $root $_)).Hash}})
$manifest=[ordered]@{name=$Name;scope='Actual earned Lost City Priest, Town cash refusal, capped Andrew replays, original Store and prepared L32 entry/reload; no dungeon abort or full campaign claim';sourceCommit=(& git -C $root rev-parse HEAD).Trim();sourceDirtyAtLaunch=($hashes.Count -gt 0);candidateSourceFiles=$hashes;sourceCheckpoint=$sourceSave;sourceCheckpointSha256=(Get-FileHash -LiteralPath $sourceSave).Hash;profile=$profile;executableSha256=(Get-FileHash -LiteralPath $exe).Hash;archives=@(Get-ChildItem -LiteralPath (Join-Path $package 'UnrealAA/Content/Paks') -File | Get-FileHash | Select-Object Path,Hash);maximumEarlierQuestReplays=3;startedUtc=[DateTime]::UtcNow.ToString('o')}
$manifest['runnerSha256']=(Get-FileHash -LiteralPath $PSCommandPath).Hash
$manifest['priorEarlierQuestLaunches']=$PriorEarlierQuestLaunches
$manifest['maximumAdditionalEarlierQuestLaunches']=3-$PriorEarlierQuestLaunches
$manifest | ConvertTo-Json -Depth 9 | Set-Content (Join-Path $evidence 'Invocation.json') -Encoding UTF8
$progress=[ordered]@{passed=$false;complete=$false;maximumEarlierQuestReplays=3;priorEarlierQuestLaunches=$PriorEarlierQuestLaunches;completedReplays=0;launchedReplays=0;phase='Probe';error='';phases=@()}
$progressPath=Join-Path $evidence 'Progress.json'
$wholeDeadline=[DateTime]::UtcNow.AddMinutes(25)
function Check-FrozenInput {
    if((Get-FileHash -LiteralPath $exe).Hash -ne $manifest.executableSha256){throw 'Executable changed between phases'}
    if((Get-FileHash -LiteralPath $sourceSave).Hash -ne $manifest.sourceCheckpointSha256){throw 'Original earned checkpoint changed'}
    $current=@(Get-ChildItem -LiteralPath (Join-Path $package 'UnrealAA/Content/Paks') -File)
    if($current.Count -ne $manifest.archives.Count){throw 'Archive filename set changed'}
    foreach($file in $current){$expected=@($manifest.archives | Where-Object {[IO.Path]::GetFileName($_.Path) -eq $file.Name});if($expected.Count -ne 1 -or (Get-FileHash -LiteralPath $file.FullName).Hash -ne $expected[0].Hash){throw 'Archive changed'}}
}
function Run-Phase([string]$Label,[string]$Map,[string]$Slot,[string]$Mode,[string]$ResultName,[bool]$Render,[int]$Ordinal=0) {
    Check-FrozenInput
    if([DateTime]::UtcNow -gt $wholeDeadline){throw 'Overall preparation test deadline exceeded'}
    $progress.phase=$Label
    $progress | ConvertTo-Json -Depth 9 | Set-Content $progressPath -Encoding UTF8
    $log=Join-Path $root "Saved/Logs/$Name-$Label.log"
    $output=Join-Path $evidence ($ResultName+'.png')
    $renderer=if($Render){'-RenderOffscreen'}else{'-nullrhi'}
    $options=@("$Map`?WadLoad=$Slot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound',$renderer,'-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))","-abslog=$($log.Replace('\','/'))",'-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview $Mode $($output.Replace('\','/')) 512")
    if($Ordinal -gt 0){$options+=@('-WadReviewNamedTactics',"-WadPreparationRepeat=$Ordinal")}
    $native=($options | ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $native += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $native -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle
    @{phase=$Label;processId=$game.Id;startedUtc=[DateTime]::UtcNow.ToString('o');renderer=$renderer;replayOrdinal=$Ordinal} | ConvertTo-Json | Set-Content (Join-Path $evidence "$Label-process.json") -Encoding UTF8
    $deadline=[DateTime]::UtcNow.AddMinutes($(if($Ordinal -gt 0){8}else{5}))
    try{while(!$game.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline -or [DateTime]::UtcNow -gt $wholeDeadline){throw 'Bounded phase deadline exceeded'}};$exitCode=$game.ExitCode}
    finally{if(!$game.HasExited){Stop-Process -Id $game.Id -Force}}
    $text=Get-Content -LiteralPath $log -Raw
    $resultPath=Join-Path $evidence ($ResultName+'.json')
    $result=Get-Content -LiteralPath $resultPath -Raw | ConvertFrom-Json
    $passed=$exitCode -eq 0 -and $text -notmatch 'LogTemp: Error:|Fatal error|WAD player defeated at' -and $result.passed -and $result.complete -and $text -match 'Native WAD port review finished'
    $progress.phases+=@{phase=$Label;passed=$passed;result=$resultPath}
    if($Ordinal -gt 0){Copy-Item -LiteralPath $resultPath -Destination (Join-Path $evidence "Preparation-replay-$Ordinal.json")}
    Get-Content -LiteralPath $log | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} | Set-Content (Join-Path $evidence "$Label-events.log") -Encoding UTF8
    $progress | ConvertTo-Json -Depth 9 | Set-Content $progressPath -Encoding UTF8
    if(!$passed){throw "$Label did not pass; inspect $log"}
    Check-FrozenInput
    Write-Output "Passed $Label"
}
try {
    Run-Phase 'Probe' '/Game/Maps/WadTown' 'NativeWadCampaignTown5Review' 'preparationprobe' 'Preparation-probe' $true
    $decision=(Get-Content (Join-Path $evidence 'Preparation-probe.json') -Raw | ConvertFrom-Json).decision
    while($decision -eq 'ReplayEarlierQuest'){
        if($progress.launchedReplays+$PriorEarlierQuestLaunches -ge 3){throw 'Three earlier-quest launch limit reached, including prior diagnostic launches'}
        $ordinal=$progress.launchedReplays+1
        $progress.launchedReplays=$ordinal
        $progress | ConvertTo-Json -Depth 9 | Set-Content $progressPath -Encoding UTF8
        $slot=if($ordinal -eq 1){'NativeWadPreparationPartial'}else{'NativeWadCampaignTown1Review'}
        Run-Phase "Replay-$ordinal" '/Game/Maps/WadTown' $slot 'preparationjourney' 'QuestReplay-journey' $false $ordinal
        $result=Get-Content (Join-Path $evidence 'QuestReplay-journey.json') -Raw | ConvertFrom-Json
        if($result.completed_replays -ne $ordinal){throw 'Replay count differs from actual completed run'}
        $progress.completedReplays=$ordinal
        $decision=$result.preparation_decision
    }
    if($decision -ne 'Ready'){throw "Preparation stopped with policy decision $decision"}
    Run-Phase 'Complete' '/Game/Maps/WadTown' 'NativeWadCampaignTown1Review' 'preparationcomplete' 'Preparation-complete' $true
    Run-Phase 'Reload' '/Game/Maps/L32' 'NativeWadPreparationReadyL32' 'preparationreload' 'Preparation-reload' $false
    $progress.passed=$true;$progress.complete=$true;$progress.phase='Stopped after successful prepared arrival and reload'
}catch{$progress.error=$_.Exception.Message;throw}
finally{$progress | ConvertTo-Json -Depth 9 | Set-Content $progressPath -Encoding UTF8}
"Preparation passed with $($progress.completedReplays) earlier-quest replay(s); no further run queued. Evidence: $evidence"
