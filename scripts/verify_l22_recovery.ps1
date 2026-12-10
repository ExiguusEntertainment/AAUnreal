param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'L22Recovery-20261209-01',
    [string]$SourceArchive = 'ReviewArtifacts/Loop13-Fresh-20261209-01/Checkpoints'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^L22Recovery-[A-Za-z0-9-]+$') { throw 'Use a unique L22Recovery- name.' }
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'L22 recovery requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$saveDirectory = $null
$review = [ordered]@{
    passed = $false; complete = $false; phase = 'Setup'; error = ''
    scope = 'Actual earned L22 entry through original first-quest Town return, permitting bounded same-world defeat/revival recovery only if actually observed. No Andrew, full campaign or independent reload claim.'
    profile = $profile; maximumJourneyLaunches = 1; journeyLaunches = 0; automaticRetries = 0
    independentReload = $false; freshCampaignLaunches = 0; earlierQuestLaunches = 0
    RecoveryExercised = $false; RecoveryAttempted = $false
    defeatLogCount = 0; recoveryEventCount = 0; completedRecoveryEvents = 0
    startedUtc = [DateTime]::UtcNow.ToString('o')
}
function Write-Review {
    $review | ConvertTo-Json -Depth 9 | Set-Content -LiteralPath $reviewPath -Encoding UTF8
}
function Get-Hashes([string]$Directory) {
    @(Get-ChildItem -LiteralPath $Directory -File | Sort-Object Name | ForEach-Object {
        [pscustomobject]@{name=[string]$_.Name;path=[string]$_.FullName;sha256=[string](Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
    })
}
function Assert-FrozenSet([string]$Directory, [object[]]$Expected, [string]$Label) {
    $files = @(Get-ChildItem -LiteralPath $Directory -File)
    if ($files.Count -ne $Expected.Count) { throw "$Label filename set changed." }
    foreach ($file in $files) {
        $match = @($Expected | Where-Object { $_.name -ceq $file.Name })
        if ($match.Count -ne 1 -or [string](Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne $match[0].sha256) {
            throw "$Label changed: $($file.Name)."
        }
    }
}
function Assert-FrozenInputs {
    if ([string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $manifest.executableSha256) { throw 'Packaged executable changed.' }
    Assert-FrozenSet $pakDirectory $manifest.archives 'Packaged content'
    Assert-FrozenSet $source $manifest.sourceFiles 'Original earned L22 archive'
}
function Archive-Checkpoints([bool]$RequireFinal) {
    if (!(Test-Path -LiteralPath $saveDirectory -PathType Container)) { return }
    $destination = Join-Path $evidence 'Checkpoints/Final'
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    $required = @('NativeWadCharacter0.sav','NativeWadCharacterRoster.sav','NativeWadFreshCampaignTown0.sav')
    $optional = @('NativeWadCampaignRecoveryReview.sav','NativeWadCampaignFailureReview.sav')
    foreach ($saveName in @($required) + @($optional)) {
        $file = Join-Path $saveDirectory $saveName
        if (Test-Path -LiteralPath $file -PathType Leaf) { Copy-Item -LiteralPath $file -Destination (Join-Path $destination $saveName) }
        elseif ($RequireFinal -and $required -contains $saveName) { throw "Missing actual final checkpoint: $saveName" }
    }
    $hashes = @(Get-Hashes $destination)
    foreach ($file in $hashes) {
        if ([string](Get-FileHash -LiteralPath (Join-Path $saveDirectory $file.name) -Algorithm SHA256).Hash -ne $file.sha256) {
            throw 'Actual checkpoint changed while archiving L22 proof.'
        }
    }
    $hashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'CheckpointHashes.json') -Encoding UTF8
    $review.checkpointArchive = $destination; $review.checkpointFiles = $hashes
}
try {
    $package = (Resolve-Path -LiteralPath $PackageRoot).Path
    $exe = Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
    $pakDirectory = Join-Path $package 'UnrealAA/Content/Paks'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing packaged executable: $exe" }
    $archivePath = if ([IO.Path]::IsPathRooted($SourceArchive)) { $SourceArchive } else { Join-Path $root $SourceArchive }
    $source = (Resolve-Path -LiteralPath $archivePath).Path
    $sourceFiles = @(Get-Hashes $source)
    $copiedNames = @('NativeWadNamedL22Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')
    foreach ($saveName in $copiedNames) {
        if (@($sourceFiles | Where-Object { $_.name -ceq $saveName }).Count -ne 1) { throw "Missing actual source save: $saveName" }
    }
    $archives = @(Get-Hashes $pakDirectory)
    if ($archives.Count -eq 0) { throw 'Packaged archive directory is empty.' }
    $tracked = @(& git -c core.safecrlf=false -C $root diff --name-only -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect tracked candidate source.' }
    $untracked = @(& git -C $root ls-files --others --exclude-standard -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect new candidate source.' }
    $dirty = @(@($tracked) + @($untracked) | ForEach-Object { ([string]$_).TrimEnd() } | Where-Object { $_ -match '\.(cpp|h|cs)$' } | Sort-Object -Unique)
    $candidate = @($dirty | ForEach-Object {
        $file = Join-Path $root $_; $exists = Test-Path -LiteralPath $file -PathType Leaf
        [pscustomobject]@{path=[string]$_;exists=[bool]$exists;sha256=if($exists){[string](Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash}else{$null}}
    })
    $commit = ([string](& git -C $root rev-parse HEAD)).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Could not identify source commit.' }
    $manifest = [ordered]@{
        name=$Name;scope=$review.scope;profile=$profile;sourceArchive=$source;sourceFiles=$sourceFiles
        copiedSourceFiles=$copiedNames;sourceProfileCopies=1;sourceCommit=$commit;sourceDirtyAtLaunch=($candidate.Count -gt 0)
        candidateSourceFiles=$candidate;executable=$exe;executableSha256=[string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
        archives=$archives;runnerSha256=[string](Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
        maximumJourneyLaunches=1;automaticRetries=0;timeoutMinutes=8;startedUtc=[DateTime]::UtcNow.ToString('o')
    }
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $evidence 'Invocation.json') -Encoding UTF8
    $saveDirectory = Join-Path $profile 'Saved/SaveGames'
    New-Item -ItemType Directory -Path $saveDirectory | Out-Null
    foreach ($saveName in $copiedNames) { Copy-Item -LiteralPath (Join-Path $source $saveName) -Destination (Join-Path $saveDirectory $saveName) }
    $copiedSources = @($sourceFiles | Where-Object { $copiedNames -ccontains $_.name })
    Assert-FrozenSet $saveDirectory $copiedSources 'Copied actual L22 saves'
    Assert-FrozenInputs
    $review.phase = 'L22 journey'; Write-Review
    $log = Join-Path $root "Saved/Logs/$Name-Journey.log"
    $output = Join-Path $evidence 'Journey.png'
    $options = @(
        '/Game/Maps/L22?WadLoad=NativeWadNamedL22Review','-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi',
        '-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400',
        '-WadReviewL22Recovery','-WadReviewLogicalTownViewport','-stdout','-FullStdOutLogOutput',
        "-UserDir=$($profile.Replace('\','/'))","-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview namedquestl22 $($output.Replace('\','/')) 512"
    )
    $arguments = ($options | ForEach-Object { '"'+$_.Replace('"','\"')+'"' }) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $arguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null = $game.Handle; $review.journeyLaunches = 1; Write-Review
    [ordered]@{processId=$game.Id;startedUtc=[DateTime]::UtcNow.ToString('o');timeoutMinutes=8;muted=$true;renderer='nullrhi';fixedSimulationHz=60;benchmarkUncapped=$true;arguments=@($options | ForEach-Object {[string]$_})} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'Journey-process.json') -Encoding UTF8
    $deadline = [DateTime]::UtcNow.AddMinutes(8)
    try {
        while (!$game.WaitForExit(1000)) { if ([DateTime]::UtcNow -gt $deadline) { throw 'L22 recovery exceeded its eight-minute bound.' } }
        $exitCode = $game.ExitCode
    } finally { if (!$game.HasExited) { Stop-Process -Id $game.Id -Force } }
    $review.exitCode = $exitCode
    $actualLog = if (Test-Path -LiteralPath $log) { $log } else { $log+'.stdout' }
    if (!(Test-Path -LiteralPath $actualLog -PathType Leaf)) { throw 'L22 journey did not create a native log.' }
    $text = [string](Get-Content -LiteralPath $actualLog -Raw)
    $defeats = [regex]::Matches($text,'WAD player defeated at').Count
    $review.defeatLogCount = $defeats
    $review.RecoveryAttempted = ($defeats -gt 0)
    Get-Content -LiteralPath $actualLog | Where-Object { $_ -match 'LogTemp:' -and $_.Length -lt 1400 } |
        ForEach-Object { [string]$_.TrimEnd() } | Set-Content -LiteralPath (Join-Path $evidence 'Journey-events.log') -Encoding UTF8
    $review.log = $actualLog; $review.logSha256 = [string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    $resultPath = Join-Path $evidence 'L22-recovery.json'
    if (!(Test-Path -LiteralPath $resultPath -PathType Leaf)) { throw 'Missing native L22 recovery completion report.' }
    $proof = Get-Content -LiteralPath $resultPath -Raw | ConvertFrom-Json
    $review.nativeReport = $resultPath; $review.nativeReportSha256 = [string](Get-FileHash -LiteralPath $resultPath -Algorithm SHA256).Hash
    $events = @()
    if ($proof.PSObject.Properties.Name -contains 'events') { $events = @($proof.events) }
    $completedEvents = @($events | Where-Object {
        $_.revived -is [bool] -and $_.revived -and $_.recovered -is [bool] -and $_.recovered
    })
    $review.recoveryEventCount = @($events).Count
    $review.completedRecoveryEvents = $completedEvents.Count
    $review.RecoveryAttempted = ($defeats -gt 0 -or @($events).Count -gt 0)
    $review.RecoveryExercised = $proof.route_passed -is [bool] -and $proof.route_passed -and
        @($events).Count -gt 0 -and $completedEvents.Count -eq @($events).Count
    if ($proof.route_passed -isnot [bool] -or !$proof.route_passed -or $proof.stopped -isnot [bool] -or $proof.stopped -or
        $proof.recovering -isnot [bool] -or $proof.recovering -or ![string]::IsNullOrEmpty([string]$proof.route_error)) {
        throw 'Native L22 route failed or its bounded recovery was stopped/unfinished.'
    }
    if ($proof.schema -ne 1 -or $proof.PSObject.Properties.Name -notcontains 'events') { throw 'Invalid native retry report schema.' }
    $events = @($proof.events)
    if ($events.Count -gt $proof.total_limit) { throw 'Native defeat event count exceeded its declared bound.' }
    foreach ($event in $events) {
        if ($event.revived -isnot [bool] -or !$event.revived -or $event.recovered -isnot [bool] -or !$event.recovered -or
            $event.quest -ne 0 -or $event.map -ne 22 -or $event.resume_map -ne 22) {
            throw 'A defeat lacks completed same-world L22 revival and ownership recovery.'
        }
    }
    if ($defeats -ne $events.Count) { throw 'Native defeat logs do not correspond one-to-one with completed recovery events.' }
    if ($exitCode -ne 0 -or $text -match 'LogTemp: Error:|Fatal error' -or
        $text -notmatch 'Native WAD port review finished' -or $text -notmatch 'turned in the journal for ten gold') {
        throw 'L22 did not complete its original first-quest Town return cleanly.'
    }
    Assert-FrozenInputs
    Archive-Checkpoints $true
    Assert-FrozenInputs
    $review.passed = $true; $review.complete = $true; $review.phase = 'Stopped at original first-quest Town return'
    $review.sameExecutableAndContent = $true; $review.originalSourceArchiveUnchanged = $true
    $review.recoveryClaim = if ($review.RecoveryExercised) { 'Actual completed same-world recovery observed.' } else { 'No defeat occurred; recovery was not exercised.' }
} catch {
    $review.error = [string]$_.Exception.Message; $review.failedPhase = [string]$review.phase
    try { if ($saveDirectory) { Archive-Checkpoints $false } } catch { $review.archiveError = [string]$_.Exception.Message }
    throw
} finally {
    $review.finishedUtc = [DateTime]::UtcNow.ToString('o'); Write-Review
}
Write-Output "L22 journey passed. Recovery exercised: $($review.RecoveryExercised). No further journey queued. Evidence: $evidence"
