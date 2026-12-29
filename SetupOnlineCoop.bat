@echo off
setlocal EnableExtensions
title Amulets and Armor - Epic Online Services
powershell -NoProfile -File "%~dp0scripts\setup_online_coop.ps1" %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" if "%~1"=="" pause
exit /b %RESULT%
