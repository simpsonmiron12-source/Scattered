@echo off
REM ==========================================================================
REM  Scattered - Windows build (VST3 + Standalone)
REM  Usage:  tools\build-windows.bat           (Release)
REM          tools\build-windows.bat debug     (Debug)
REM          tools\build-windows.bat clean     (delete build folders)
REM ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0.."

if /I "%~1"=="clean" (
    echo Removing build and dist folders...
    if exist build rmdir /s /q build
    if exist dist\Windows rmdir /s /q dist\Windows
    echo Clean done.
    exit /b 0
)

set "CONFIG=Release"
if /I "%~1"=="debug" set "CONFIG=Debug"

echo ============================================================
echo   Scattered Windows build  (%CONFIG%)
echo ============================================================

call "%~dp0check-tools.bat" quiet
if errorlevel 1 exit /b 1

echo.
echo [1/4] Configuring (first run downloads JUCE, this takes a few minutes)...
cmake -S . -B build -A x64 -Wno-dev
if errorlevel 1 goto :fail

echo.
echo [2/4] Compiling...
cmake --build build --config %CONFIG% --parallel
if errorlevel 1 goto :fail

echo.
echo [3/4] Running engine tests...
ctest --test-dir build -C %CONFIG% --output-on-failure
if errorlevel 1 goto :fail

echo.
echo [4/4] Copying results to dist\Windows ...
set "ART=build\Scattered_artefacts\%CONFIG%"
if not exist dist\Windows mkdir dist\Windows
if exist "dist\Windows\Scattered.vst3" rmdir /s /q "dist\Windows\Scattered.vst3"
robocopy "%ART%\VST3\Scattered.vst3" "dist\Windows\Scattered.vst3" /E /NFL /NDL /NJH /NJS >nul
if errorlevel 8 goto :fail
copy /y "%ART%\Standalone\Scattered.exe" "dist\Windows\Scattered.exe" >nul

echo.
echo ============================================================
echo   BUILD OK
echo   VST3:       dist\Windows\Scattered.vst3
echo   Standalone: dist\Windows\Scattered.exe
echo   Use "Install VST3" in the builder (or tools\install-windows.bat)
echo   to copy it into C:\Program Files\Common Files\VST3
echo ============================================================
exit /b 0

:fail
echo.
echo ************************************************************
echo   BUILD FAILED - scroll up for the first error message.
echo ************************************************************
exit /b 1
