@echo off
setlocal
cd /d "%~dp0"
set "SERVER=bin\checker.exe"
if exist "build\Release\checker.exe" set "SERVER=build\Release\checker.exe"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0demo.ps1" -Server "%SERVER%"
if errorlevel 1 (
  echo FAILED
  pause
  exit /b 1
)
pause
