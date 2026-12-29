[CmdletBinding()]
param([switch]$Online,[switch]$Check)
$ErrorActionPreference = 'Stop'

$projectDir = Split-Path -Parent $PSScriptRoot
$project = Join-Path $projectDir 'UnrealAA.uproject'
$engineBin = 'M:\Games\UE_5.6\Engine\Binaries\Win64'
$editor = Join-Path $engineBin 'UnrealEditor.exe'
$zen = Join-Path $engineBin 'zenserver.exe'
$saved = Join-Path $projectDir 'Saved'
$zenData = Join-Path $saved 'ZenReviewCacheAsio'
$shaderDir = Join-Path $saved 'ShaderWorkingDir'
$logDir = Join-Path $saved 'Logs'

$onlineFlags=@()
if ($Online) {
    & (Join-Path $PSScriptRoot 'setup_online_coop.ps1') -Check
    $onlineFlags=@('-CustomConfig=AAOnline','-WadOnline')
}
if ($Check) {
    foreach ($file in @($editor,$project,$zen,(Join-Path $projectDir 'Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'))) {
        if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file." }
    }
    Write-Host "Game launcher prerequisites found. Additional flags $onlineFlags"
    return
}

function Write-Status($Message) {
    Write-Host "[RunGame] $Message"
}

function Test-ZenReady {
    $client = [Net.Sockets.TcpClient]::new()
    try {
        $client.Connect('127.0.0.1', 8558)
        return $true
    } catch [Net.Sockets.SocketException] {
        return $false
    } finally {
        $client.Dispose()
    }
}

foreach ($file in $project, $editor, $zen) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
        Write-Status "Required file missing: $file"
        exit 2
    }
}

$launchLock = $null
$game = $null
try {
    [IO.Directory]::CreateDirectory($saved) | Out-Null
    try {
        $launchLock = [IO.File]::Open((Join-Path $saved 'RunGame.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
    } catch [IO.IOException] {
        if (($_.Exception.HResult -band 0xffff) -ne 32) { throw }
        Write-Status 'WadTown is already starting or running for this project.'
        exit 4
    }

    # Retain the process identity in case the launcher console closes before the game.
    if ($launchLock.Length -eq 12) {
        $reader = [IO.BinaryReader]::new($launchLock, [Text.Encoding]::UTF8, $true)
        $previousGame = Get-Process -Id $reader.ReadInt32() -ErrorAction SilentlyContinue
        $previousStart = $reader.ReadInt64()
        $reader.Dispose()
        if ($previousGame -and $previousGame.StartTime -and
            $previousGame.StartTime.ToUniversalTime().Ticks -eq $previousStart) {
            Write-Status "WadTown is already running (PID $($previousGame.Id))."
            exit 4
        }
    }

    # Recognize games started before this launcher began recording process identities.
    if (Get-Process -Name UnrealEditor -ErrorAction SilentlyContinue) {
        $projectArgument = '(?:^|\s)(?:"{0}"|{0})(?=\s|$)' -f [regex]::Escape($project)
        $existingGame = Get-CimInstance Win32_Process -Filter "Name = 'UnrealEditor.exe'" -ErrorAction SilentlyContinue |
            Where-Object { $_.CommandLine -match $projectArgument -and $_.CommandLine -match '(?:^|\s)-game(?=\s|$)' } |
            Select-Object -First 1
        if ($existingGame) {
            Write-Status "This project is already running in game mode (PID $($existingGame.ProcessId))."
            exit 4
        }
    }

    [IO.Directory]::CreateDirectory($shaderDir) | Out-Null
    [IO.Directory]::CreateDirectory($logDir) | Out-Null
    $log = Join-Path $logDir ('RunGame-{0:yyyyMMdd-HHmmss-fff}.log' -f (Get-Date))

    Write-Status 'Checking the project-local Zen cache server...'
    if (-not (Test-ZenReady)) {
        Write-Status 'Starting Zen and waiting for it to listen on port 8558...'
        Start-Process -FilePath $zen -ArgumentList @(
            '--http', 'asio', '--http-forceloopback', '--port', '8558',
            '--data-dir', "`"$zenData`"", '--no-sentry', '--quiet'
        ) -WindowStyle Hidden

        $timer = [Diagnostics.Stopwatch]::StartNew()
        while (-not (Test-ZenReady)) {
            if ($timer.Elapsed.TotalSeconds -ge 20) {
                Write-Status 'Zen cache server did not start on port 8558.'
                exit 3
            }
            Start-Sleep -Milliseconds 250
        }
    }
    Write-Status 'Zen cache server is ready.'
    Write-Status "Starting WadTown. Log: $log"
    $gameArgs = @(
        "`"$project`"", '-game', '-windowed', '-ResX=1280', '-ResY=800', '-NoZenAutoLaunch=127.0.0.1:8558',
        "`"-ShaderWorkingDir=$shaderDir`"", "`"-abslog=$log`""
    ) + $onlineFlags
    $game = Start-Process -FilePath $editor -ArgumentList $gameArgs -PassThru -WindowStyle Normal

    if (-not $game.HasExited) {
        $launchLock.Position = 0
        $launchLock.SetLength(0)
        $writer = [IO.BinaryWriter]::new($launchLock, [Text.Encoding]::UTF8, $true)
        $writer.Write($game.Id)
        $writer.Write($game.StartTime.ToUniversalTime().Ticks)
        $writer.Dispose()
        $launchLock.Flush($true)
    }

    $timer = [Diagnostics.Stopwatch]::StartNew()
    $nextUpdate = 10
    Write-Status "Unreal is loading (PID $($game.Id))..."
    while (-not $game.WaitForExit(1000)) {
        if ((Test-Path -LiteralPath $log) -and
            (Select-String -LiteralPath $log -SimpleMatch 'Engine is initialized. Leaving FEngineLoop::Init()' -Quiet -ErrorAction SilentlyContinue)) {
            Write-Status 'Unreal finished startup. This launcher will close when you quit the game.'
            $game.WaitForExit()
            break
        }
        if ($timer.Elapsed.TotalSeconds -ge $nextUpdate) {
            Write-Status "Unreal is still loading ($([int]$timer.Elapsed.TotalSeconds)s)..."
            $nextUpdate += 10
        }
    }

    $result = $game.ExitCode
    if ($result -eq 0) {
        Write-Status 'WadTown closed.'
    } else {
        Write-Status "WadTown exited with code $result. Log: $log"
    }
    exit $result
} catch {
    Write-Status "Error: $($_.Exception.Message)"
    exit 1
} finally {
    if ($game) { $game.Dispose() }
    if ($launchLock) { $launchLock.Dispose() }
}
