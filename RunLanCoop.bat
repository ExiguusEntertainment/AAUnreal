@echo off
setlocal EnableExtensions
title Amulets and Armor LAN Co-op
powershell -NoProfile -File "%~dp0scripts\run_lan_coop.ps1" %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" pause
exit /b %RESULT%
