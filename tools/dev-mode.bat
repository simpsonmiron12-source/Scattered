@echo off
REM ==========================================================================
REM  Scattered - DEV MODE (the in-plugin GUI builder)
REM  Builds a separate developer copy of the Standalone app (folder build-dev)
REM  with the DEV button switched on, then opens it straight into dev mode.
REM  Usage:  tools\dev-mode.bat          build if needed, then open
REM          tools\dev-mode.bat open     just open the last dev build
REM  In the app: click a control, drag to move, drag its corner to resize,
REM  then press SAVE. That writes Source\gui\Layout.json, which the next
REM  normal build bakes into the plugin.
REM ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0.."
set "EXE=build-dev\Scattered_artefacts\RelWithDebInfo\Standalone\Scattered.exe"

if /I "%~1"=="open" goto :open

call "%~dp0check-tools.bat" quiet
if errorlevel 1 exit /b 1

echo [1/2] Configuring the developer build (DEV MODE on)...
cmake -S . -B build-dev -A x64 -Wno-dev -DSCATTERED_DEVMODE=ON -DSCATTERED_TESTS=OFF
if errorlevel 1 goto :fail

echo [2/2] Compiling the Standalone app...
cmake --build build-dev --config RelWithDebInfo --target Scattered_Standalone --parallel
if errorlevel 1 goto :fail

:open
if not exist "%EXE%" (
    echo [X] No dev build yet. Run DEV MODE once without "open".
    exit /b 1
)
echo Opening Scattered in DEV MODE...
set "SCATTERED_DEVMODE=1"
start "" "%EXE%"
echo [OK] Dev mode is open. SAVE writes Source\gui\Layout.json - then build normally to bake it in.
exit /b 0

:fail
echo.
echo [X] The developer build failed - see the messages above.
exit /b 1
