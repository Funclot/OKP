@echo off
setlocal
cd /d "%~dp0.."
if exist env.bat call env.bat
set "BUILD_DIR=%~1"
if not defined BUILD_DIR set "BUILD_DIR=build\release"
set "DIST_DIR=dist\windows"
if not exist "%BUILD_DIR%\DeployDemo.exe" exit /b 1
if not exist "%DIST_DIR%" mkdir "%DIST_DIR%" || exit /b 1
copy /y "%BUILD_DIR%\DeployDemo.exe" "%DIST_DIR%\" >nul || exit /b 1
windeployqt --release --compiler-runtime --force --dir "%DIST_DIR%" "%DIST_DIR%\DeployDemo.exe" || exit /b 1
echo Ready: %DIST_DIR%\DeployDemo.exe
