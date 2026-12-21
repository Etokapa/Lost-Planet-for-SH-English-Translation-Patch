@echo off
if /I "%~1"=="windows" (
    if "%~2"=="" (
        powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0native-engine\build.ps1" -Locale "en-US"
    ) else (
        powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0native-engine\build.ps1" -Locale "%~2"
    )
    exit /b
)
call "%~dp0Edited\Repack.bat" %*
exit /b %errorlevel%
