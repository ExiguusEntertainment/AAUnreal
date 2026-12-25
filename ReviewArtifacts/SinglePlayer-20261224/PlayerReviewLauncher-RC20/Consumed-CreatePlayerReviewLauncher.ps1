param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][string]$OutputPath,
    [Parameter(Mandatory)][string]$UserDir
)
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..')).TrimEnd('\','/')

function FullPath([string]$Value) {
    if ([string]::IsNullOrWhiteSpace($Value) -or $Value -match '["%\r\n\x00-\x1f\x7f]') {
        throw 'Paths must be nonempty and contain no CMD quotes, percent expansion or control characters.'
    }
    if ($Value -match '\s-[A-Za-z]') { throw 'Paths may not embed command-line option text.' }
    $full = [IO.Path]::GetFullPath($Value).TrimEnd('\','/')
    if ($full -ieq [IO.Path]::GetPathRoot($full).TrimEnd('\','/')) { throw 'A drive root is not a valid review path.' }
    return $full
}
function AtOrBelow([string]$Child,[string]$Parent) {
    return $Child -ieq $Parent -or $Child.StartsWith($Parent+'\',[StringComparison]::OrdinalIgnoreCase)
}
function NoReparseAncestors([string]$Path) {
    $probe = $Path
    while ($probe) {
        if (Test-Path -LiteralPath $probe) {
            $entry = Get-Item -LiteralPath $probe -Force
            if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Review paths may not traverse reparse points: $probe" }
        }
        $parent = [IO.Path]::GetDirectoryName($probe)
        if (!$parent -or $parent -eq $probe) { break }
        $probe = $parent
    }
}
function Sha([string]$Path) { (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
function CmdArgument([string]$Value) {
    if ($Value -match '["%\r\n\x00-\x1f\x7f]') { throw 'Unsafe CMD argument from launcher input or network helper.' }
    return '"'+$Value+'"'
}

$package = FullPath $PackageRoot
$output = FullPath $OutputPath
$profile = FullPath $UserDir
$sidecar = $output+'.json'
if ([IO.Path]::GetExtension($output) -ine '.bat') { throw 'OutputPath must name a .bat file.' }
if (!(Test-Path -LiteralPath $package -PathType Container)) { throw 'PackageRoot must be an existing packaged Windows directory.' }
foreach ($path in @($package,$output,$profile,$sidecar)) { NoReparseAncestors $path }
if ((AtOrBelow $output $package) -or (AtOrBelow $profile $package) -or (AtOrBelow $package $profile)) {
    throw 'Launcher and human profile must be outside and separate from the sealed package.'
}
if ((AtOrBelow $output $profile) -or (Test-Path -LiteralPath $profile)) {
    throw 'UserDir must be a new dedicated profile, separate from the launcher files and existing saves.'
}
$protected = @((Join-Path $projectRoot 'Saved'),(Join-Path $env:LOCALAPPDATA 'UnrealAA'),(Join-Path $env:LOCALAPPDATA 'AmuletsAndArmor'))
foreach ($root in $protected) {
    $root = FullPath $root
    if ((AtOrBelow $profile $root) -or (AtOrBelow $root $profile)) { throw 'Human review may not share project automation or primary-save roots.' }
}
if ($profile -match '(?i)(^|[\\/])(Loop13-|HalfBacklogAutomation-)') { throw 'Human UserDir may not use an automation profile namespace.' }
if ((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath $sidecar)) { throw 'Exclusive launcher or metadata output already exists.' }

$releasePath = Join-Path $package 'ReleaseBuild.json'
$bootstrap = Join-Path $package 'UnrealAA.exe'
$shipping = Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'
$manifest = Join-Path $package 'SHA256SUMS.txt'
foreach ($path in @($releasePath,$bootstrap,$shipping,$manifest)) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required packaged input is missing: $path" }
    NoReparseAncestors $path
}
$release = Get-Content -LiteralPath $releasePath -Raw | ConvertFrom-Json
if ($release.configuration -cne 'Shipping' -or $release.platform -cne 'Win64' -or
    $release.sourceCommit -notmatch '^[0-9a-fA-F]{40}$' -or $release.version -notmatch '^\d+\.\d+$' -or
    $release.rehearsal -isnot [bool] -or $release.rehearsal) { throw 'ReleaseBuild must identify a real Win64 Shipping candidate and committed source.' }
$networkScript = Join-Path $projectRoot 'scripts/native_review_network_arguments.ps1'
$arguments = @('-windowed','-ResX=1600','-ResY=1000','-NoEOS','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback',('-UserDir='+$profile))
$networkArguments = @(& $networkScript)
$allowedNetworkArguments = @(
    '-UDPMESSAGING_TRANSPORT_ENABLE=0',
    '-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnableTransport=False',
    '-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnabledByDefault=False',
    '-ini:Engine:[/Script/TcpMessaging.TcpMessagingSettings]:EnableTransport=False'
)
if (@($networkArguments | Where-Object { $_ -cnotin $allowedNetworkArguments }).Count -or
    @($allowedNetworkArguments | Where-Object { $_ -cnotin $networkArguments }).Count -or
    $networkArguments.Count -ne $allowedNetworkArguments.Count) { throw 'Network helper returned an unexpected player-launch argument.' }
$arguments += $networkArguments
$quotedArguments = @($arguments | ForEach-Object { CmdArgument $_ })
$lines = @('@echo off','setlocal EnableExtensions DisableDelayedExpansion','chcp 65001 >nul',
    ('if not exist '+(CmdArgument $bootstrap)+' ( '),
    '  echo The verified packaged game executable is missing.','  exit /b 1',')',
    ('start "" /D '+(CmdArgument $package)+' '+(CmdArgument $bootstrap)+' '+($quotedArguments -join ' ')),
    'exit /b %errorlevel%')
$utf8 = New-Object Text.UTF8Encoding($false)
$batchBytes = $utf8.GetBytes(($lines -join "`r`n")+"`r`n")
$hasher = [Security.Cryptography.SHA256]::Create()
try { $batchHash = [BitConverter]::ToString($hasher.ComputeHash($batchBytes)).Replace('-','').ToLowerInvariant() }
finally { $hasher.Dispose() }
$record = [ordered]@{
    schema=1; createdUtc=[DateTime]::UtcNow.ToString('o'); version=$release.version; sourceCommit=$release.sourceCommit
    packageRoot=$package; executable=$bootstrap; shippingExecutable=$shipping; launcher=$output; userDir=$profile
    arguments=$arguments; normalVisibleGame=$true; defaultGameAudioEnabled=$true; audioMuteFlagsPresent=$false
    isolatedHumanProfile=$true; profileCreated=$false; gameLaunched=$false; humanReviewPending=$true
    automatedCampaignEvidence=$false; installed=$false; published=$false
    launcherSha256=$batchHash; bootstrapSha256=Sha $bootstrap; shippingExecutableSha256=Sha $shipping
    releaseBuildSha256=Sha $releasePath; payloadManifestSha256=Sha $manifest
    generatorSha256=Sha $PSCommandPath; networkArgumentsScriptSha256=Sha $networkScript
    qualification='A normal player launcher only. No automation, checkpoint load, advancement, fixed timestep or mute flags. Human visual/play/listening review remains pending.'
}
$metadataBytes = $utf8.GetBytes(($record | ConvertTo-Json -Depth 5)+"`n")
[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($output)) | Out-Null
# Reserve both exclusive outputs before writing either; do not overwrite old launchers.
$metadataFile = [IO.File]::Open($sidecar,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
try {
    $batchFile = [IO.File]::Open($output,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try { $metadataFile.Write($metadataBytes,0,$metadataBytes.Length); $batchFile.Write($batchBytes,0,$batchBytes.Length) }
    finally { $batchFile.Dispose() }
} finally { $metadataFile.Dispose() }
Write-Output "Normal visible player launcher created: $output"
Write-Output "Separate human-review UserDir (created by the game on first launch): $profile"
Write-Output "Metadata: $sidecar. Game was not launched."
