@echo off
setlocal
cd /d "%~dp0"
if exist env.bat (call env.bat) else (call env.example.bat)
cmake -S . -B build\release -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build\release || exit /b 1
if not exist dist\windows mkdir dist\windows
copy /y "build\release\PlatformDemo.exe" "dist\windows\PlatformDemo.exe" >nul || exit /b 1
windeployqt --release --compiler-runtime --dir "dist\windows" "dist\windows\PlatformDemo.exe" || exit /b 1
echo Ready: dist\windows\PlatformDemo.exe
