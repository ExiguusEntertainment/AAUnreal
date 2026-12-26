param(
    [string]$EngineRoot = 'M:\Games\UE_5.6',
    [ValidatePattern('^\d+\.\d+$')]
    [string]$Version = '0.04',
    [string]$OutputRoot,
    [switch]$Rehearsal
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$projectFile = Join-Path $projectRoot 'UnrealAA.uproject'
$uat = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$releaseRoot = if ($OutputRoot) {[IO.Path]::GetFullPath($OutputRoot)} else {Join-Path $projectRoot "Saved\Releases\v$Version"}
if ($Rehearsal -and !$OutputRoot) {throw 'Rehearsal requires a new explicit OutputRoot.'}
$archiveRoot = Join-Path $releaseRoot "Package-v$Version"
$stageRoot = Join-Path $releaseRoot "Stage-v$Version"
$installerRoot = Join-Path $releaseRoot 'Installer'
$logRoot = Join-Path $projectRoot 'Saved\Logs'
$buildLog = Join-Path $logRoot "Release-v$Version-Build.log"
$installerScript = Join-Path $PSScriptRoot 'AmuletsAndArmor.iss'
$releaseNotes = Join-Path $PSScriptRoot "ReleaseNotes-v$Version.txt"
$projectSettings = Get-Content -LiteralPath (Join-Path $projectRoot 'Config\DefaultGame.ini') -Raw
if ($projectSettings -notmatch ('(?m)^ProjectVersion=' + [regex]::Escape($Version) + '\s*$')) {
    throw "Config/DefaultGame.ini ProjectVersion must match requested release $Version."
}
$sourceCommit = (& git -C $projectRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Cannot identify the release source commit.' }

foreach ($path in $projectFile, $uat, $installerScript, $releaseNotes) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Required release input is missing: $path"
    }
}
if (Test-Path -LiteralPath $archiveRoot) {
    throw "Release package folder already exists; move it aside before rebuilding: $archiveRoot"
}

$isccCandidates = @(
    (Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6\ISCC.exe'),
    'C:\Program Files (x86)\Inno Setup 6\ISCC.exe',
    'C:\Program Files\Inno Setup 6\ISCC.exe'
)
$iscc = $isccCandidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (-not $iscc) {
    throw 'Inno Setup 6 is required. Install JRSoftware.InnoSetup with winget, then rerun this script.'
}

New-Item -ItemType Directory -Force -Path $releaseRoot, $installerRoot, $logRoot | Out-Null
$cookOptions = @('-nosplash','-nosound','-NoEOS','-ddc=InstalledNoZenLocalFallback','-NoZenAutoLaunch')
$cookOptions += & (Join-Path $projectRoot 'scripts/native_review_network_arguments.ps1')
$uatArgs = @(
    'BuildCookRun',
    "-project=$projectFile",
    '-noP4',
    '-platform=Win64',
    '-clientconfig=Shipping',
    '-build',
    '-cook',
    '-stage',
    '-pak',
    '-prereqs',
    '-archive',
    "-archivedirectory=$archiveRoot",
    "-stagingdirectory=$stageRoot",
    '-ddc=InstalledNoZenLocalFallback',
    '-NoZenAutoLaunch',
    ('-AdditionalCookerOptions=' + ($cookOptions -join ' ')),
    '-UbtArgs=-NoUBA -MaxParallelActions=4',
    '-NoUBA',
    '-utf8output'
)

try {
    Write-Host "Building and cooking UnrealAA v$Version with $EngineRoot"
    Write-Host "Using the local filesystem DDC; no Zen server is launched"
    Write-Host "Build log: $buildLog"
    & $uat @uatArgs 2>&1 | Tee-Object -FilePath $buildLog
    if ($LASTEXITCODE -ne 0) {
        throw "Unreal BuildCookRun failed with exit code $LASTEXITCODE. See $buildLog"
    }

    $gameExe = Get-ChildItem -LiteralPath $archiveRoot -Recurse -File -Filter 'UnrealAA.exe' |
        Select-Object -First 1
    if (-not $gameExe) {
        throw "BuildCookRun finished but UnrealAA.exe was not found under $archiveRoot"
    }
    $stageRoot = $gameExe.Directory.FullName
    $prerequisite = Join-Path $stageRoot 'Engine\Extras\Redist\en-us\vc_redist.x64.exe'
    if (-not (Test-Path -LiteralPath $prerequisite -PathType Leaf)) {
        throw "The expected packaged x64 Visual C++ prerequisite is missing: $prerequisite"
    }
    Copy-Item -LiteralPath $releaseNotes -Destination (Join-Path $stageRoot "README-v$Version.txt")

    [ordered]@{
        version = $Version
        sourceCommit = $sourceCommit
        engine = 'Unreal Engine 5.6'
        platform = 'Win64'
        configuration = 'Shipping'
        rehearsal = [bool]$Rehearsal
        builtUtc = [DateTime]::UtcNow.ToString('o')
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stageRoot 'ReleaseBuild.json') -Encoding UTF8

    $hashes = Get-ChildItem -LiteralPath $stageRoot -Recurse -File |
        Get-FileHash -Algorithm SHA256 |
        ForEach-Object { '{0} *{1}' -f $_.Hash.ToLowerInvariant(), $_.Path.Substring($stageRoot.Length + 1) }
    $hashes | Set-Content -LiteralPath (Join-Path $stageRoot 'SHA256SUMS.txt') -Encoding ASCII

    Write-Host "Compiling installer from $stageRoot"
    $installerArgs = @("/DAppVersion=$Version", "/DStageDir=$stageRoot", "/DOutputDir=$installerRoot")
    if ($Rehearsal) {$installerArgs += "/DRehearsal=1"}
    & $iscc @installerArgs $installerScript
    if ($LASTEXITCODE -ne 0) {
        throw "Inno Setup failed with exit code $LASTEXITCODE"
    }

    $installer = Join-Path $installerRoot "AmuletsAndArmor-Setup-v$Version.exe"
    if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) {
        throw "Installer compiler returned success but output is missing: $installer"
    }
    $installerHash = (Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash.ToLowerInvariant()
    Set-Content -LiteralPath "$installer.sha256" -Value ("{0} *{1}" -f $installerHash, (Split-Path -Leaf $installer)) -Encoding ASCII
    Write-Host "Installer: $installer"
    Write-Host "SHA256: $installerHash"
} catch {
    throw
}
