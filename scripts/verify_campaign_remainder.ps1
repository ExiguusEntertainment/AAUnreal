param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'CampaignRemainder-20261210-01',
    [ValidateSet('L153','L73')][string]$SourceStage = 'L153',
    [string]$SourceProfile = 'Saved/Loop13-Fresh-20261210-15Profile'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($SourceStage -eq 'L73' -and !$PSBoundParameters.ContainsKey('SourceProfile')) {
    $SourceProfile = 'Saved/Loop13-CampaignRemainder-20261210-01Profile'
}
$startMap = if($SourceStage -eq 'L73'){'L73'}else{'L153'}
$controllerMode = if($SourceStage -eq 'L73'){'campaignl73chain'}else{'campaignl153chain'}
$resumeFlag = if($SourceStage -eq 'L73'){'-WadReviewL73DoorResume'}else{'-WadReviewL153DoorResume'}
$requiredQuestIds = @(2,3,4,5,6)
$requiredMapIds = @(231,75,10,12,51,52,41,44,74,73,72,32,71,70,61,40)
if($SourceStage -eq 'L73'){$requiredQuestIds=@(5,6);$requiredMapIds=@(72,32,71,70,61,40)}
if ($Name -notmatch '^CampaignRemainder-[A-Za-z0-9-]+$') { throw 'Use a unique CampaignRemainder- name.' }
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'campaign remainder requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$saveDirectory = $null
$review = [ordered]@{
    passed=$false;complete=$false;phase='Setup';error='';profile=$profile;sourceStage=$SourceStage
    scope=if($SourceStage -eq 'L73'){'Actual earned L73 post-combat failure continuation through the rest of Lost City and Destruction. No earlier quest completion is claimed. Controller continuation only, not a fresh campaign, final reload, or passed campaign-observer proof; unchanged saved bytes and no supplied resources.'}else{'Actual earned Fresh15 L153 closed-door failure continuation through the rest of Elmore and quests 3 through 6. Controller continuation only: not a fresh campaign, independent reload, or passed campaign-observer proof. Original checkpoint bytes are copied unchanged; no supplied position or resources.'}
    maximumJourneyLaunches=1;journeyLaunches=0;automaticRetries=0;freshCampaignLaunches=0
    independentReload=$false;startedUtc=[DateTime]::UtcNow.ToString('o')
}
function Write-Review {
    $review | ConvertTo-Json -Depth 9 | Set-Content -LiteralPath $reviewPath -Encoding UTF8
}
function Get-Hashes([string]$Directory) {
    @(Get-ChildItem -LiteralPath $Directory -File | Sort-Object Name | ForEach-Object {
        [pscustomobject]@{name=[string]$_.Name;path=[string]$_.FullName;sha256=[string](Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
    })
}
function Assert-SourceFiles {
    foreach ($file in $manifest.sourceFiles) {
        if (!(Test-Path -LiteralPath $file.path -PathType Leaf) -or
            [string](Get-FileHash -LiteralPath $file.path -Algorithm SHA256).Hash -ne $file.sha256) {
            throw "Original earned source changed: $($file.name)."
        }
    }
}
function Assert-FrozenInputs {
    if ([string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $manifest.executableSha256) { throw 'Packaged executable changed.' }
    $current = @(Get-ChildItem -LiteralPath $pakDirectory -File)
    if ($current.Count -ne $manifest.archives.Count) { throw 'Packaged archive filename set changed.' }
    foreach ($file in $current) {
        $match = @($manifest.archives | Where-Object { $_.name -ceq $file.Name })
        if ($match.Count -ne 1 -or [string](Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne $match[0].sha256) {
            throw "Packaged archive changed: $($file.Name)."
        }
    }
    foreach ($file in $manifest.candidateSourceFiles) {
        $candidatePath = Join-Path $root $file.path
        $exists = Test-Path -LiteralPath $candidatePath -PathType Leaf
        if ($exists -ne $file.exists -or ($exists -and
            [string](Get-FileHash -LiteralPath $candidatePath -Algorithm SHA256).Hash -ne $file.sha256)) {
            throw "Candidate source changed during the bounded continuation: $($file.path)."
        }
    }
    Assert-SourceFiles
}
function Archive-Checkpoints([bool]$RequireFinal) {
    if (!(Test-Path -LiteralPath $saveDirectory -PathType Container)) { return }
    $destination = Join-Path $evidence 'Checkpoints/Final'
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    $required = @('NativeWadCharacter0.sav','NativeWadCharacterRoster.sav') +
        @($requiredQuestIds | ForEach-Object {"NativeWadCampaignTown${_}Review.sav"}) +
        @($requiredMapIds | ForEach-Object {"NativeWadCampaignL${_}Review.sav"})
    foreach ($saveName in @($required) + @('NativeWadCampaignFailureReview.sav','NativeWadCampaignTown1Review.sav')) {
        $actual = Join-Path $saveDirectory $saveName
        if (Test-Path -LiteralPath $actual -PathType Leaf) { Copy-Item -LiteralPath $actual -Destination (Join-Path $destination $saveName) }
        elseif ($RequireFinal -and $required -contains $saveName) { throw "Missing actual final checkpoint: $saveName" }
    }
    $hashes = @(Get-Hashes $destination)
    foreach ($file in $hashes) {
        $actual = Join-Path $saveDirectory $file.name
        if ([string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Actual checkpoint changed while archiving campaign remainder proof.' }
    }
    $hashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'CheckpointHashes.json') -Encoding UTF8
    $review.checkpointArchive=$destination;$review.checkpointFiles=$hashes
}
try {
    $package = (Resolve-Path -LiteralPath $PackageRoot).Path
    $exe = Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
    $pakDirectory = Join-Path $package 'UnrealAA/Content/Paks'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing packaged executable: $exe" }
    $sourcePath = if ([IO.Path]::IsPathRooted($SourceProfile)) { $SourceProfile } else { Join-Path $root $SourceProfile }
    $sourceSaves = (Resolve-Path -LiteralPath (Join-Path $sourcePath 'Saved/SaveGames')).Path
    $copiedNames = @('NativeWadCampaignFailureReview.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')
    $sourceFiles = @($copiedNames | ForEach-Object {
        $actual = Join-Path $sourceSaves $_
        if (!(Test-Path -LiteralPath $actual -PathType Leaf)) { throw "Missing actual earned source save: $_" }
        [pscustomobject]@{name=[string]$_;path=[string]$actual;sha256=[string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash}
    })
    $sourceFailure = @($sourceFiles | Where-Object { $_.name -ceq 'NativeWadCampaignFailureReview.sav' })
    $rawSource = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($sourceFailure[0].path))
    $sourceOptions = [ordered]@{}
    foreach ($key in @('WadHealth','WadMana','WadClass','WadCharacterSlot','WadXP')) {
        $optionMatches = [regex]::Matches($rawSource,([regex]::Escape($key)+'=([^?\x00]*)'))
        if ($optionMatches.Count -ne 1 -or $optionMatches[0].Groups[1].Value -notmatch '^[0-9]+$') { throw "Missing or ambiguous actual saved player option: $key" }
        $sourceOptions[$key] = [long]$optionMatches[0].Groups[1].Value
    }
    if ($sourceOptions.WadHealth -le 0 -or $sourceOptions.WadClass -ne 4 -or $sourceOptions.WadCharacterSlot -ne 0) {
        throw 'The actual saved continuation requires a living slot 0 Priest.'
    }
    $sourceName = [regex]::Matches($rawSource,'WadNameHex=([^?\x00]*)')
    if ($sourceName.Count -ne 1 -or $sourceName[0].Groups[1].Value -notmatch '^(?:[0-9A-Fa-f]{2})+$') { throw 'The actual source has no unambiguous encoded character name.' }
    $sourceNameHex = $sourceName[0].Groups[1].Value
    $review.actualSourcePlayerOptions = $sourceOptions
    $archives = @(Get-Hashes $pakDirectory)
    if ($archives.Count -eq 0) { throw 'Packaged archive directory is empty.' }
    $tracked = @(& git -c core.safecrlf=false -C $root diff --name-only -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect tracked candidate source.' }
    $untracked = @(& git -C $root ls-files --others --exclude-standard -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect new candidate source.' }
    $dirty = @(@($tracked) + @($untracked) | ForEach-Object { ([string]$_).TrimEnd() } | Where-Object { $_ -match '\.(cpp|h|cs)$' } | Sort-Object -Unique)
    $candidate = @($dirty | ForEach-Object {
        $actual=Join-Path $root $_;$exists=Test-Path -LiteralPath $actual -PathType Leaf
        [pscustomobject]@{path=[string]$_;exists=[bool]$exists;sha256=if($exists){[string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash}else{$null}}
    })
    $commit = ([string](& git -C $root rev-parse HEAD)).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Could not identify source commit.' }
    $manifest = [ordered]@{
        name=$Name;sourceStage=$SourceStage;scope=$review.scope;profile=$profile;sourceProfile=$sourceSaves;sourceFiles=$sourceFiles;sourceProfileCopies=1;actualSourcePlayerOptions=$sourceOptions
        sourceCommit=$commit;sourceDirtyAtLaunch=($candidate.Count -gt 0);candidateSourceFiles=$candidate
        executable=$exe;executableSha256=[string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash;archives=$archives
        runnerSha256=[string](Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
        maximumJourneyLaunches=1;automaticRetries=0;timeoutMinutes=25;startedUtc=[DateTime]::UtcNow.ToString('o')
    }
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $evidence 'Invocation.json') -Encoding UTF8
    $saveDirectory = Join-Path $profile 'Saved/SaveGames'
    New-Item -ItemType Directory -Path $saveDirectory | Out-Null
    foreach ($file in $sourceFiles) {
        $copy = Join-Path $saveDirectory $file.name
        Copy-Item -LiteralPath $file.path -Destination $copy
        if ([string](Get-FileHash -LiteralPath $copy -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Copied earned source differs from its actual checkpoint.' }
    }
    $sourceArchive = Join-Path $evidence 'Checkpoints/Source'
    New-Item -ItemType Directory -Path $sourceArchive | Out-Null
    foreach ($file in $sourceFiles) {
        $archived = Join-Path $sourceArchive $file.name
        Copy-Item -LiteralPath $file.path -Destination $archived
        if ([string](Get-FileHash -LiteralPath $archived -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Archived source bytes differ from the original failure provenance.' }
    }
    $review.sourceCheckpointFiles = @(Get-Hashes $sourceArchive)
    Assert-FrozenInputs
    $review.phase='campaign remainder and Andrew journey';Write-Review
    $log = Join-Path $root "Saved/Logs/$Name-Journey.log"
    $output = Join-Path $evidence 'Journey.png'
    $options = @(
        "/Game/Maps/${startMap}?WadLoad=NativeWadCampaignFailureReview",'-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi',
        '-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-WadReviewNamedTactics',
        '-WadReviewLogicalTownViewport',$resumeFlag,'-WadReviewContinueCampaign','-WadReviewFireWand','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview $controllerMode $($output.Replace('\','/')) 512"
    )
    $arguments = ($options | ForEach-Object { '"'+$_.Replace('"','\"')+'"' }) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $arguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle;$review.journeyLaunches=1;Write-Review
    [ordered]@{processId=$game.Id;startedUtc=[DateTime]::UtcNow.ToString('o');timeoutMinutes=25;muted=$true;renderer='nullrhi';fixedSimulationHz=60;benchmarkUncapped=$true;arguments=@($options | ForEach-Object {[string]$_})} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'Journey-process.json') -Encoding UTF8
    $deadline=[DateTime]::UtcNow.AddMinutes(25)
    try {
        while (!$game.WaitForExit(1000)) { if ([DateTime]::UtcNow -gt $deadline) { throw 'campaign remainder journey exceeded its twenty-five-minute bound.' } }
        $exitCode=$game.ExitCode
    } finally { if (!$game.HasExited) { Stop-Process -Id $game.Id -Force } }
    $review.exitCode=$exitCode
    $actualLog=if(Test-Path -LiteralPath $log){$log}else{$log+'.stdout'}
    if (!(Test-Path -LiteralPath $actualLog -PathType Leaf)) { throw 'campaign remainder journey did not create a native log.' }
    $text=[string](Get-Content -LiteralPath $actualLog -Raw)
    Get-Content -LiteralPath $actualLog | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} |
        ForEach-Object {[string]$_.TrimEnd()} | Set-Content -LiteralPath (Join-Path $evidence 'Journey-events.log') -Encoding UTF8
    $review.log=$actualLog;$review.logSha256=[string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    # Preserve the actual native failure as the first failure reason; do not
    # replace it with a later missing-reward assertion.
    $nativeErrors=@($text.Split("`n") | Where-Object {$_ -match 'LogTemp: Error:|Fatal error|WAD player defeated at'} | ForEach-Object {[string]$_.TrimEnd()})
    $review.defeatLogCount=[regex]::Matches($text,'WAD player defeated at').Count
    $review.nativeCompletion=[bool]($text -match 'LogTemp: Display: Native WAD port review finished')
    if($exitCode -ne 0 -or $nativeErrors.Count -gt 0 -or !$review.nativeCompletion) {
        $review.nativeErrors=$nativeErrors
        $actualStop=@($nativeErrors | Where-Object {$_ -match 'LogTemp: Error:'})
        $reason=if($actualStop.Count){$actualStop[-1]}elseif($nativeErrors.Count){$nativeErrors[-1]}else{"Native process exit $exitCode; completion $($review.nativeCompletion)."}
        throw "Native continuation stopped: $reason"
    }
    $review.restoredSourceMap=[bool]($text -match ('Restored WAD checkpoint in /Game/Maps/'+$startMap+'\.'))
    $resumePrefix=if($SourceStage -eq 'L73'){'Resumed the actual L73 post-combat failure'}else{'Resumed the actual L153 closed-door failure'}
    $resume=[regex]::Match($text,([regex]::Escape($resumePrefix)+'[^\r\n]*'))
    $review.resumedActualFailure=$resume.Success
    $pose=if($resume.Success){[regex]::Match($resume.Value,'V\(X=(?<x>-?[0-9.]+), Y=(?<y>-?[0-9.]+)')}else{$null}
    if(!$pose -or !$pose.Success){throw 'Missing actual native stage-resume pose marker.'}
    $x=[double]::Parse($pose.Groups['x'].Value,[Globalization.CultureInfo]::InvariantCulture)
    $y=[double]::Parse($pose.Groups['y'].Value,[Globalization.CultureInfo]::InvariantCulture)
    $expectedX=if($SourceStage -eq 'L73'){-1525.656}else{891.798}
    $expectedY=if($SourceStage -eq 'L73'){1135.986}else{-422.983}
    if([Math]::Abs($x-$expectedX) -gt 2 -or [Math]::Abs($y-$expectedY) -gt 2){throw 'Native resumed pose differs from the selected actual failure checkpoint.'}
    if($SourceStage -eq 'L153') {
        if($resume.Value -notmatch 'door 107 floor 32\.00 ceiling 32\.00'){throw 'L153 resume did not observe its actual closed source door.'}
        $review.door107Evidence=[bool]($text -match "Verified L153's first switch opens the passage to the key doors\.")
        $review.normalDoor107RetryObserved=[bool]($text -match 'L153 crossing retries timed door 107 with normal E' -or
            $text -match 'L153 Walk [0-9]+ retrace uses normal E on blocking door 107')
        $review.exiguusDefeated=[bool]($text -match 'Verified Exiguus drops the authored quest item 955 on defeat\.')
        $review.actualOrb955Collected=[bool]($text -match 'Collected WAD item type 955\. Count [1-9][0-9]*\.')
        if(!$review.door107Evidence -or !$review.exiguusDefeated -or !$review.actualOrb955Collected){throw 'Missing actual L153 crossing or later Undead objective proof.'}
    }
    $review.actualL72WandDamage = [bool]($text -match 'Verified the L72 wand dealt 1000 damage to the fire-resistant Apollo\.')
    $review.nativeCompletion = [bool]($text -match 'LogTemp: Display: Native WAD port review finished')
    $review.defeatLogCount = [regex]::Matches($text,'WAD player defeated at').Count
    $rewards=@(
        [pscustomobject]@{quest=2;gold=0;xp=150000;item=954},
        [pscustomobject]@{quest=3;gold=50;xp=0;item=955},
        [pscustomobject]@{quest=4;gold=35;xp=200000;item=380},
        [pscustomobject]@{quest=5;gold=75;xp=0;item=918},
        [pscustomobject]@{quest=6;gold=100;xp=350000;item=956})
    $rewards=@($rewards | Where-Object {$requiredQuestIds -contains $_.quest})
    $rewardEvidence=@();$priorReward=-1
    foreach($reward in $rewards) {
        $pattern='Verified campaign quest {0} turn-in: {1} gold, {2} experience\.' -f $reward.quest,$reward.gold,$reward.xp
        $hits=[regex]::Matches($text,$pattern)
        if($hits.Count -ne 1 -or $hits[0].Index -le $priorReward) { throw 'Missing, duplicate or out-of-order original quest reward in the continuation.' }
        $priorReward=$hits[0].Index
        $town=Join-Path $saveDirectory ('NativeWadCampaignTown{0}Review.sav' -f $reward.quest)
        if(!(Test-Path -LiteralPath $town -PathType Leaf)){throw "Missing actual Town return checkpoint for quest $($reward.quest)."}
        $rawTown=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($town))
        foreach($identityKey in @('WadClass','WadCharacterSlot','WadNameHex')) {
            $identityHits=[regex]::Matches($rawTown,([regex]::Escape($identityKey)+'=([^?\x00]*)'))
            $expected=if($identityKey -eq 'WadNameHex'){$sourceNameHex}else{[string]$sourceOptions[$identityKey]}
            if($identityHits.Count -ne 1 -or $identityHits[0].Groups[1].Value -cne $expected){throw 'An actual returned checkpoint lost the earned source character identity.'}
        }
        $items=[regex]::Matches($rawTown,'WadItems=([^?\x00]*)')
        if($items.Count -ne 1 -or @($items[0].Groups[1].Value.Split(',') | Where-Object {$_ -ceq [string]$reward.item}).Count -ne 0) {
            throw 'An actual successful return retained its consumed source objective.'
        }
        $rewardEvidence += [ordered]@{quest=$reward.quest;gold=$reward.gold;experience=$reward.xp;objective_consumed=$true;checkpoint_sha256=[string](Get-FileHash -LiteralPath $town -Algorithm SHA256).Hash}
    }
    $mapOrder=@([regex]::Matches($text,'Verified campaign arrival at L([0-9]+)\.') | ForEach-Object {[int]$_.Groups[1].Value})
    $groups=@(
        [pscustomobject]@{quest=3;maps=@(231,75,10,12)},[pscustomobject]@{quest=4;maps=@(51,52,41,44)},
        [pscustomobject]@{quest=5;maps=@(74,73,72)},[pscustomobject]@{quest=6;maps=@(32,71,70,61,40)})
    if($SourceStage -eq 'L73') {
        $groups=@([pscustomobject]@{quest=5;maps=@(72)},[pscustomobject]@{quest=6;maps=@(32,71,70,61,40)})
    }
    $cursor=0;$replays=@();$replayTotal=0
    foreach($group in $groups) {
        $count=0
        while($cursor -lt $mapOrder.Count -and $mapOrder[$cursor] -eq 25) {
            if(($SourceStage -eq 'L73' -and $group.quest -eq 5) -or $count -ge 3 -or $cursor+2 -ge $mapOrder.Count -or
                ($mapOrder[$cursor..($cursor+2)] -join ',') -cne '25,20,60'){throw 'Earlier-quest funding exceeded its bound or skipped Andrew route maps.'}
            $cursor+=3;$count++;$replayTotal++
        }
        foreach($mapNumber in $group.maps) {
            if($cursor -ge $mapOrder.Count -or $mapOrder[$cursor] -ne $mapNumber){throw 'Remaining map order differs from the authored quest routes and complete earlier-quest replays.'}
            $cursor++
        }
        $replays += [ordered]@{target_quest=$group.quest;completedAndrewReplays=$count;maximum=3}
    }
    if($cursor -ne $mapOrder.Count){throw 'Unexpected extra map arrival after the original final Town return.'}
    $andrewRewards=[regex]::Matches($text,'Verified campaign quest 1 turn-in: 20 gold, 0 experience\.')
    $allRewards=[regex]::Matches($text,'Verified campaign quest [0-9]+ turn-in:')
    if($andrewRewards.Count -ne $replayTotal -or $allRewards.Count -ne $requiredQuestIds.Count+$replayTotal){throw 'Earlier-quest replay arrivals do not reconcile with their exact source rewards.'}
    $review.originalRewards=$rewardEvidence;$review.actualMapOrder=$mapOrder;$review.actualFundingReplays=$replays
    $review.continuationOnly=$true;$review.freshCampaignProved=$false;$review.campaignObserverPassedClaimed=$false
    $review.independentReloadProved=$false
    if(!$review.restoredSourceMap -or !$review.resumedActualFailure -or !$review.actualL72WandDamage) {
        throw 'Actual stage restoration, continuation or L72 wand proof did not complete.'
    }
    if([string](Get-FileHash -LiteralPath (Join-Path $saveDirectory 'NativeWadCampaignTown6Review.sav') -Algorithm SHA256).Hash -ne
        [string](Get-FileHash -LiteralPath (Join-Path $saveDirectory 'NativeWadCharacter0.sav') -Algorithm SHA256).Hash){throw 'Final canonical differs from the actual final Town6 return.'}
    Assert-FrozenInputs
    Archive-Checkpoints $true
    Assert-FrozenInputs
    $review.passed=$true;$review.complete=$true;$review.phase='Stopped after original final Town6 return'
    $review.sameExecutableAndContent=$true;$review.originalSourceSavesUnchanged=$true
} catch {
    $review.error=[string]$_.Exception.Message;$review.failedPhase=[string]$review.phase
    try {if($saveDirectory){Archive-Checkpoints $false}}catch{$review.archiveError=[string]$_.Exception.Message}
    throw
} finally {
    $review.finishedUtc=[DateTime]::UtcNow.ToString('o');Write-Review
}
Write-Output "campaign remainder continuation passed; no further journey queued. Evidence: $evidence"
