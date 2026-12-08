@echo off
REM Copies the built Scattered.vst3 into the standard Windows VST3 folder (needs admin).
setlocal EnableExtensions
cd /d "%~dp0.."

net session >nul 2>&1
if errorlevel 1 (
    echo Asking Windows for administrator permission...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs -Wait"
    exit /b %errorlevel%
)

set "SRC="
if exist "dist\Windows\Scattered.vst3" set "SRC=dist\Windows\Scattered.vst3"
if not defined SRC if exist "dist\Cloud\Scattered-Windows\Scattered.vst3" set "SRC=dist\Cloud\Scattered-Windows\Scattered.vst3"
if not defined SRC (
    echo [X] No Scattered.vst3 found. Build first.
    exit /b 1
)

set "DEST=%CommonProgramFiles%\VST3\Scattered.vst3"
if exist "%DEST%" rmdir /s /q "%DEST%"
robocopy "%SRC%" "%DEST%" /E /NFL /NDL /NJH /NJS >nul
if errorlevel 8 (
    echo [X] Copy failed. Close your DAW and try again.
    exit /b 1
)
echo [OK] Installed to %DEST%
echo      Rescan plugins in your DAW (FL Studio: Options ^> Manage plugins ^> Find plugins).
exit /b 0
