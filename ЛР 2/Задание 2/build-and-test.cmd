@echo off
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
set "CMBIN=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
if not exist "%CMBIN%\cmake.exe" goto :missing
"%CMBIN%\cmake.exe" --preset vs2026 || exit /b 1
"%CMBIN%\cmake.exe" --build --preset release --parallel 1 -- /nr:false || exit /b 1
"%CMBIN%\ctest.exe" --preset release || exit /b 1
echo Built and tested: build\Release\LogMerge.exe
exit /b 0
:missing
echo Install Visual Studio 2026 with Desktop development with C++ and CMake tools.
exit /b 1
