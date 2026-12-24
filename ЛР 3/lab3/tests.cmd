@echo off
setlocal
cd /d "%~dp0"
set "TESTS=bin\checker_tests.exe"
if exist "build\Release\checker_tests.exe" set "TESTS=build\Release\checker_tests.exe"
"%TESTS%"
set "RESULT=%ERRORLEVEL%"
pause
exit /b %RESULT%
