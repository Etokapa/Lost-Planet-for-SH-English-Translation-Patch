@echo off
setlocal EnableExtensions

set "PROFILE=%~1"
if not defined PROFILE set "PROFILE=Player2"

set "ROOM_CODE="
set /p "ROOM_CODE=Enter the six-character room code: "
if not defined ROOM_CODE (
    echo No room code entered.
    pause
    exit /b 1
)

call "%~dp0..\Repack.bat" opendoja en-US join "%ROOM_CODE%" "%PROFILE%"
exit /b %errorlevel%
