@echo off
setlocal EnableExtensions

set "EDITOR_EXE=M:\Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "UPROJECT=F:\lshields\UnrealAA\UnrealAA\UnrealAA.uproject"
set "OPEN_MAP=/Engine/Maps/Entry"

set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"

set "WAD_PATH=%~1"
if "%WAD_PATH%"=="" set "WAD_PATH=%PROJECT_DIR%\Content\TestData\L30.MAP"

set "MAP_NAME=%~2"
if "%MAP_NAME%"=="" set "MAP_NAME=L30"

set "OUTPUT_PNG=%~3"
if "%OUTPUT_PNG%"=="" set "OUTPUT_PNG=ReviewArtifacts\L30-perspective.png"

set "IMAGE_SIZE=%~4"
if "%IMAGE_SIZE%"=="" set "IMAGE_SIZE=1600"

set "http_proxy="
set "https_proxy="
set "all_proxy="
set "HTTP_PROXY="
set "HTTPS_PROXY="
set "ALL_PROXY="
set "no_proxy=localhost,127.0.0.1,::1"
set "NO_PROXY=localhost,127.0.0.1,::1"

echo [PerspectiveReview] Map    : %OPEN_MAP%
echo [PerspectiveReview] WAD    : %WAD_PATH%
echo [PerspectiveReview] Marker : %MAP_NAME%
echo [PerspectiveReview] Output : %OUTPUT_PNG%
echo [PerspectiveReview] Size   : %IMAGE_SIZE%

if not exist "%EDITOR_EXE%" (
  echo [PerspectiveReview] ERROR: Missing UnrealEditor-Cmd.exe: %EDITOR_EXE%
  exit /b 2
)

if not exist "%UPROJECT%" (
  echo [PerspectiveReview] ERROR: Missing project file: %UPROJECT%
  exit /b 2
)

if not exist "%WAD_PATH%" (
  echo [PerspectiveReview] ERROR: Missing map file: %WAD_PATH%
  exit /b 2
)

"%EDITOR_EXE%" "%UPROJECT%" "%OPEN_MAP%" -unattended -nop4 -nosplash -log -DDC-ForceMemoryCache -ExecCmds="AA.ExportPerspectiveReview %WAD_PATH% %MAP_NAME% %OUTPUT_PNG% %IMAGE_SIZE%,QUIT_EDITOR"
set "RUN_EXIT=%ERRORLEVEL%"
if %RUN_EXIT%==0 if exist "%OUTPUT_PNG%" (
  start "" "%OUTPUT_PNG%"
)
exit /b %RUN_EXIT%
