@echo off
setlocal
cd /d "%~dp0"
if not "%~1"=="" set "BOOST_ROOT=%~1"
if exist "boost\boost\json\src.hpp" if not defined BOOST_ROOT set "BOOST_ROOT=%CD%\boost"
if not defined BOOST_ROOT if exist "..\..\..\work\boost_1_88_0\boost\json\src.hpp" set "BOOST_ROOT=%CD%\..\..\..\work\boost_1_88_0"
if not exist "%BOOST_ROOT%\boost\json\src.hpp" (
  echo Usage: build.cmd "C:\libs\boost_1_88_0"
  exit /b 1
)
set "FINDER=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%FINDER%" exit /b 1
for /f "usebackq tokens=*" %%i in (`"%FINDER%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
set "BIN=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
"%BIN%\cmake.exe" -S . -B build -A x64 "-DBOOST_HEADERS=%BOOST_ROOT%" || exit /b 1
"%BIN%\cmake.exe" --build build --config Release --parallel 1 || exit /b 1
"%BIN%\ctest.exe" --test-dir build -C Release --output-on-failure || exit /b 1
echo Ready: build\Release\checker.exe
