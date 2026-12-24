param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = ('Loop13-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')),
    [ValidateSet('Campaign','Reload')][string]$Phase = 'Campaign',
    [switch]$Render,
    [switch]$FunctionalRendering,
    [switch]$LogicalViewport,
    [switch]$ProgressReporting,
    [switch]$Shipping,
    [ValidateSet('Priest','Paladin')][string]$CharacterClass = 'Priest',
    [ValidateRange(1,180)][int]$TimeoutMinutes=30
)

$ErrorActionPreference = 'Stop'
if($FunctionalRendering -and !$Render){throw 'FunctionalRendering requires the actual offscreen renderer.'}
if($LogicalViewport -and ($Render -or $FunctionalRendering)){throw 'LogicalViewport requires NullRHI, with no rendered-frame claim.'}
if($Phase -eq 'Campaign' -and !$Render -and !$LogicalViewport){throw 'Headless campaigns require the explicit logical Engine viewport for source-pixel selection.'}
if ($CharacterClass -eq 'Paladin' -and !$PSBoundParameters.ContainsKey('TimeoutMinutes')) {
    $TimeoutMinutes = 180
}
if ($Shipping -and $CharacterClass -eq 'Priest' -and !$PSBoundParameters.ContainsKey('TimeoutMinutes')) {$TimeoutMinutes=66}
$taskRoot = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^Loop13-[A-Za-z0-9-]+$') { throw 'Use a unique Loop13- name.' }
$packagePath = (Resolve-Path -LiteralPath $PackageRoot).Path
$executable = Join-Path $packagePath $(if($Shipping){'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'}else{'UnrealAA/Binaries/Win64/UnrealAA.exe'})
if (!(Test-Path -LiteralPath $executable -PathType Leaf)) { throw "Missing packaged executable: $executable" }
$profile = Join-Path $taskRoot $(if($Shipping){"Saved/${Name}ShippingRehearsalProfile"}else{"Saved/${Name}Profile"})
$evidence = Join-Path $taskRoot "ReviewArtifacts/$Name"
$manifestPath = Join-Path $evidence 'Invocation.json'
$checkoutCommit = (& git -C $taskRoot rev-parse HEAD).Trim()
$packageSourceCommit = $null
$packageManifestSha256 = $null
$packageManifestPath = Join-Path $packagePath 'ReleaseBuild.json'
if (Test-Path -LiteralPath $packageManifestPath -PathType Leaf) {
    $packageMetadata = Get-Content -LiteralPath $packageManifestPath -Raw | ConvertFrom-Json
    $packageManifestSha256 = (Get-FileHash -LiteralPath $packageManifestPath -Algorithm SHA256).Hash
    if ([string]$packageMetadata.sourceCommit -match '^[0-9a-fA-F]{40}$') {
        $packageSourceCommit = [string]$packageMetadata.sourceCommit
    }
}
if ($Phase -eq 'Campaign') {
    if (Test-Path -LiteralPath $profile) { throw 'Campaign verification requires a new, empty profile.' }
    New-Item -ItemType Directory -Path $profile, $evidence | Out-Null
    $manifest = [ordered]@{
        name = $Name; phase = 'Campaign'; profile = $profile; initiallyEmpty = $true
        sourceCommit = $(if ($packageSourceCommit) {$packageSourceCommit} else {$checkoutCommit})
        checkoutCommit = $checkoutCommit; packageSourceCommit = $packageSourceCommit
        packageManifestSha256 = $packageManifestSha256
        sourceCommitOrigin = $(if ($packageSourceCommit) {'Package ReleaseBuild.json'} else {'Launch checkout fallback; package source unavailable'})
        runnerSha256 = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
        executable = $executable; executableSha256 = (Get-FileHash -LiteralPath $executable -Algorithm SHA256).Hash
        configuration = $(if($Shipping){'Shipping'}else{'Development'}); startedUtc = [DateTime]::UtcNow.ToString('o'); characterClass = $CharacterClass
        maximumCampaignAttempts=1; timeoutMinutes=$TimeoutMinutes
        functionalRendering=[bool]$FunctionalRendering
        logicalViewport=[bool]$LogicalViewport
        progressReporting=[bool]$ProgressReporting
        archiveFiles = @(Get-ChildItem -LiteralPath (Join-Path $packagePath 'UnrealAA/Content/Paks') -File |
            Get-FileHash -Algorithm SHA256 | Select-Object Path,Hash)
    }
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
} else {
    if (!(Test-Path -LiteralPath $manifestPath -PathType Leaf)) { throw 'Missing original campaign invocation.' }
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if ([IO.Path]::GetFullPath([string]$manifest.profile) -ne [IO.Path]::GetFullPath($profile)) { throw 'Reload profile differs from the original campaign.' }
    if(($manifest.configuration -eq 'Shipping') -ne [bool]$Shipping){throw 'Reload configuration must match original campaign.'}
    if([bool]$manifest.functionalRendering -ne [bool]$FunctionalRendering){throw 'Reload rendering settings must match original campaign.'}
    $campaignClass = if ($manifest.characterClass) { $manifest.characterClass } else { 'Priest' }
    if ($campaignClass -ne $CharacterClass) { throw 'Reload must use the same character class as the campaign run.' }
    if ((Get-FileHash -LiteralPath $executable -Algorithm SHA256).Hash -ne $manifest.executableSha256) {
        throw 'Final restart must use the same packaged executable.'
    }
    # Existing invocation manifests record absolute paths. Use only their leaf
    # names to verify the content actually selected by this PackageRoot.
    $expectedArchives = @{}
    foreach ($archive in $manifest.archiveFiles) {
        $archiveName = [IO.Path]::GetFileName([string]$archive.Path)
        if ([string]::IsNullOrWhiteSpace($archiveName) -or $archive.Hash -notmatch '^[0-9A-Fa-f]{64}$' -or
            $expectedArchives.ContainsKey($archiveName)) {
            throw 'The original campaign archive manifest is invalid.'
        }
        $expectedArchives[$archiveName] = [string]$archive.Hash
    }
    $currentArchives = @(Get-ChildItem -LiteralPath (Join-Path $packagePath 'UnrealAA/Content/Paks') -File)
    if ($expectedArchives.Count -eq 0 -or $currentArchives.Count -ne $expectedArchives.Count) {
        throw 'The packaged archive filename set changed before final restart.'
    }
    foreach ($archive in $currentArchives) {
        if (!$expectedArchives.ContainsKey($archive.Name)) {
            throw "Unexpected packaged archive before final restart: $($archive.Name)"
        }
        if ((Get-FileHash -LiteralPath $archive.FullName -Algorithm SHA256).Hash -ne $expectedArchives[$archive.Name]) {
            throw "The packaged content changed before final restart: $($archive.Name)"
        }
    }
    if (!(Test-Path -LiteralPath (Join-Path $profile 'Saved/SaveGames/NativeWadCampaignTown6Review.sav'))) {
        throw 'Missing final save produced by this continuous campaign.'
    }
}

