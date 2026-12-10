param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'L34Corner-20261210-01',
    [string]$SourceProfile = 'Saved/Loop13-Fresh-20261210-05Profile',
    [ValidateSet('NativeWadCampaignFailureReview','NativeWadCampaignL34Review')]
    [string]$SourceSlot = 'NativeWadCampaignFailureReview'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^L34Corner-[A-Za-z0-9-]+$') { throw 'Use a unique L34Corner- name.' }
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'L34 corner requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$saveDirectory = $null
$review = [ordered]@{
    passed=$false;complete=$false;phase='Setup';error='';profile=$profile
    scope=$(if($SourceSlot -eq 'NativeWadCampaignL34Review'){
        'Actual earned L34 entry checkpoint with its live encounters, normal route from point 0, physical concave-corridor approach, L151/L152/L153, original Orb and quest 2 Town return. Not a fresh campaign, later quest, full campaign, or independent reload proof.'
    }else{
        'Actual earned L34 failure checkpoint continuation through the physical concave-corridor approach, L151/L152/L153, original Orb of Defense collection and source quest 2 Town return. Not a fresh campaign, later quest, full campaign, or independent reload proof.'
    })
    sourceSlot=$SourceSlot;entryRouteFromStart=($SourceSlot -eq 'NativeWadCampaignL34Review')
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
    Assert-SourceFiles
}
function Archive-Checkpoints([bool]$RequireFinal) {
    if (!(Test-Path -LiteralPath $saveDirectory -PathType Container)) { return }
    $destination = Join-Path $evidence 'Checkpoints/Final'
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    $required = @('NativeWadCampaignTown2Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav',
        'NativeWadCampaignL151Review.sav','NativeWadCampaignL152Review.sav','NativeWadCampaignL153Review.sav')
    foreach ($saveName in @($required) + @('NativeWadCampaignL34Review.sav')) {
        $actual = Join-Path $saveDirectory $saveName
        if (Test-Path -LiteralPath $actual -PathType Leaf) { Copy-Item -LiteralPath $actual -Destination (Join-Path $destination $saveName) }
        elseif ($RequireFinal -and $required -contains $saveName) { throw "Missing actual final/world checkpoint: $saveName" }
    }
    # The input alias is already preserved in Source. Only archive it again if
    # the native controller genuinely replaced it with a new failure witness.
    $failure = Join-Path $saveDirectory 'NativeWadCampaignFailureReview.sav'
    $baseline = @($manifest.sourceFiles | Where-Object { $_.name -ceq 'NativeWadCampaignFailureReview.sav' })
    if ((Test-Path -LiteralPath $failure -PathType Leaf) -and
        ($baseline.Count -eq 0 -or [string](Get-FileHash -LiteralPath $failure -Algorithm SHA256).Hash -ne $baseline[0].sha256)) {
        Copy-Item -LiteralPath $failure -Destination (Join-Path $destination 'NativeWadCampaignFailureReview.sav')
    }
    $hashes = @(Get-Hashes $destination)
    foreach ($file in $hashes) {
        $actual = Join-Path $saveDirectory $file.name
        if ([string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Actual checkpoint changed while archiving L34 proof.' }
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
    $copiedNames = @("$SourceSlot.sav",'NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')
    $sourceFiles = @($copiedNames | ForEach-Object {
        $actual = Join-Path $sourceSaves $_
        if (!(Test-Path -LiteralPath $actual -PathType Leaf)) { throw "Missing actual earned source save: $_" }
        [pscustomobject]@{name=[string]$_;path=[string]$actual;sha256=[string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash}
    })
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
        name=$Name;scope=$review.scope;profile=$profile;sourceProfile=$sourceSaves;sourceSlot=$SourceSlot;sourceFiles=$sourceFiles;sourceProfileCopies=1
        sourceCommit=$commit;sourceDirtyAtLaunch=($candidate.Count -gt 0);candidateSourceFiles=$candidate
        executable=$exe;executableSha256=[string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash;archives=$archives
        runnerSha256=[string](Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
        maximumJourneyLaunches=1;automaticRetries=0;timeoutMinutes=8;startedUtc=[DateTime]::UtcNow.ToString('o')
    }
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $evidence 'Invocation.json') -Encoding UTF8
    $saveDirectory = Join-Path $profile 'Saved/SaveGames'
    New-Item -ItemType Directory -Path $saveDirectory | Out-Null
    foreach ($file in $sourceFiles) {
        $copy = Join-Path $saveDirectory $file.name
        Copy-Item -LiteralPath $file.path -Destination $copy
        if ([string](Get-FileHash -LiteralPath $copy -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Copied earned source differs from its actual checkpoint.' }
    }
    $sourceArchive=Join-Path $evidence 'Checkpoints/Source'
    New-Item -ItemType Directory -Path $sourceArchive | Out-Null
    foreach ($file in $sourceFiles) { Copy-Item -LiteralPath $file.path -Destination (Join-Path $sourceArchive $file.name) }
    $sourceHashes=@(Get-Hashes $sourceArchive)
    foreach ($file in $sourceHashes) {
        $expected=@($sourceFiles | Where-Object { $_.name -ceq $file.name })
        if ($expected.Count -ne 1 -or $file.sha256 -ne $expected[0].sha256) { throw 'Archived original L34 source differs from its real checkpoint.' }
    }
    $sourceHashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'SourceCheckpointHashes.json') -Encoding UTF8
    $review.sourceCheckpointArchive=$sourceArchive;$review.sourceCheckpointFiles=$sourceHashes
    Assert-FrozenInputs
    $review.phase=if($SourceSlot -eq 'NativeWadCampaignL34Review'){'L34 entry and Orb of Defense journey'}else{'L34 corner and Orb of Defense journey'}
    Write-Review
    $log = Join-Path $root "Saved/Logs/$Name-Journey.log"
    $output = Join-Path $evidence 'Journey.png'
    $options = @(
        "/Game/Maps/L34?WadLoad=$SourceSlot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi',
        '-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-WadReviewNamedTactics',
        '-WadReviewLogicalTownViewport','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview campaignl34chain $($output.Replace('\','/')) 512"
    )
    if($SourceSlot -eq 'NativeWadCampaignFailureReview'){$options+='-WadReviewL34Corner'}
    $arguments = ($options | ForEach-Object { '"'+$_.Replace('"','\"')+'"' }) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $arguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle;$review.journeyLaunches=1;Write-Review
    [ordered]@{processId=$game.Id;startedUtc=[DateTime]::UtcNow.ToString('o');timeoutMinutes=8;muted=$true;renderer='nullrhi';fixedSimulationHz=60;benchmarkUncapped=$true;arguments=@($options | ForEach-Object {[string]$_})} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'Journey-process.json') -Encoding UTF8
    $deadline=[DateTime]::UtcNow.AddMinutes(8)
    try {
        while (!$game.WaitForExit(1000)) { if ([DateTime]::UtcNow -gt $deadline) { throw 'L34 corner journey exceeded its eight-minute bound.' } }
        $exitCode=$game.ExitCode
    } finally { if (!$game.HasExited) { Stop-Process -Id $game.Id -Force } }
    $review.exitCode=$exitCode
    $actualLog=if(Test-Path -LiteralPath $log){$log}else{$log+'.stdout'}
    if (!(Test-Path -LiteralPath $actualLog -PathType Leaf)) { throw 'L34 journey did not create a native log.' }
    $text=[string](Get-Content -LiteralPath $actualLog -Raw)
    Get-Content -LiteralPath $actualLog | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} |
        ForEach-Object {[string]$_.TrimEnd()} | Set-Content -LiteralPath (Join-Path $evidence 'Journey-events.log') -Encoding UTF8
    $review.log=$actualLog;$review.logSha256=[string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    $review.concaveApproachVerified=[bool]($text -match 'Verified L34 concave corridor approach')
    $entries=@()
    foreach ($mapNumber in @(151,152,153)) {
        if ($text -match "Verified campaign arrival at L$mapNumber\.") { $entries+=$mapNumber }
    }
    $review.observedQuestMaps=$entries
    $review.originalOrbVerified=[bool]($text -match 'Verified the original Orb of Defense\.')
    $review.actualOrb954Collected=[bool]($text -match 'Collected WAD item type 954\. Count [1-9][0-9]*\.')
    $review.earnedQuest2Reward=[bool]($text -match 'Verified campaign quest 2 turn-in: 0 gold, 150000 experience\.')
    $review.nativeCompletion=[bool]($text -match 'Native WAD port review finished')
    $review.defeatLogCount=[regex]::Matches($text,'WAD player defeated at').Count
    if ($exitCode -ne 0 -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or
        !$review.nativeCompletion -or !$review.concaveApproachVerified -or $entries.Count -ne 3 -or
        !$review.originalOrbVerified -or !$review.actualOrb954Collected -or !$review.earnedQuest2Reward) {
        throw 'L34 corner, actual Orb route and original quest 2 Town reward did not complete cleanly.'
    }
    Assert-FrozenInputs
    Archive-Checkpoints $true
    Assert-FrozenInputs
    $review.passed=$true;$review.complete=$true;$review.phase='Stopped after original quest 2 Town return'
    $review.sameExecutableAndContent=$true;$review.originalSourceSavesUnchanged=$true
} catch {
    $review.error=[string]$_.Exception.Message;$review.failedPhase=[string]$review.phase
    try {if($saveDirectory){Archive-Checkpoints $false}}catch{$review.archiveError=[string]$_.Exception.Message}
    throw
} finally {
    $review.finishedUtc=[DateTime]::UtcNow.ToString('o');Write-Review
}
Write-Output "L34 corner and quest 2 continuation passed; no further journey queued. Evidence: $evidence"
