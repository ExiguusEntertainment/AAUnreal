param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'L60SpellRetry-20261210-01',
    [string]$SourceProfile = 'Saved/Loop13-Fresh-20261210-13Profile'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^L60SpellRetry-[A-Za-z0-9-]+$') { throw 'Use a unique L60SpellRetry- name.' }
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'L60 spell retry requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$saveDirectory = $null
$review = [ordered]@{
    passed=$false;complete=$false;phase='Setup';error='';profile=$profile
    scope='Actual earned Fresh13 L60 low-mana failure checkpoint continuation through ordinary mana regeneration, source-cost Lavawalk and original Andrew Town return. Not a fresh campaign, Elmore journey, or independent reload proof; no supplied position or resources.'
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
    $required = @('NativeWadCampaignTown1Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')
    foreach ($saveName in @($required) + @('NativeWadCampaignFailureReview.sav')) {
        $actual = Join-Path $saveDirectory $saveName
        if (Test-Path -LiteralPath $actual -PathType Leaf) { Copy-Item -LiteralPath $actual -Destination (Join-Path $destination $saveName) }
        elseif ($RequireFinal -and $required -contains $saveName) { throw "Missing actual final checkpoint: $saveName" }
    }
    $hashes = @(Get-Hashes $destination)
    foreach ($file in $hashes) {
        $actual = Join-Path $saveDirectory $file.name
        if ([string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Actual checkpoint changed while archiving L60 spell retry proof.' }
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
    if ($sourceOptions.WadHealth -ne 1792 -or $sourceOptions.WadMana -ne 990 -or
        $sourceOptions.WadClass -ne 4 -or $sourceOptions.WadCharacterSlot -ne 0 -or $sourceOptions.WadXP -ne 42819) {
        throw 'This bounded diagnostic requires the actual Fresh13 Priest failure with HP 1792, MP 990 and XP 42819.'
    }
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
        name=$Name;scope=$review.scope;profile=$profile;sourceProfile=$sourceSaves;sourceFiles=$sourceFiles;sourceProfileCopies=1;actualSourcePlayerOptions=$sourceOptions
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
    $sourceArchive = Join-Path $evidence 'Checkpoints/Source'
    New-Item -ItemType Directory -Path $sourceArchive | Out-Null
    foreach ($file in $sourceFiles) {
        $archived = Join-Path $sourceArchive $file.name
        Copy-Item -LiteralPath $file.path -Destination $archived
        if ([string](Get-FileHash -LiteralPath $archived -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Archived source bytes differ from the original failure provenance.' }
    }
    $review.sourceCheckpointFiles = @(Get-Hashes $sourceArchive)
    Assert-FrozenInputs
    $review.phase='L60 spell retry and Andrew journey';Write-Review
    $log = Join-Path $root "Saved/Logs/$Name-Journey.log"
    $output = Join-Path $evidence 'Journey.png'
    $options = @(
        '/Game/Maps/L60?WadLoad=NativeWadCampaignFailureReview','-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi',
        '-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-WadReviewNamedTactics',
        '-WadReviewLogicalTownViewport','-WadReviewL60LavaRetry','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview campaignl60chain $($output.Replace('\','/')) 512"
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
        while (!$game.WaitForExit(1000)) { if ([DateTime]::UtcNow -gt $deadline) { throw 'L60 spell retry journey exceeded its eight-minute bound.' } }
        $exitCode=$game.ExitCode
    } finally { if (!$game.HasExited) { Stop-Process -Id $game.Id -Force } }
    $review.exitCode=$exitCode
    $actualLog=if(Test-Path -LiteralPath $log){$log}else{$log+'.stdout'}
    if (!(Test-Path -LiteralPath $actualLog -PathType Leaf)) { throw 'L60 spell retry journey did not create a native log.' }
    $text=[string](Get-Content -LiteralPath $actualLog -Raw)
    Get-Content -LiteralPath $actualLog | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} |
        ForEach-Object {[string]$_.TrimEnd()} | Set-Content -LiteralPath (Join-Path $evidence 'Journey-events.log') -Encoding UTF8
    $review.log=$actualLog;$review.logSha256=[string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    $review.restoredL60 = [bool]($text -match 'Restored WAD checkpoint in /Game/Maps/L60\.')
    $resume = [regex]::Match($text,'Resumed the actual L60 Lavawalk failure checkpoint at action [0-9]+, mana (?<mana>[0-9]+), position V\(X=(?<x>-?[0-9.]+), Y=(?<y>-?[0-9.]+)(?:, Z=-?[0-9.]+)?\)\.')
    $review.resumedActualLavaWalk = $resume.Success
    if ($resume.Success) {
        $review.resumedMana = [int]$resume.Groups['mana'].Value
        $review.resumedXY = @([double]::Parse($resume.Groups['x'].Value,[Globalization.CultureInfo]::InvariantCulture),[double]::Parse($resume.Groups['y'].Value,[Globalization.CultureInfo]::InvariantCulture))
        if ($review.resumedMana -lt 990 -or $review.resumedMana -ge 1576 -or
            [Math]::Abs($review.resumedXY[0]-2652.867) -gt 2 -or [Math]::Abs($review.resumedXY[1]+201.631) -gt 2) { throw 'Native restored pose/mana does not match the actual saved failure.' }
    }
    $waits = [regex]::Matches($text,'L60 Lavawalk waits for normal mana regeneration after [0-9]+ cast inputs: (?<mana>[0-9]+)/(?<max>[0-9]+); source spell costs and fizzle rolls unchanged\.')
    $castInput = [regex]::Match($text,'L60 ordinary Lavawalk cast input [0-9]+, mana (?<mana>[0-9]+)\.')
    $successfulCast = [regex]::Match($text,'Cast Lavawalk for 1500 mana\.')
    $review.normalManaWaitSamples = @($waits | ForEach-Object { [ordered]@{mana=[int]$_.Groups['mana'].Value;maximum=[int]$_.Groups['max'].Value} })
    $review.actualSourceCostLavawalk = $successfulCast.Success
    $review.ordinaryCastInputMana = if($castInput.Success){[int]$castInput.Groups['mana'].Value}else{$null}
    $review.normalRegenerationBeforeCast = $waits.Count -gt 0 -and $castInput.Success -and $successfulCast.Success -and
        $resume.Success -and $waits[0].Index -gt $resume.Index -and $castInput.Index -gt $waits[0].Index -and
        $successfulCast.Index -gt $castInput.Index -and [int]$waits[0].Groups['mana'].Value -lt 1576 -and $review.ordinaryCastInputMana -gt 1575
    if ($review.normalRegenerationBeforeCast) {
        $preCastText = $text.Substring($resume.Index,$successfulCast.Index-$resume.Index)
        if ($preCastText -match 'Used WAD item (362|807)\.' -or $preCastText -match 'supplied (mana|state|resources)|grant(ed|ing)? mana') {
            throw 'A mana consumable or supplied-resource marker cannot be presented as the ordinary regeneration retry.'
        }
    }
    $review.earnedAndrewReward=[bool]($text -match 'Verified campaign quest 1 turn-in: 20 gold, 0 experience\.')
    $review.nativeCompletion=[bool]($text -match 'LogTemp: Display: Native WAD port review finished')
    $review.defeatLogCount=[regex]::Matches($text,'WAD player defeated at').Count
    if ($exitCode -ne 0 -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or
        !$review.nativeCompletion -or !$review.restoredL60 -or !$review.resumedActualLavaWalk -or
        !$review.normalRegenerationBeforeCast -or !$review.actualSourceCostLavawalk -or !$review.earnedAndrewReward) {
        throw 'L60 ordinary regeneration, source-cost Lavawalk and original Andrew return did not complete cleanly.'
    }
    Assert-FrozenInputs
    Archive-Checkpoints $true
    Assert-FrozenInputs
    $review.passed=$true;$review.complete=$true;$review.phase='Stopped after original Andrew Town return'
    $review.sameExecutableAndContent=$true;$review.originalSourceSavesUnchanged=$true
} catch {
    $review.error=[string]$_.Exception.Message;$review.failedPhase=[string]$review.phase
    try {if($saveDirectory){Archive-Checkpoints $false}}catch{$review.archiveError=[string]$_.Exception.Message}
    throw
} finally {
    $review.finishedUtc=[DateTime]::UtcNow.ToString('o');Write-Review
}
Write-Output "L60 spell retry and Andrew continuation passed; no further journey queued. Evidence: $evidence"
