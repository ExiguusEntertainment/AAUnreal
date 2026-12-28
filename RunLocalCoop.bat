@echo off
setlocal EnableExtensions
title Amulets and Armor Local Co-op
powershell -NoProfile -File "%~dp0scripts\run_local_coop.ps1" %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" pause
exit /b %RESULT%
