@echo off
setlocal
cd /d "%~dp0"
if "%~1"=="" (
    start "" "%~dp0patch-runtime\bin\javaw.exe" -jar "%~dp0kit\patcher.jar"
) else (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Patcher.ps1" %*
)