$log = Join-Path $taskRoot "Saved/Logs/$Name-$Phase.log"
$output = Join-Path $evidence "$Phase.png"
if ($Phase -eq 'Reload') {
    $reloadResultPath = Join-Path $evidence 'Reload.json'
    if($Shipping -and (Test-Path -LiteralPath (Join-Path $evidence 'Reload-process.json'))){throw 'Shipping reload attempt already exists; keep its evidence immutable.'}
    if (Test-Path -LiteralPath $reloadResultPath -PathType Leaf) {
        Remove-Item -LiteralPath $reloadResultPath -Force
    }
    if ($Render -and (Test-Path -LiteralPath $output -PathType Leaf)) {
        Remove-Item -LiteralPath $output -Force
    }
}
$map = if ($Phase -eq 'Campaign') { '/Game/Maps/WadTown?WadCampaignVerification' }
    else { '/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown6Review?WadCampaignVerification' }
$mode = if ($Phase -eq 'Campaign') { 'loop13campaign' } else { 'loop13reload' }
$renderer = if ($Render) { '-RenderOffscreen' } else { '-nullrhi' }
$options = @($map, '-unattended', '-nop4', '-nosplash', '-NoEOS', '-nosound', $renderer, '-ddc=InstalledNoZenLocalFallback', '-WadReviewLogicalTownViewport',
    '-FixedSeed', '-benchmark', '-UseFixedTimeStep', '-FPS=60', '-ResX=640', '-ResY=400',
    '-stdout', '-FullStdOutLogOutput',
    "-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))", '-TestExit=Native WAD port review finished',
    "-ExecCmds=AA.ExportNativeWadPortReview $mode $output 512")
