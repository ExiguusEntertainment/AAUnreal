@echo off
setlocal EnableExtensions
title Amulets and Armor - Epic Online Co-op Pair
powershell -NoProfile -File "%~dp0scripts\run_online_coop_pair.ps1" %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" if "%~1"=="" pause
exit /b %RESULT%
