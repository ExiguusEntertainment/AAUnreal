@echo off
setlocal EnableExtensions
title Amulets and Armor Launcher

echo [RunGame] Checking the game launcher...
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\run_game.ps1"
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" pause
exit /b %RESULT%
