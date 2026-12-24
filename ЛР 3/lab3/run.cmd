@echo off
setlocal
cd /d "%~dp0"
set "SERVER=bin\checker.exe"
if exist "build\Release\checker.exe" set "SERVER=build\Release\checker.exe"
echo Press Ctrl+C to stop the server. Storage: data.json
"%SERVER%" 8080 data.json
if errorlevel 1 pause
