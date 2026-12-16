@echo off
rem Set QTDIR and MINGWDIR before running this file, or copy it to env.bat.
rem Example paths (without personal settings):
rem set "QTDIR=C:\Qt\6.12.1\mingw_64"
rem set "MINGWDIR=C:\Qt\Tools\mingw1510_64"
rem set "QTTOOLS=C:\Qt\Tools"
if defined QTDIR set "PATH=%QTDIR%\bin;%PATH%"
if defined MINGWDIR set "PATH=%MINGWDIR%\bin;%PATH%"
if defined QTTOOLS set "PATH=%QTTOOLS%\CMake_64\bin;%QTTOOLS%\Ninja;%PATH%"
