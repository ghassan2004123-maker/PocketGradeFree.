@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem One-click Windows x64 build for Pocket Grade Free (Visual Studio 2022).
rem Works from a git clone OR an unzipped download: no git and no PowerShell needed.
rem Needs: Visual Studio 2022 with "Desktop development with C++" (includes CMake),
rem        and internet access on the first run (downloads the OpenFX SDK).
setlocal EnableExtensions
cd /d "%~dp0"
set "VERSION=0.1.2"
set "LOGDIR=%CD%\build\logs"
if exist "%LOGDIR%" rmdir /S /Q "%LOGDIR%"
mkdir "%LOGDIR%"

rem ---------- locate CMake (PATH first, then the copy bundled with Visual Studio 2022)
rem (variables used inside ( ) blocks must be set BEFORE the block: cmd expands them at parse time)
set "CMAKE="
set "VSDIR="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSRANGE=[17.0,18.0)"
where cmake >nul 2>nul
if not errorlevel 1 set "CMAKE=cmake"
if defined CMAKE goto :cmake_found
if not exist "%VSWHERE%" goto :cmake_found
"%VSWHERE%" -products * -version "%VSRANGE%" -property installationPath > "%TEMP%\pgf_vs.txt" 2>nul
set /p VSDIR=<"%TEMP%\pgf_vs.txt"
if not defined VSDIR goto :cmake_found
set "VSCMAKE=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if exist "%VSCMAKE%" set "CMAKE=%VSCMAKE%"
:cmake_found
if not defined CMAKE (
    echo ERROR: CMake not found. Install Visual Studio 2022 with "Desktop development with C++"
    echo        ^(it includes CMake^) or install CMake from https://cmake.org/download/
    pause
    exit /b 1
)
set "CTEST=ctest"
if /I not "%CMAKE%"=="cmake" set "CTEST=%CMAKE:cmake.exe=ctest.exe%"
echo Using CMake: %CMAKE%

rem ---------- 1. configure (downloads the OpenFX SDK if needed)
echo [1/5] Configuring ^(Visual Studio 17 2022, x64^)...
"%CMAKE%" -S . -B build -G "Visual Studio 17 2022" -A x64 -DPGF_BUILD_PLUGIN=ON -DPGF_REQUIRE_OFX=ON > "%LOGDIR%\1_configure.txt" 2>&1
if errorlevel 1 ( set "STEP=configure" & goto :fail )

rem ---------- 2. build
echo [2/5] Building Release...
"%CMAKE%" --build build --config Release > "%LOGDIR%\2_build.txt" 2>&1
if errorlevel 1 ( set "STEP=build" & goto :fail )

rem ---------- 3. unit tests
echo [3/5] Running unit tests...
"%CTEST%" --test-dir build -C Release --output-on-failure > "%LOGDIR%\3_tests.txt" 2>&1
if errorlevel 1 ( set "STEP=unit tests" & goto :fail )

rem ---------- 4. verify bundle layout, x64, OFX exports
echo [4/5] Verifying bundle and OFX entry points...
"%CMAKE%" -DBUILD_DIR=build -DCONFIG=Release -P scripts\verify_bundle.cmake > "%LOGDIR%\4_verify.txt" 2>&1
if errorlevel 1 ( set "STEP=bundle verification" & goto :fail )

rem ---------- 5. package
echo [5/5] Packaging...
"%CMAKE%" -DBUILD_DIR=build -DCONFIG=Release -DVERSION=%VERSION% -P scripts\package.cmake > "%LOGDIR%\5_package.txt" 2>&1
if errorlevel 1 ( set "STEP=packaging" & goto :fail )

echo.
echo ============================================================
echo  BUILD OK
echo  Plugin bundle : build\bundle\Release\PocketGradeFree.ofx.bundle
echo  Install zip   : dist\PocketGradeFree-%VERSION%-win64.zip
echo  Logs          : build\logs
echo  NOTE: this proves it BUILDS, not that it works in Resolve.
echo        Next: install.bat as Administrator, then docs\TESTING.md
echo ============================================================
"%CMAKE%" -E tar cf "build\logs.zip" --format=zip "build\logs" >nul 2>&1
pause
exit /b 0

:fail
echo.
echo ============================================================
echo  FAILED at step: %STEP%
echo ============================================================
echo --- error lines:
findstr /I /C:"error C" /C:"error LNK" /C:"error MSB" /C:"fatal error" /C:"CMake Error" /C:"FAIL" "%LOGDIR%\*.txt"
echo.
"%CMAKE%" -E tar cf "build\logs.zip" --format=zip "build\logs" >nul 2>&1
echo Please send me the file:  %CD%\build\logs.zip
echo ^(or paste the error lines above^).
pause
exit /b 1
