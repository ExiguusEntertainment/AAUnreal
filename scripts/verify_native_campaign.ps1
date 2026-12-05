param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = ('Loop13-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')),
    [ValidateSet('Campaign','Reload')][string]$Phase = 'Campaign',
    [switch]$Render
)

$ErrorActionPreference = 'Stop'
$taskRoot = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^Loop13-[A-Za-z0-9-]+$') { throw 'Use a unique Loop13- name.' }
$packagePath = (Resolve-Path -LiteralPath $PackageRoot).Path
$executable = Join-Path $packagePath 'UnrealAA/Binaries/Win64/UnrealAA.exe'
if (!(Test-Path -LiteralPath $executable -PathType Leaf)) { throw "Missing packaged executable: $executable" }
$profile = Join-Path $taskRoot "Saved/${Name}Profile"
$evidence = Join-Path $taskRoot "ReviewArtifacts/$Name"
$manifestPath = Join-Path $evidence 'Invocation.json'
if ($Phase -eq 'Campaign') {
    if (Test-Path -LiteralPath $profile) { throw 'Campaign verification requires a new, empty profile.' }
    New-Item -ItemType Directory -Path $profile, $evidence | Out-Null
    $manifest = [ordered]@{
        name = $Name; phase = 'Campaign'; profile = $profile; initiallyEmpty = $true
        sourceCommit = (& git -C $taskRoot rev-parse HEAD).Trim()
        runnerSha256 = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
        executable = $executable; executableSha256 = (Get-FileHash -LiteralPath $executable -Algorithm SHA256).Hash
        configuration = 'Development'; startedUtc = [DateTime]::UtcNow.ToString('o')
        archiveFiles = @(Get-ChildItem -LiteralPath (Join-Path $packagePath 'UnrealAA/Content/Paks') -File |
            Get-FileHash -Algorithm SHA256 | Select-Object Path,Hash)
    }
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
} else {
    if (!(Test-Path -LiteralPath $manifestPath -PathType Leaf)) { throw 'Missing original campaign invocation.' }
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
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
$map = if ($Phase -eq 'Campaign') { '/Game/Maps/WadTown?WadCampaignVerification' }
    else { '/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown6Review?WadCampaignVerification' }
$mode = if ($Phase -eq 'Campaign') { 'loop13campaign' } else { 'loop13reload' }
$renderer = if ($Render) { '-RenderOffscreen' } else { '-nullrhi' }
$options = @($map, '-unattended', '-nop4', '-nosplash', '-NoEOS', '-nosound', $renderer,
    '-FixedSeed', '-benchmark', '-UseFixedTimeStep', '-FPS=60', '-ResX=640', '-ResY=400',
    '-stdout', '-FullStdOutLogOutput',
    "-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))", '-TestExit=Native WAD port review finished',
    "-ExecCmds=AA.ExportNativeWadPortReview $mode $output 512")
if ($Phase -eq 'Campaign') { $options += '-WadReviewFireWand' }
# Windows GUI executables need an explicit process wait. Each argument is quoted
# because Start-Process joins ArgumentList into the native command line.
$nativeArguments = ($options | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' '
$game = Start-Process -FilePath $executable -ArgumentList $nativeArguments -WorkingDirectory (Split-Path -Parent $executable) `
    -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log + '.stdout') -RedirectStandardError ($log + '.stderr')
$null = $game.Handle
$processRecord = [ordered]@{phase=$Phase; processId=$game.Id; startedUtc=[DateTime]::UtcNow.ToString('o'); fixedSimulationHz=60; benchmarkUncapped=$true}
$processRecord | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidence "$Phase-process.json") -Encoding UTF8
$deadline = [DateTime]::UtcNow.AddMinutes(75)
try {
    while (!$game.WaitForExit(1000)) {
        if ([DateTime]::UtcNow -gt $deadline) { throw 'Campaign process exceeded its bounded verification window.' }
    }
    $gameExit = $game.ExitCode
} finally {
    if (!$game.HasExited) { Stop-Process -Id $game.Id -Force }
}
$text = if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Raw }
    else { Get-Content -LiteralPath ($log + '.stdout') -Raw }
if ($gameExit -ne 0 -or $text -match '(?i)review failed|Fatal error|verification failed') {
    throw "$Phase failed; see $log"
}
if ($text -notmatch 'Native WAD port review finished') { throw 'No explicit review completion.' }
if ($Phase -eq 'Campaign') {
    if ($text -match 'WAD player defeated at') { throw 'Continuity failed: defeat occurred.' }
    # Create/Begin normally reloads its just-created canonical slot in Town.
    # The in-game observer permits that bootstrap only, before the first L30.
    $state = Get-Content -LiteralPath (Join-Path $evidence 'Loop13-campaign-state.json') -Raw | ConvertFrom-Json
    if (!$state.passed -or !$state.complete) { throw "Continuous observer did not pass: $($state.error)" }
    if ($text -notmatch 'turned in the journal for ten gold') { throw 'The first quest did not complete.' }
    foreach ($quest in 1..6) {
        if ($text -notmatch "Verified campaign quest $quest turn-in:") { throw "Missing quest $quest result." }
    }
    if ($text -notmatch 'Verified the L72 wand dealt 1000 damage to the fire-resistant Apollo') {
        throw 'The Lost City wand shot was not verified.'
    }
} else {
    $state = Get-Content -LiteralPath (Join-Path $evidence 'Reload.json') -Raw | ConvertFrom-Json
    if (!$state.passed) { throw "Final restart did not pass: $($state.error)" }
}
Select-String -LiteralPath $log -Pattern 'Verified campaign quest|turned in the journal|Loop 13|verification' |
    Select-Object -Last 20 | ForEach-Object Line
Write-Output "Completed $Phase in $profile. Evidence: $evidence"
