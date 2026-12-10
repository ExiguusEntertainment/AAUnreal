param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'L75Persistence-20261210-01',
    [string]$SourceProfile = 'Saved/Loop13-Fresh-20261210-07Profile',
    [ValidateSet('NativeWadCampaignL231Review','NativeWadCampaignL12Review')]
    [string]$SourceSlot = 'NativeWadCampaignL231Review'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^L75Persistence-[A-Za-z0-9-]+$') { throw 'Use a unique L75Persistence- name.' }
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'L75 persistence requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$saveDirectory = $null
$sourceMap = if ($SourceSlot -eq 'NativeWadCampaignL12Review') { 12 } else { 231 }
$mode = if ($sourceMap -eq 12) { 'campaignl12chain' } else { 'campaignl231chain' }
$requiredArrivals = @()
if ($sourceMap -ne 12) { $requiredArrivals = @(75,10,12) }
$review = [ordered]@{
    passed=$false;complete=$false;phase='Setup';error='';profile=$profile
    scope=$(if($sourceMap -eq 12){
        'Actual earned L12 entry checkpoint continuation through its saved/restored arrival, Exiguus and original quest 3 Town return. No L231/L75/L10 traversal claim; not a fresh campaign, later quest, independent reload, injected I/O failure, or proof of the original transient I/O cause.'
    }else{
        'Actual earned L231 checkpoint continuation through saved L75/L10/L12 arrivals, Exiguus and the original quest 3 Town return. Not a fresh campaign, later quest, independent reload, injected I/O failure, or proof of the original transient I/O cause; separate real OS reader-lock unit tests cover retry behavior.'
    })
    sourceSlot=$SourceSlot;sourceMap=$sourceMap;requiredSavedArrivals=@($requiredArrivals);requiredNewArrivals=@($requiredArrivals)
    maximumJourneyLaunches=1;journeyLaunches=0;automaticRetries=0;freshCampaignLaunches=0
    ioFaultInjected=$false;originalTransientIoCauseProved=$false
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
    $required = @('NativeWadCampaignTown3Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav') +
        @($requiredArrivals | ForEach-Object { "NativeWadCampaignL$($_)Review.sav" })
    if ($sourceMap -eq 12) { $required += 'NativeWadCampaignL12Review.sav' }
    foreach ($saveName in @($required) + @('NativeWadCampaignFailureReview.sav')) {
        $actual = Join-Path $saveDirectory $saveName
        if (Test-Path -LiteralPath $actual -PathType Leaf) { Copy-Item -LiteralPath $actual -Destination (Join-Path $destination $saveName) }
        elseif ($RequireFinal -and $required -contains $saveName) { throw "Missing actual final/world checkpoint: $saveName" }
    }
    $hashes = @(Get-Hashes $destination)
    foreach ($file in $hashes) {
        $actual = Join-Path $saveDirectory $file.name
        if ([string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Actual checkpoint changed while archiving persistence proof.' }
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
        name=$Name;scope=$review.scope;profile=$profile;sourceProfile=$sourceSaves;sourceSlot=$SourceSlot;sourceMap=$sourceMap;mode=$mode;requiredSavedArrivals=@($requiredArrivals);requiredNewArrivals=@($requiredArrivals);sourceFiles=$sourceFiles;sourceProfileCopies=1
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
        if ($expected.Count -ne 1 -or $file.sha256 -ne $expected[0].sha256) { throw 'Archived original entry source differs from its real checkpoint.' }
    }
    $sourceHashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'SourceCheckpointHashes.json') -Encoding UTF8
    $review.sourceCheckpointArchive=$sourceArchive;$review.sourceCheckpointFiles=$sourceHashes
    Assert-FrozenInputs
    $review.phase='Saved Undead arrivals and original quest 3 Town return'
    Write-Review
    $log = Join-Path $root "Saved/Logs/$Name-Journey.log"
    $output = Join-Path $evidence 'Journey.png'
    $options = @(
        "/Game/Maps/L$sourceMap`?WadLoad=$SourceSlot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi',
        '-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-WadReviewNamedTactics',
        '-WadReviewLogicalTownViewport','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview $mode $($output.Replace('\','/')) 512"
    )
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
        while (!$game.WaitForExit(1000)) { if ([DateTime]::UtcNow -gt $deadline) { throw 'L75 persistence journey exceeded its eight-minute bound.' } }
        $exitCode=$game.ExitCode
    } finally { if (!$game.HasExited) { Stop-Process -Id $game.Id -Force } }
    $review.exitCode=$exitCode
    $actualLog=if(Test-Path -LiteralPath $log){$log}else{$log+'.stdout'}
    if (!(Test-Path -LiteralPath $actualLog -PathType Leaf)) { throw 'Undead journey did not create a native log.' }
    $text=[string](Get-Content -LiteralPath $actualLog -Raw)
    Get-Content -LiteralPath $actualLog | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} |
        ForEach-Object {[string]$_.TrimEnd()} | Set-Content -LiteralPath (Join-Path $evidence 'Journey-events.log') -Encoding UTF8
    $review.log=$actualLog;$review.logSha256=[string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    $entries=@()
    foreach ($mapNumber in $requiredArrivals) {
        if ($text -match "Verified campaign arrival at L$mapNumber\.") { $entries+=$mapNumber }
    }
    $review.verifiedSavedArrivals=$entries
    $review.verifiedNewArrivals=@($entries)
    $review.restoredSavedEntry12=$false
    if ($sourceMap -eq 12) {
        $restored=[bool]($text -match 'Restored WAD checkpoint in /Game/Maps/L12\.')
        $sourceAlias=@($manifest.sourceFiles | Where-Object {$_.name -ceq 'NativeWadCampaignL12Review.sav'})
        $loadedAlias=Join-Path $saveDirectory 'NativeWadCampaignL12Review.sav'
        $unchanged=$sourceAlias.Count -eq 1 -and (Test-Path -LiteralPath $loadedAlias -PathType Leaf) -and
            [string](Get-FileHash -LiteralPath $loadedAlias -Algorithm SHA256).Hash -eq $sourceAlias[0].sha256
        $review.loadedEntryAliasUnchanged=[bool]$unchanged
        $review.finalL12AliasNotMutated=[bool]$unchanged
        $review.restoredSavedEntry12=$restored -and $unchanged
        if (!$review.restoredSavedEntry12) {
            throw 'Direct L12 continuation lacks its exact native restore marker or unchanged loaded/source alias.'
        }
    }
    $review.exiguusDefeated=[bool]($text -match 'Verified Exiguus drops the authored quest item 955 on defeat\.')
    $review.actualOrb955Collected=[bool]($text -match 'Collected WAD item type 955\. Count [1-9][0-9]*\.')
    $review.earnedQuest3Reward=[bool]($text -match 'Verified campaign quest 3 turn-in: 50 gold, 0 experience\.')
    $review.nativeCompletion=[bool]($text -match 'Native WAD port review finished')
    $review.defeatLogCount=[regex]::Matches($text,'WAD player defeated at').Count
    if ($exitCode -ne 0 -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or
        !$review.nativeCompletion -or $entries.Count -ne @($requiredArrivals).Count -or !$review.exiguusDefeated -or
        !$review.actualOrb955Collected -or !$review.earnedQuest3Reward) {
        throw 'Saved Undead arrivals, Exiguus, actual Orb and original quest 3 Town reward did not complete cleanly.'
    }
    Assert-FrozenInputs
    Archive-Checkpoints $true
    Assert-FrozenInputs
    $review.passed=$true;$review.complete=$true;$review.phase='Stopped after original quest 3 Town return'
    $review.sameExecutableAndContent=$true;$review.originalSourceSavesUnchanged=$true
} catch {
    $review.error=[string]$_.Exception.Message;$review.failedPhase=[string]$review.phase
    try {if($saveDirectory){Archive-Checkpoints $false}}catch{$review.archiveError=[string]$_.Exception.Message}
    throw
} finally {
    $review.finishedUtc=[DateTime]::UtcNow.ToString('o');Write-Review
}
Write-Output "L75 persistence and quest 3 continuation passed; no further journey queued. Evidence: $evidence"
