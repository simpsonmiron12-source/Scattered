@echo off
REM Sends your latest code to GitHub and starts a cloud build (macOS + Windows + Linux).
setlocal EnableExtensions
cd /d "%~dp0.."

where gh >nul 2>nul || (echo [X] GitHub CLI not found - run "Connect GitHub" first. & exit /b 1)
gh auth status >nul 2>nul || (echo [X] Not logged in to GitHub - click "1. Connect GitHub" first. & exit /b 1)

for /f "delims=" %%c in ('git rev-parse HEAD 2^>nul') do set "BEFORE=%%c"
call "%~dp0cloud-connect.bat"
if errorlevel 1 exit /b 1
for /f "delims=" %%c in ('git rev-parse HEAD') do set "AFTER=%%c"
for /f "delims=" %%b in ('git rev-parse --abbrev-ref HEAD') do set "BRANCH=%%b"

if "%BEFORE%"=="%AFTER%" (
    echo No code changes - starting a fresh cloud build anyway...
    gh workflow run build.yml --ref %BRANCH%
    if errorlevel 1 (echo [X] Could not start the build. & exit /b 1)
)

echo.
echo Waiting for GitHub to register the run...
ping -n 9 127.0.0.1 >nul
gh run list --workflow build.yml --limit 3
echo.
echo The Mac build usually takes 8-15 minutes. Use "Check Cloud Status", then "Download Builds".
exit /b 0
