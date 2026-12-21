@echo off
setlocal EnableExtensions
call "%~1\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b %errorlevel%
cmake -S "%~dp0." -B "%~dp0build" -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b %errorlevel%
cmake --build "%~dp0build" --parallel 4
if errorlevel 1 exit /b %errorlevel%
if /I "%~2"=="skip-tests" exit /b 0
ctest --test-dir "%~dp0build" --output-on-failure
exit /b %errorlevel%
