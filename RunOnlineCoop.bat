@echo off
setlocal EnableExtensions
title Amulets and Armor - Epic Online Services
powershell -NoProfile -File "%~dp0scripts\run_game.ps1" -Online %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" if "%~1"=="" pause
exit /b %RESULT%
