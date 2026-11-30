@echo off
setlocal EnableExtensions

rem Usage:
rem   RunHeadlessProbe.bat [WadPath] [MapName] [TimeoutSeconds]
rem Example:
rem   RunHeadlessProbe.bat "F:\lshields\UnrealAA\UnrealAA\Content\TestData\L30.MAP" L30 180

set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"

set "UPROJECT=%PROJECT_DIR%\UnrealAA.uproject"
set "EDITOR_EXE=M:\Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "LOG_PATH=%PROJECT_DIR%\Saved\Logs\HeadlessProbe.log"

set "WAD_PATH=%~1"
if "%WAD_PATH%"=="" set "WAD_PATH=%PROJECT_DIR%\Content\TestData\L30.MAP"

set "MAP_NAME=%~2"
if "%MAP_NAME%"=="" set "MAP_NAME=L30"

set "TIMEOUT_SEC=%~3"
if "%TIMEOUT_SEC%"=="" set "TIMEOUT_SEC=300"

echo [HeadlessProbe] Project: %UPROJECT%
echo [HeadlessProbe] Editor : %EDITOR_EXE%
echo [HeadlessProbe] WAD    : %WAD_PATH%
echo [HeadlessProbe] Map    : %MAP_NAME%
echo [HeadlessProbe] Timeout: %TIMEOUT_SEC%s
echo [HeadlessProbe] Log    : %LOG_PATH%

if not exist "%UPROJECT%" (
  echo [HeadlessProbe] ERROR: Missing project file: %UPROJECT%
  exit /b 2
)

if not exist "%EDITOR_EXE%" (
  echo [HeadlessProbe] ERROR: Missing UnrealEditor-Cmd.exe: %EDITOR_EXE%
  exit /b 2
)

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference = 'Stop';" ^
  "$uproject = '%UPROJECT%';" ^
  "$editor = '%EDITOR_EXE%';" ^
  "$wad = '%WAD_PATH%';" ^
  "$map = '%MAP_NAME%';" ^
  "$timeoutSec = [int]'%TIMEOUT_SEC%';" ^
  "$logPath = '%LOG_PATH%';" ^
  "if (Test-Path $logPath) { Remove-Item $logPath -Force };" ^
  "$wadForCmd = $wad -replace '\\', '/';" ^
  "$execCmd = ('AA.LoadWad {0} {1},Quit' -f $wadForCmd, $map);" ^
  "$args = @($uproject, '-unattended', '-nop4', '-nullrhi', '-nosplash', '-stdout', '-FullStdOutLogOutput', ('-abslog=' + $logPath), ('-ExecCmds=\"' + $execCmd + '\"'));" ^
  "$p = Start-Process -FilePath $editor -ArgumentList $args -PassThru;" ^
  "$deadline = (Get-Date).AddSeconds($timeoutSec);" ^
  "$sawSuccess = $false; $sawFailure = $false;" ^
  "while ((Get-Date) -lt $deadline -and -not $p.HasExited) {" ^
  "  Start-Sleep -Milliseconds 500;" ^
  "  if (Test-Path $logPath) {" ^
  "    $tail = Get-Content $logPath -Tail 80 -ErrorAction SilentlyContinue;" ^
  "    if ($tail -match 'AA\.LoadWad succeeded') { $sawSuccess = $true; break }" ^
  "    if ($tail -match 'AA\.LoadWad failed' -or $tail -match 'Usage: AA\.LoadWad') { $sawFailure = $true; break }" ^
  "  }" ^
  "};" ^
  "$timedOut = ((Get-Date) -ge $deadline -and -not $p.HasExited);" ^
  "$hadExited = $p.HasExited;" ^
  "$exitCode = $null; if ($hadExited) { $exitCode = $p.ExitCode };" ^
  "if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force };" ^
  "Write-Host ('[HeadlessProbe] Result: SuccessSeen=' + $sawSuccess + ' FailureSeen=' + $sawFailure + ' TimedOut=' + $timedOut + ' HadExited=' + $hadExited + ' ExitCode=' + $exitCode);" ^
  "if (Test-Path $logPath) { Write-Host ('[HeadlessProbe] Tail: ' + $logPath); Get-Content $logPath -Tail 40 };" ^
  "if ($sawSuccess) { exit 0 }" ^
  "if ($sawFailure) { exit 1 }" ^
  "if ($timedOut) { exit 124 }" ^
  "exit 1"

set "RC=%ERRORLEVEL%"
echo [HeadlessProbe] ExitCode=%RC%
exit /b %RC%
