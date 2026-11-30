@echo off
setlocal EnableExtensions

rem Usage:
rem   RunTopDownReview.bat [WadPath] [MapName] [OutputPng] [ImageSize] [TimeoutSeconds]
rem Example:
rem   RunTopDownReview.bat "F:\lshields\UnrealAA\UnrealAA\Content\TestData\L30.MAP" L30 "F:\lshields\UnrealAA\UnrealAA\ReviewArtifacts\L30-topdown.png" 2048 180

set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"

set "RENDER_SCRIPT=%PROJECT_DIR%\scripts\render_topdown_review.py"

set "WAD_PATH=%~1"
if "%WAD_PATH%"=="" set "WAD_PATH=%PROJECT_DIR%\Content\TestData\L30.MAP"

set "MAP_NAME=%~2"
if "%MAP_NAME%"=="" set "MAP_NAME=L30"

set "OUTPUT_PNG=%~3"
if "%OUTPUT_PNG%"=="" set "OUTPUT_PNG=%PROJECT_DIR%\ReviewArtifacts\L30-topdown.png"

set "IMAGE_SIZE=%~4"
if "%IMAGE_SIZE%"=="" set "IMAGE_SIZE=2048"

set "TIMEOUT_SEC=%~5"
if "%TIMEOUT_SEC%"=="" set "TIMEOUT_SEC=300"

echo [TopDownReview] Script : %RENDER_SCRIPT%
echo [TopDownReview] WAD    : %WAD_PATH%
echo [TopDownReview] Map    : %MAP_NAME%
echo [TopDownReview] Output : %OUTPUT_PNG%
echo [TopDownReview] Size   : %IMAGE_SIZE%

if not exist "%RENDER_SCRIPT%" (
  echo [TopDownReview] ERROR: Missing render script: %RENDER_SCRIPT%
  exit /b 2
)

if not exist "%WAD_PATH%" (
  echo [TopDownReview] ERROR: Missing map file: %WAD_PATH%
  exit /b 2
)

python "%RENDER_SCRIPT%" "%WAD_PATH%" "%MAP_NAME%" "%OUTPUT_PNG%" --size %IMAGE_SIZE%
exit /b %ERRORLEVEL%
