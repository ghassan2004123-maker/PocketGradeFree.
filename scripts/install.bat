@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem Installs Pocket Grade Free for DaVinci Resolve. Right-click -> "Run as administrator".
rem   install.bat              install
rem   install.bat /uninstall   remove
setlocal EnableExtensions
net session >nul 2>&1
if errorlevel 1 (
    echo Please right-click install.bat and choose "Run as administrator".
    pause
    exit /b 1
)
set "DEST=%CommonProgramFiles%\OFX\Plugins\PocketGradeFree.ofx.bundle"
tasklist /FI "IMAGENAME eq Resolve.exe" 2>nul | find /I "Resolve.exe" >nul
if not errorlevel 1 (
    echo Please close DaVinci Resolve first.
    pause
    exit /b 1
)
if /I "%~1"=="/uninstall" (
    if exist "%DEST%" rmdir /S /Q "%DEST%"
    echo Removed %DEST%
    pause
    exit /b 0
)
if not exist "%~dp0PocketGradeFree.ofx.bundle\Contents\Win64\PocketGradeFree.ofx" (
    echo Bundle not found next to install.bat: %~dp0PocketGradeFree.ofx.bundle
    pause
    exit /b 1
)
if exist "%DEST%" rmdir /S /Q "%DEST%"
xcopy /E /I /Y /Q "%~dp0PocketGradeFree.ofx.bundle" "%DEST%" >nul
if errorlevel 1 (
    echo Copy failed.
    pause
    exit /b 1
)
echo Installed: %DEST%
echo Start DaVinci Resolve - Color page - Effects - OpenFX - Pocket Grade Free
pause
exit /b 0