if ($Phase -eq 'Campaign') { $options += '-WadReviewFireWand' }
if ($CharacterClass -eq 'Paladin') { $options += '-WadReviewPaladin' }
if($LogicalViewport){$options+='-WadReviewLogicalCampaignViewport'}
if($ProgressReporting){$options+='-WadReviewProgress'}
if($FunctionalRendering){
    # Keep real viewport/projection, source opacity, normal input and game
    # rules. These process-only lighting settings reduce the functional run's
    # GPU footprint; default-quality visual acceptance is verified separately.
    foreach($setting in @('r.DynamicGlobalIlluminationMethod=0','r.ReflectionMethod=0','r.ShadowQuality=0','r.Shadow.Virtual.Enable=0','r.AmbientOcclusionLevels=0')){
        $options+='-ini:Engine:[SystemSettings]:'+$setting
    }
}
# Windows GUI executables need an explicit process wait. Each argument is quoted
# because Start-Process joins ArgumentList into the native command line.
if($Shipping){
    $options=@($options|Where-Object {$_ -notlike '-ExecCmds=*' -and $_ -notlike '-TestExit=*'})
    $options+="-WadShippingRehearsal=$(if($Phase -eq 'Campaign'){'campaign'}else{'loop13reload'})"
}
$nativeArguments = ($options | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' '
$configuration=if($Shipping){'Shipping'}else{'Development'}
$reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $executable -LogPath $log -Configuration $configuration
$nativeArguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
# Remove only per-process completion outputs. Keep the continuous observer
# witness and all actual earned save aliases immutable for reload validation.
if ($Shipping) {
    foreach ($relative in @('Saved/ShippingRehearsal.json','Saved/ShippingRehearsal/Review.json','Saved/ShippingRehearsal/Review.png','Saved/LogicalCampaignViewport.json')) {
        $nativeOutput = Join-Path $profile $relative
        if(Test-Path -LiteralPath $nativeOutput -PathType Leaf){
            $prior=Join-Path $evidence ('Before'+$Phase+'-'+[IO.Path]::GetFileName($nativeOutput))
            if(Test-Path -LiteralPath $prior){throw 'Prior native completion archive already exists.'}
            Move-Item -LiteralPath $nativeOutput -Destination $prior
        }
    }
}
# Preserve actual native snapshots in this runner; never launch a sampler.
$progressState = $null
if ($ProgressReporting -and $Shipping) {
    $progressHistory = Join-Path $evidence "$Phase-progress.jsonl"
    # The history belongs only to this unique invocation. Never append an old run.
    $historyFile = [IO.File]::Open($progressHistory, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::Read)
    $historyFile.Dispose()
    $progressState = @{
        source = (Join-Path $profile 'Saved/ShippingRehearsal/ReviewProgress.json')
        history = $progressHistory; lastStamp = $null; snapshots = 0
        partialReads = 0; lastReadComplete = $false; errors = @()
    }
}
$collectNativeProgress = {
    if ($null -eq $progressState) { return }
    try {
        if (!(Test-Path -LiteralPath $progressState.source -PathType Leaf)) {
            $progressState.lastReadComplete = $false
            return
        }
        # Native SaveText opens the same file for writing. Share both writes
        # and replacement, then accept only valid JSON with stable metadata.
        # Retry briefly inside this collection tick; never invent a missed row.
        for ($readAttempt = 0; $readAttempt -lt 5; ++$readAttempt) {
            try {
                $item = Get-Item -LiteralPath $progressState.source -ErrorAction Stop
                $stamp = "$($item.LastWriteTimeUtc.Ticks):$($item.Length)"
                if ($stamp -eq $progressState.lastStamp) { return }
                $progressState.lastReadComplete = $false
                $stream = $null; $reader = $null
                try {
                    $stream = [IO.File]::Open($progressState.source, [IO.FileMode]::Open, [IO.FileAccess]::Read,
                        ([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
                    $reader = [IO.StreamReader]::new($stream, [Text.Encoding]::UTF8, $true)
                    $raw = $reader.ReadToEnd()
                } finally {
                    if ($null -ne $reader) { $reader.Dispose() }
                    if ($null -ne $stream) { $stream.Dispose() }
                }
                $snapshot = $raw | ConvertFrom-Json -ErrorAction Stop
                if ($null -eq $snapshot -or !($snapshot.utc -is [string] -or $snapshot.utc -is [DateTime]) -or !$snapshot.utc) {
                    throw 'Native snapshot lacks its actual utc string.'
                }
                $afterRead = Get-Item -LiteralPath $progressState.source -ErrorAction Stop
                if ($stamp -ne "$($afterRead.LastWriteTimeUtc.Ticks):$($afterRead.Length)") {
                    throw 'Native progress snapshot changed during its read.'
                }
                break
            } catch {
                $progressState.partialReads++
                if ($readAttempt -eq 4) { throw "Native progress snapshot unreadable after five attempts: $($_.Exception.Message)" }
                Start-Sleep -Milliseconds 20
            }
        }
        # Keep all original JSON values (including utc) unchanged. Unlike a
        # deserialize/reserialize round trip, this cannot convert date strings.
        $compact = [regex]::Replace($raw, '"(?:\\.|[^"\\])*"|\s+', {
            param($match)
            if ($match.Value.StartsWith('"')) { $match.Value } else { '' }
        })
        [IO.File]::AppendAllText($progressState.history, $compact + [Environment]::NewLine, [Text.UTF8Encoding]::new($false))
        $progressState.lastStamp = $stamp
        $progressState.snapshots++
        $progressState.lastReadComplete = $true
    } catch {
        # Observability failure is reported separately, never a fabricated game
        # success or an exception that masks the actual native exit code.
        $message = $_.Exception.Message
        if ($progressState.errors -notcontains $message) { $progressState.errors += $message }
    }
}

$game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $nativeArguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) `
    -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log + '.stdout') -RedirectStandardError ($log + '.stderr')
$null = $game.Handle
$processRecord = [ordered]@{phase=$Phase; processId=$game.Id; startedUtc=[DateTime]::UtcNow.ToString('o'); fixedSimulationHz=60; benchmarkUncapped=$true
    launchArguments=@($options)+@($reviewRuntime.Arguments);launchExecutable=$reviewRuntime.Executable;launchExecutableSha256=$reviewRuntime.ExecutableSha256;launchRecord=$reviewRuntime.RecordPath}
if ($Phase -eq 'Reload') {
    # The campaign manifest remains immutable. Record both runner revisions
    # because acceptance can be hardened after the campaign was launched.
    $processRecord['runnerSha256'] = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
    $processRecord['campaignRunnerSha256'] = [string]$manifest.runnerSha256
}
$processRecord | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidence "$Phase-process.json") -Encoding UTF8
$deadline = [DateTime]::UtcNow.AddMinutes($TimeoutMinutes)
$gameExit = $null
$timedOut = $false
try {
    while (!$game.WaitForExit(1000)) {
        & $collectNativeProgress
        if ([DateTime]::UtcNow -gt $deadline) {
            $timedOut = $true
            throw 'Campaign process exceeded its bounded verification window.'
        }
    }
    $gameExit = $game.ExitCode
} finally {
    $forcedStop = !$game.HasExited
    if ($forcedStop) { Stop-Process -Id $game.Id -Force; $game.WaitForExit() }
    & $collectNativeProgress
    $progressCollection = $null
    if ($null -ne $progressState) {
        $progressCollection = [ordered]@{
            history = $progressState.history; snapshots = $progressState.snapshots
            complete = ($progressState.snapshots -gt 0 -and $progressState.lastReadComplete -and $progressState.errors.Count -eq 0)
            partialReads = $progressState.partialReads; errors = @($progressState.errors)
        }
        if (!$progressCollection.complete) { Write-Warning 'Native progress history collection is incomplete; see progressCollection in the actual exit record.' -WarningAction Continue }
    }
    [ordered]@{
        phase = $Phase; processId = $game.Id; finishedUtc = [DateTime]::UtcNow.ToString('o')
        observedExitCode = $game.ExitCode; timedOut = $timedOut; forcedStop = $forcedStop
        semanticAcceptancePending = $true
        progressCollection = $progressCollection
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidence "$Phase-exit.json") -Encoding UTF8
    $game.Dispose()
}
$text = if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Raw }
    elseif(Test-Path -LiteralPath ($log+'.stdout')) {Get-Content -LiteralPath ($log+'.stdout') -Raw} else {''}
if ($gameExit -ne 0 -or $text -match '(?i)review failed|Fatal error|verification failed') {
    throw "$Phase failed; see $log"
}
if($Shipping){
    $shippingFolder=Join-Path $profile 'Saved/ShippingRehearsal'
    $nativeReport=Get-Content -LiteralPath (Join-Path $profile 'Saved/ShippingRehearsal.json') -Raw|ConvertFrom-Json
    $expectedMode=if($Phase -eq 'Campaign'){'campaign'}else{'loop13reload'}
    $expectedClass=if($CharacterClass -eq 'Paladin'){8}else{4}
    if($nativeReport.passed -isnot [bool] -or !$nativeReport.passed -or $nativeReport.configuration -ne 'Shipping' -or
        $nativeReport.mode -ne $expectedMode -or $nativeReport.class -ne $expectedClass -or
        $nativeReport.injected_advancement -isnot [bool] -or $nativeReport.injected_advancement -or
        $nativeReport.used_startup_console_commands -isnot [bool] -or $nativeReport.used_startup_console_commands){throw 'Native Shipping completion identity/contract did not pass.'}
    Copy-Item -LiteralPath (Join-Path $profile 'Saved/ShippingRehearsal.json') -Destination (Join-Path $evidence "$Phase-shipping.json")
    if($LogicalViewport){
        $logicalPath=Join-Path $profile 'Saved/LogicalCampaignViewport.json'
        $logical=Get-Content -LiteralPath $logicalPath -Raw|ConvertFrom-Json
        foreach($field in @('logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored')){
            if($logical.$field -isnot [bool] -or !$logical.$field){throw "Logical viewport lifecycle failed: $field"}
        }
        if($logical.rendered_frame_proof -isnot [bool] -or $logical.rendered_frame_proof -or $logical.rhi_initializations -ne 0 -or $logical.ownership_checks -le 0 -or $logical.error){throw 'Logical viewport projection/input/cleanup contract failed.'}
        Copy-Item -LiteralPath $logicalPath -Destination (Join-Path $evidence "$Phase-logical-viewport.json")
    }
    Copy-Item -Path "$shippingFolder/*" -Destination $evidence -Recurse -Force
    if($Phase -eq 'Reload') {
        # The native Shipping bridge deliberately uses one fixed Review stem.
        # Normalize its freshly produced outputs to the established phase schema.
        Copy-Item -LiteralPath (Join-Path $shippingFolder 'Review.json') -Destination $reloadResultPath
        if($Render){Copy-Item -LiteralPath (Join-Path $shippingFolder 'Review.png') -Destination $output}
    }
}
if (!$Shipping -and $text -notmatch 'Native WAD port review finished') { throw 'No explicit review completion.' }
if ($Phase -eq 'Campaign') {
    # Create/Begin normally reloads its just-created canonical slot in Town.
    # The in-game observer permits that bootstrap only, before the first L30.
    $state = Get-Content -LiteralPath (Join-Path $evidence 'Loop13-campaign-state.json') -Raw | ConvertFrom-Json
    if (!$state.passed -or !$state.complete) { throw "Continuous observer did not pass: $($state.error)" }
    $expectedClass=if($CharacterClass -eq 'Paladin'){8}else{4}
    if ($state.character_class -ne $expectedClass) { throw 'The observer verified a different character class.' }
    if ($state.schema -ne 3) { throw 'Missing transaction/retry campaign provenance schema 3.' }
    if (!$state.town_transactions -or $state.town_transactions.row_count -ne @($state.town_transactions.rows).Count) {
        throw 'Missing complete Town transaction ledger.'
    }
    if (!$state.retries -or $state.retries.stopped -or $state.retries.recovering -or @($state.retries.events).Count -gt 3 -or
        @($state.retries.events).Count -ne @($state.observed_defeats).Count) { throw 'Invalid bounded retry provenance.' }
    for($retryIndex=0;$retryIndex -lt @($state.retries.events).Count;$retryIndex++) {
        $retry=$state.retries.events[$retryIndex];$actual=$state.observed_defeats[$retryIndex]
        if(!$retry.revived -or !$retry.recovered -or !$actual.revived -or $retry.quest -ne $actual.quest -or
            $retry.run -ne $actual.run -or $retry.map -ne $actual.map) { throw 'Retry differs from an actual observed defeat/revival.' }
    }
    $requiredMaps = @(30,301,531,31,22,25,20,60,64,65,34,151,152,153,231,75,10,12,51,52,41,44,74,73,72,32,71,70,61,40)
    $coveredMaps = @($state.maps | Sort-Object -Unique)
    foreach ($requiredMap in $requiredMaps) {
        if ($coveredMaps -notcontains $requiredMap) { throw "Missing observed original map L$requiredMap." }
    }
    # Visits and returns may repeat. Each return belongs to a distinct observed
    # source quest run, and its actual reward must match its before/after ledger.
    $successfulQuests = @()
    $visitIndex = 0
    $runs = @($state.returns)
    for ($runIndex = 0; $runIndex -lt $runs.Count; $runIndex++) {
        $run = $runs[$runIndex]
        if ($run.run -ne $runIndex -or $run.quest -lt 0 -or $run.quest -gt 6 -or @($run.maps).Count -eq 0) {
            throw 'Invalid per-run quest identity or map sequence.'
        }
        foreach ($visit in $run.maps) {
            if ($visitIndex -ge @($state.maps).Count -or $state.maps[$visitIndex] -ne $visit -or
                $state.entries[$visitIndex].run -ne $runIndex -or
                $state.entries[$visitIndex].active_quest -ne $run.quest -or $state.entries[$visitIndex].map -ne $visit) {
                throw 'Observed map entries differ from their per-run sequence.'
            }
            $visitIndex++
        }
        if ($run.last_map -ne $run.maps[-1] -or
            [long]$run.xp_after -ne ([long]$run.xp_before + [long]$run.xp_reward) -or
            [long]$run.wallet_after -ne ([long]$run.wallet_before + 100 * [long]$run.gold_reward)) {
            throw 'A quest return has an inconsistent earned reward ledger.'
        }
        if ([bool]$run.succeeded -ne [bool]$run.objective_owned_before_return) {
            throw 'Quest success lacks its observed owned objective before the return.'
        }
        if ($run.succeeded) { $successfulQuests += $run.quest }
        elseif ($run.xp_reward -ne 0 -or $run.gold_reward -ne 0) { throw 'An unsuccessful return awarded resources.' }
    }
    if ($visitIndex -ne @($state.maps).Count -or @($state.entries).Count -ne $visitIndex) {
        throw 'Observed visits are not fully assigned to quest runs.'
    }
    foreach ($quest in 0..6) {
        if ($successfulQuests -notcontains $quest) { throw "Missing successful source quest $quest coverage." }
    }
    if ($runs.Count -eq 0 -or $runs[-1].quest -ne 6 -or !$runs[-1].succeeded) {
        throw 'Campaign did not finish with the successful final quest return.'
    }

    if(!$Shipping){
    if ($text -notmatch 'turned in the journal for ten gold') { throw 'The first quest did not complete.' }
    foreach ($quest in 1..6) {
        if ($text -notmatch "Verified campaign quest $quest turn-in:") { throw "Missing quest $quest result." }
    }
    if ($text -notmatch 'Verified the L72 wand dealt 1000 damage to the fire-resistant Apollo') {
        throw 'The Lost City wand shot was not verified.'
    }
    }
} else {
    if (!(Test-Path -LiteralPath $reloadResultPath -PathType Leaf)) {
        throw 'Final restart did not produce a new Reload.json completion witness.'
    }
    $state = Get-Content -LiteralPath $reloadResultPath -Raw | ConvertFrom-Json
    if ($state.passed -isnot [bool] -or !$state.passed -or $state.complete -isnot [bool] -or !$state.complete) {
        throw "Final restart did not pass and complete: $($state.error)"
    }
    foreach ($field in @('final_alias_matches_continuous_witness','all_30_worlds_deep_equal',
        'normal_result_dismissal_no_extra_reward','recorded_town_transactions_validated','recorded_retries_validated')) {
        if ($state.$field -isnot [bool] -or !$state.$field) { throw "Final restart lacks required witness: $field" }
    }
    if ($state.rendered -isnot [bool] -or $state.rendered -ne [bool]$Render) {
        throw 'Final restart rendered witness differs from the requested renderer.'
    }
    if ($Render -and !(Test-Path -LiteralPath $output -PathType Leaf)) {
        throw 'Rendered final restart did not produce a new Reload.png.'
    }
}
if(Test-Path -LiteralPath $log){Select-String -LiteralPath $log -Pattern 'Verified campaign quest|turned in the journal|Loop 13|verification' |
    Select-Object -Last 20 | ForEach-Object Line}
Write-Output "Completed $Phase in $profile. Evidence: $evidence"
