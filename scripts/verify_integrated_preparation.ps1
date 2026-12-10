param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'IntegratedPreparation-20261209-01',
    [string]$SourceProfile = 'Saved/Loop13GroundingProgressionDiagnostic-01'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^IntegratedPreparation-[A-Za-z0-9-]+$') {
    throw 'Use a unique IntegratedPreparation- name.'
}
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'Integrated preparation requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$review = [ordered]@{
    passed = $false; complete = $false; phase = 'Setup'; error = ''
    scope = 'One continuous earned Town preparation, earlier-quest funding if required, original Store and L32 arrival; independent same-build reload. No full campaign claim.'
    freshCampaignLaunches = 0; maximumJourneyLaunches = 1; maximumReloadLaunches = 1
    journeyLaunches = 0; reloadLaunches = 0; automaticRetries = 0
    profile = $profile; phases = @(); startedUtc = [DateTime]::UtcNow.ToString('o')
}

function Write-Review {
    $review | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $reviewPath -Encoding UTF8
}

function Get-FrozenFiles([string]$Directory) {
    @(Get-ChildItem -LiteralPath $Directory -File | Sort-Object Name | ForEach-Object {
        [pscustomobject]@{
            name = [string]$_.Name
            path = [string]$_.FullName
            sha256 = [string](Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
        }
    })
}

function Assert-FrozenFiles([string]$Directory, [object[]]$Expected, [string]$Label) {
    $current = @(Get-ChildItem -LiteralPath $Directory -File)
    if ($current.Count -ne $Expected.Count) { throw "$Label filename set changed." }
    foreach ($file in $current) {
        $match = @($Expected | Where-Object { $_.name -ceq $file.Name })
        if ($match.Count -ne 1 -or
            [string](Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne $match[0].sha256) {
            throw "$Label changed: $($file.Name)."
        }
    }
}

function Assert-FrozenInputs {
    if ([string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $manifest.executableSha256) {
        throw 'Packaged executable changed during integrated preparation.'
    }
    Assert-FrozenFiles $pakDirectory $manifest.archives 'Packaged content'
    Assert-FrozenFiles $sourceSaves $manifest.sourceFiles 'Original earned source saves'
}

function Run-Phase([string]$Label, [bool]$Reload) {
    Assert-FrozenInputs
    $review.phase = $Label
    Write-Review
    $map = if ($Reload) { '/Game/Maps/L32' } else { '/Game/Maps/WadTown' }
    $slot = if ($Reload) { 'NativeWadIntegratedPreparationReady' } else { 'NativeWadCampaignTown5Review' }
    $mode = if ($Reload) { 'integratedpreparationreload' } else { 'integratedpreparation' }
    $renderer = if ($Reload) { '-RenderOffscreen' } else { '-nullrhi' }
    $nativeResult = if ($Reload) { 'IntegratedPreparation-reload.json' } else { 'IntegratedPreparation-journey.json' }
    $limitMinutes = if ($Reload) { 3 } else { 10 }
    $log = Join-Path $root "Saved/Logs/$Name-$Label.log"
    $output = Join-Path $evidence "$Label.png"
    $options = @(
        "$map`?WadLoad=$slot", '-unattended', '-nop4', '-nosplash', '-NoEOS', '-nosound',
        $renderer, '-FixedSeed', '-benchmark', '-UseFixedTimeStep', '-FPS=60', '-ResX=640', '-ResY=400',
        '-WadReviewLogicalTownViewport', '-stdout', '-FullStdOutLogOutput',
        "-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',
        "-ExecCmds=AA.ExportNativeWadPortReview $mode $($output.Replace('\','/')) 512"
    )
    $nativeArguments = ($options | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $nativeArguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $nativeArguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log + '.stdout') -RedirectStandardError ($log + '.stderr')
    $null = $game.Handle
    if ($Reload) { $review.reloadLaunches++ } else { $review.journeyLaunches++ }
    Write-Review
    $process = [ordered]@{
        phase = $Label; processId = $game.Id; startedUtc = [DateTime]::UtcNow.ToString('o')
        map = $map; slot = $slot; mode = $mode; renderer = $renderer; muted = $true
        fixedSimulationHz = 60; benchmarkUncapped = $true; viewport = '640x400'; timeoutMinutes = $limitMinutes
        arguments = @($options | ForEach-Object { [string]$_ })
    }
    $process | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $evidence "$Label-process.json") -Encoding UTF8
    $deadline = [DateTime]::UtcNow.AddMinutes($limitMinutes)
    try {
        while (!$game.WaitForExit(1000)) {
            if ([DateTime]::UtcNow -gt $deadline) { throw "$Label exceeded its bounded $limitMinutes-minute limit." }
        }
        $exitCode = $game.ExitCode
    } finally {
        if (!$game.HasExited) { Stop-Process -Id $game.Id -Force }
    }
    $actualLog = if (Test-Path -LiteralPath $log) { $log } else { $log + '.stdout' }
    if (!(Test-Path -LiteralPath $actualLog)) { throw "$Label did not create a native log." }
    # Keep raw logs as files. TrimEnd returns plain strings, without the extended
    # PowerShell provider properties that would otherwise bloat JSON evidence.
    $text = [string](Get-Content -LiteralPath $actualLog -Raw)
    Get-Content -LiteralPath $actualLog |
        Where-Object { $_ -match 'LogTemp:' -and $_.Length -lt 1400 } |
        ForEach-Object { [string]$_.TrimEnd() } |
        Set-Content -LiteralPath (Join-Path $evidence "$Label-events.log") -Encoding UTF8
    $resultPath = Join-Path $evidence $nativeResult
    if (!(Test-Path -LiteralPath $resultPath -PathType Leaf)) {
        throw "$Label ended without the independent native completion witness; see $actualLog."
    }
    $proof = Get-Content -LiteralPath $resultPath -Raw | ConvertFrom-Json
    $passed = $exitCode -eq 0 -and $proof.passed -eq $true -and $proof.complete -eq $true -and
        $text -notmatch 'LogTemp: Error:|Fatal error|WAD player defeated at' -and
        $text -match 'Native WAD port review finished'
    $review.phases += [ordered]@{
        phase = $Label; passed = [bool]$passed; exitCode = $exitCode; result = $resultPath
        resultSha256 = [string](Get-FileHash -LiteralPath $resultPath -Algorithm SHA256).Hash; log = $actualLog
        logSha256 = [string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    }
    Write-Review
    if (!$passed) { throw "$Label did not pass; inspect $actualLog and $resultPath." }
    Assert-FrozenInputs
    Write-Output "Passed integrated preparation $Label."
}

try {
    $package = (Resolve-Path -LiteralPath $PackageRoot).Path
    $exe = Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
    $pakDirectory = Join-Path $package 'UnrealAA/Content/Paks'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing packaged executable: $exe" }
    $sourceProfilePath = if ([IO.Path]::IsPathRooted($SourceProfile)) { $SourceProfile } else { Join-Path $root $SourceProfile }
    $sourceSaves = (Resolve-Path -LiteralPath (Join-Path $sourceProfilePath 'Saved/SaveGames')).Path
    $sourceFiles = @(Get-FrozenFiles $sourceSaves)
    if (!($sourceFiles | Where-Object { $_.name -ceq 'NativeWadCampaignTown5Review.sav' })) {
        throw 'Missing actual earned Lost City return NativeWadCampaignTown5Review.sav.'
    }
    $archives = @(Get-FrozenFiles $pakDirectory)
    if ($archives.Count -eq 0) { throw 'Packaged content archive directory is empty.' }
    $trackedDirty = @(& git -c core.safecrlf=false -C $root diff --name-only -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect tracked candidate source changes.' }
    $untracked = @(& git -C $root ls-files --others --exclude-standard -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect new candidate source files.' }
    $dirtyPaths = @(@($trackedDirty) + @($untracked) | ForEach-Object { ([string]$_).TrimEnd() } |
        Where-Object { $_ -match '\.(cpp|h|cs)$' } | Sort-Object -Unique)
    $candidateFiles = @($dirtyPaths | ForEach-Object {
        $fullPath = Join-Path $root $_
        $exists = Test-Path -LiteralPath $fullPath -PathType Leaf
        [pscustomobject]@{
            path = [string]$_; exists = [bool]$exists
            sha256 = if ($exists) { [string](Get-FileHash -LiteralPath $fullPath -Algorithm SHA256).Hash } else { $null }
        }
    })
    $commit = ([string](& git -C $root rev-parse HEAD)).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Could not identify the candidate source commit.' }
    $manifest = [ordered]@{
        name = $Name; scope = $review.scope; sourceCommit = $commit
        sourceDirtyAtLaunch = ($candidateFiles.Count -gt 0); candidateSourceFiles = $candidateFiles
        sourceSaveDirectory = $sourceSaves; sourceFiles = $sourceFiles
        profile = $profile; executable = $exe
        executableSha256 = [string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
        archives = $archives; runnerSha256 = [string](Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
        sourceProfileCopies = 1; maximumJourneyLaunches = 1; maximumReloadLaunches = 1; automaticRetries = 0
        startedUtc = [DateTime]::UtcNow.ToString('o')
    }
    $manifest | ConvertTo-Json -Depth 9 | Set-Content -LiteralPath (Join-Path $evidence 'Invocation.json') -Encoding UTF8
    $saveDirectory = Join-Path $profile 'Saved/SaveGames'
    New-Item -ItemType Directory -Path $saveDirectory | Out-Null
    foreach ($file in $sourceFiles) { Copy-Item -LiteralPath $file.path -Destination (Join-Path $saveDirectory $file.name) }
    Assert-FrozenFiles $saveDirectory $sourceFiles 'Copied earned source saves'
    Assert-FrozenInputs
    Run-Phase 'Journey' $false
    if (!(Test-Path -LiteralPath (Join-Path $saveDirectory 'NativeWadIntegratedPreparationReady.sav') -PathType Leaf)) {
        throw 'Journey did not produce its actual prepared-arrival checkpoint.'
    }
    Run-Phase 'Reload' $true
    Assert-FrozenInputs
    $archiveDirectory = Join-Path $evidence 'Checkpoints/Final'
    New-Item -ItemType Directory -Path $archiveDirectory | Out-Null
    # Preserve focused proof, not every unchanged historical alias copied into
    # the runtime profile. The baseline is included once for provenance.
    $proofSaveNames = @(
        'NativeWadIntegratedPreparationReady.sav',
        'NativeWadIntegratedPreparationReloadVerified.sav',
        'NativeWadCharacter0.sav',
        'NativeWadCharacterRoster.sav',
        'NativeWadCampaignTown1Review.sav',
        'NativeWadCampaignTown5Review.sav'
    )
    $checkpointFiles = @($proofSaveNames | ForEach-Object {
        $savePath = Join-Path $saveDirectory $_
        if (!(Test-Path -LiteralPath $savePath -PathType Leaf)) { throw "Missing focused proof checkpoint: $_" }
        Get-Item -LiteralPath $savePath
    })
    foreach ($file in $checkpointFiles) { Copy-Item -LiteralPath $file.FullName -Destination (Join-Path $archiveDirectory $file.Name) }
    $checkpointHashes = @(Get-FrozenFiles $archiveDirectory)
    foreach ($file in $checkpointHashes) {
        if ([string](Get-FileHash -LiteralPath (Join-Path $saveDirectory $file.name) -Algorithm SHA256).Hash -ne $file.sha256) {
            throw 'An actual checkpoint changed while archiving final proof.'
        }
    }
    $checkpointHashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'CheckpointHashes.json') -Encoding UTF8
    Assert-FrozenInputs
    $review.passed = $true; $review.complete = $true; $review.phase = 'Stopped after integrated journey and independent reload'
    $review.independentReload = $true; $review.sameExecutableAndContent = $true; $review.originalSourceSavesUnchanged = $true
    $review.checkpointArchive = $archiveDirectory; $review.checkpointFiles = $checkpointHashes
} catch {
    $review.error = [string]$_.Exception.Message
    $review.failedPhase = [string]$review.phase
    throw
} finally {
    $review.finishedUtc = [DateTime]::UtcNow.ToString('o')
    Write-Review
}
Write-Output "Integrated preparation passed; no further journey queued. Evidence: $evidence"
