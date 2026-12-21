@echo off
setlocal EnableExtensions

set "MODE=%~1"
if not defined MODE set "MODE=opendoja"
set "LOCALE=%~2"
if not defined LOCALE set "LOCALE=en-US"
set "MATCH_MODE=%~3"
if not defined MATCH_MODE set "MATCH_MODE=offline"
set "ROOM_CODE=%~4"
set "PROFILE=%~5"
if not defined PROFILE set "PROFILE=Default"

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Repack.ps1" -Mode "%MODE%" -Locale "%LOCALE%" -MatchMode "%MATCH_MODE%" -RoomCode "%ROOM_CODE%" -Profile "%PROFILE%"
set "RESULT=%ERRORLEVEL%"

if not "%RESULT%"=="0" (
    echo.
    echo Repack failed with exit code %RESULT%.
    pause
)

exit /b %RESULT%
