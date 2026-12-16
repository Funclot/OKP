@echo off
rem Copy to env.bat and adapt these four tool paths.
set "QT_KIT=C:\Qt\6.12.1\mingw_64"
set "QT_TOOLS=C:\Qt\Tools"
set "PATH=%QT_KIT%\bin;%QT_TOOLS%\mingw1510_64\bin;%QT_TOOLS%\CMake_64\bin;%QT_TOOLS%\Ninja;%PATH%"
cd /d "%~dp0"
