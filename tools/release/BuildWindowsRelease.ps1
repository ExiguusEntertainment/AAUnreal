param(
    [string]$EngineRoot = 'M:\Games\UE_5.6',
    [ValidatePattern('^\d+\.\d+$')]
    [string]$Version = '0.02'
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$projectFile = Join-Path $projectRoot 'UnrealAA.uproject'
$uat = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$zenServer = Join-Path $EngineRoot 'Engine\Binaries\Win64\zenserver.exe'
$releaseRoot = Join-Path $projectRoot "Saved\Releases\v$Version"
$archiveRoot = Join-Path $releaseRoot "Package-v$Version"
$stageRoot = Join-Path $releaseRoot "Stage-v$Version"
$installerRoot = Join-Path $releaseRoot 'Installer'
$zenData = Join-Path $releaseRoot 'ZenCache'
$zenPort = 8558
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

foreach ($path in $projectFile, $uat, $zenServer, $installerScript, $releaseNotes) {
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
    "-NoZenAutoLaunch=127.0.0.1:$zenPort",
    '-NoUBA',
    '-utf8output'
)

function Test-ZenReady {
    $client = [Net.Sockets.TcpClient]::new()
    try {
        $client.Connect('127.0.0.1', $zenPort)
        return $true
    } catch [Net.Sockets.SocketException] {
        return $false
    } finally {
        $client.Dispose()
    }
}

New-Item -ItemType Directory -Force -Path $releaseRoot, $installerRoot, $logRoot, $zenData | Out-Null
$zenProcess = $null
if (-not (Test-ZenReady)) {
    $zenProcess = Start-Process -FilePath $zenServer -ArgumentList @(
        '--http', 'asio', '--http-forceloopback', '--port', "$zenPort",
        '--data-dir', $zenData, '--no-sentry', '--quiet'
    ) -WindowStyle Hidden -PassThru
    $zenTimer = [Diagnostics.Stopwatch]::StartNew()
    while (-not (Test-ZenReady)) {
        if ($zenTimer.Elapsed.TotalSeconds -ge 30) {
            if ($zenProcess -and -not $zenProcess.HasExited) { Stop-Process -Id $zenProcess.Id -Force }
            throw "The project-local Zen cache did not open port $zenPort."
        }
        Start-Sleep -Milliseconds 250
    }
}

try {
    Write-Host "Building and cooking UnrealAA v$Version with $EngineRoot"
    Write-Host "Using the project-local Zen cache on port $zenPort"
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
        builtUtc = [DateTime]::UtcNow.ToString('o')
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stageRoot 'ReleaseBuild.json') -Encoding UTF8

    $hashes = Get-ChildItem -LiteralPath $stageRoot -Recurse -File |
        Get-FileHash -Algorithm SHA256 |
        ForEach-Object { '{0} *{1}' -f $_.Hash.ToLowerInvariant(), $_.Path.Substring($stageRoot.Length + 1) }
    $hashes | Set-Content -LiteralPath (Join-Path $stageRoot 'SHA256SUMS.txt') -Encoding ASCII

    Write-Host "Compiling installer from $stageRoot"
    & $iscc "/DAppVersion=$Version" "/DStageDir=$stageRoot" "/DOutputDir=$installerRoot" $installerScript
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
} finally {
    if ($zenProcess -and -not $zenProcess.HasExited) {
        Stop-Process -Id $zenProcess.Id -Force -ErrorAction SilentlyContinue
    }
}
