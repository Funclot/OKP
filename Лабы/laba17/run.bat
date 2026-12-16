@echo off
setlocal
cd /d "%~dp0"
if exist env.bat (call env.bat) else (call env.example.bat)
if not exist build\release\PlatformDemo.exe (
    echo Build the project first.
    exit /b 1
)
start "" "build\release\PlatformDemo.exe"
