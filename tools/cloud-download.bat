@echo off
REM Downloads the newest successful cloud build into dist\Cloud and unzips it.
setlocal EnableExtensions
cd /d "%~dp0.."
where gh >nul 2>nul || (echo [X] GitHub CLI not found - run "Connect GitHub" first. & exit /b 1)

set "RUN="
for /f "delims=" %%i in ('gh run list --workflow build.yml --status success --limit 1 --json databaseId --jq ".[0].databaseId"') do set "RUN=%%i"
if not defined RUN (
    echo [X] No finished successful cloud build yet. Check status and try again in a few minutes.
    exit /b 1
)

echo Downloading build #%RUN% ...
if exist dist\Cloud rmdir /s /q dist\Cloud
mkdir dist\Cloud
gh run download %RUN% -D dist\Cloud
if errorlevel 1 (echo [X] Download failed. & exit /b 1)

echo Unpacking the Windows build...
if exist "dist\Cloud\Scattered-Windows\Scattered-Windows.zip" powershell -NoProfile -Command "Expand-Archive -LiteralPath 'dist\Cloud\Scattered-Windows\Scattered-Windows.zip' -DestinationPath 'dist\Cloud\Scattered-Windows' -Force"
REM The Mac zip is left zipped on purpose: unzipping Mac plugins on Windows breaks them.

echo.
echo ============================================================
echo   Downloaded to dist\Cloud
echo   Mac:     dist\Cloud\Scattered-macOS\Scattered-macOS.zip
echo            Copy that .zip to your Mac, double-click it there,
echo            then double-click install-mac.command inside.
echo   Windows: dist\Cloud\Scattered-Windows\
echo.
echo   INSTALLERS (ready to give to users):
echo   Windows: dist\Cloud\Scattered-Installer-Windows\Scattered-x.x.x-Windows-Setup.exe
echo   Mac:     dist\Cloud\Scattered-Installer-macOS\Scattered-x.x.x-macOS.pkg
echo ============================================================
start "" explorer "dist\Cloud"
exit /b 0
