@echo off
setlocal
cd /d "%~dp0.."
if exist env.bat call env.bat
if not defined QT_DIR set "QT_DIR=C:\Qt\6.12.1\mingw_64"
if not defined MINGW_DIR set "MINGW_DIR=C:\Qt\Tools\mingw1510_64"
if not defined CMAKE_DIR set "CMAKE_DIR=C:\Qt\Tools\CMake_64\bin"
if not defined NINJA_DIR set "NINJA_DIR=C:\Qt\Tools\Ninja"
if not defined BUILD_DIR set "BUILD_DIR=build\windows-release"
if not defined DIST_DIR set "DIST_DIR=dist\windows"
set "PATH=%QT_DIR%\bin;%MINGW_DIR%\bin;%CMAKE_DIR%;%NINJA_DIR%;%PATH%"

if not exist "%QT_DIR%\bin\windeployqt.exe" (
    echo Qt MinGW kit not found. Copy env.example.bat to env.bat and set QT_DIR.
    exit /b 1
)
if not exist "%MINGW_DIR%\bin\g++.exe" (
    echo MinGW not found. Set MINGW_DIR in env.bat.
    exit /b 1
)
cmake -S . -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=%QT_DIR%" "-DCMAKE_CXX_COMPILER=%MINGW_DIR%/bin/g++.exe" || exit /b 1
cmake --build "%BUILD_DIR%" --parallel || exit /b 1
ctest --test-dir "%BUILD_DIR%" --output-on-failure || exit /b 1
cmake --install "%BUILD_DIR%" --prefix "%DIST_DIR%" || exit /b 1
"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --compiler-runtime --no-system-dxc-compiler --include-plugins qoffscreen --force --dir "%DIST_DIR%" "%DIST_DIR%\Currency.exe" || exit /b 1
set "PATH=%SystemRoot%\System32;%SystemRoot%"
set "QT_PLUGIN_PATH="
set "QT_QPA_PLATFORM_PLUGIN_PATH="
set "QT_QPA_PLATFORM=offscreen"
"%DIST_DIR%\Currency.exe" --check || exit /b 1
echo Run: "%DIST_DIR%\Currency.exe"
