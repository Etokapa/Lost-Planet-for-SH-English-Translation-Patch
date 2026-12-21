@echo off
setlocal EnableExtensions

set "LOCALE=%~1"
if not defined LOCALE set "LOCALE=en-US"
set "ROOT=%~dp0.."
set "TOOL=%ROOT%\tools\lpsh-localization-tool.jar"
set "CATALOG=%ROOT%\Localization\%LOCALE%.po"
set "JAVA=%ROOT%\tools\jdk-26\bin\java.exe"

if not exist "%TOOL%" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\LocalizationTool\build.ps1"
    if errorlevel 1 exit /b %errorlevel%
)

if not exist "%CATALOG%" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\LocalizationTool\Initialize-Catalog.ps1" -Locale "%LOCALE%"
    if errorlevel 1 exit /b %errorlevel%
)

start "" "%JAVA%" -jar "%TOOL%" gui --catalog "%CATALOG%" --locale "%LOCALE%"
exit /b 0
