@echo off
setlocal
set "TOOL_DIR=%~dp0"
for %%I in ("%TOOL_DIR%..\..") do set "PROJECT_ROOT=%%~fI"
set "URL=http://127.0.0.1:8765/tools/texture-preview/"

py -3 "%TOOL_DIR%build_texture_manifest.py"
if errorlevel 1 (
  echo Failed to build the texture list. Install Python 3 or check the project folder.
  pause
  exit /b 1
)

start "AA Texture Preview Server" /min py -3 -m http.server 8765 --bind 127.0.0.1 --directory "%PROJECT_ROOT%"
timeout /t 2 /nobreak >nul
start "" "%URL%"
endlocal
