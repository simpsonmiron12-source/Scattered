@echo off
REM ==========================================================================
REM  Scattered - BUILD EVERYTHING in one go:
REM    1. Windows VST3 + standalone app (+ tests)
REM    2. Windows installer  (Scattered-x.x.x-Windows-Setup.exe)
REM    3. Mac build in the cloud (VST3 + AU + app + .pkg installer) - waits for it
REM    4. Everything collected in  dist\Release\Scattered-x.x.x\
REM ==========================================================================
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0.."

set "VERSION="
for /f "tokens=4 delims=( " %%v in ('findstr /r /c:"^project(Scattered VERSION" CMakeLists.txt') do set "VERSION=%%v"
if not defined VERSION set "VERSION=0.0.0"
set "OUT=dist\Release\Scattered-%VERSION%"
set "WIN_OK=0" & set "INST_OK=0" & set "MAC_OK=0"

echo ############################################################
echo   Scattered %VERSION% by OCR Audio - BUILD EVERYTHING
echo ############################################################
echo.
findstr /c:"publicKeyModulusHex  = \"\"" Source\ocr_licensing\LicenseServerConfig.h >nul 2>&1
if not errorlevel 1 (
    echo [!] LICENSING IS OFF: Source\ocr_licensing\LicenseServerConfig.h is still the empty placeholder.
    echo     This build will be an unlocked DEVELOPER BUILD with no trial. In Scattered-Builder.bat click
    echo     LICENSE SETUP ^(bottom left^) and press APPLY TO SCATTERED, then build again.
    echo.
)

REM ---------------------------------------------------------------- 1. Windows
echo ===== STEP 1/4: Windows plugin + app =====
call "%~dp0build-windows.bat"
if errorlevel 1 (
    echo.
    echo [X] Windows build failed - fix the first error above, then run BUILD EVERYTHING again.
    exit /b 1
)
set "WIN_OK=1"

REM ---------------------------------------------------------------- 2. Installer
echo.
echo ===== STEP 2/4: Windows installer =====
call "%~dp0build-installer-windows.bat"
if errorlevel 1 (
    echo [!] Windows installer skipped - see the message above. Continuing with the Mac build.
) else (
    set "INST_OK=1"
)

REM ---------------------------------------------------------------- 3. Mac (cloud)
echo.
echo ===== STEP 3/4: Mac build in the cloud =====
where gh >nul 2>nul
if errorlevel 1 (
    echo [!] Mac skipped: GitHub CLI not installed. Install https://cli.github.com/ and click "Connect GitHub" once.
    goto :collect
)
gh auth status >nul 2>nul
if errorlevel 1 (
    echo [!] Mac skipped: not logged in to GitHub yet. Click "Connect GitHub (first time)" once, then BUILD EVERYTHING again.
    goto :collect
)
gh auth setup-git >nul 2>nul

if not exist ".git" git init -b main >nul
git config user.name  >nul 2>nul || git config user.name  "Scattered Builder"
git config user.email >nul 2>nul || git config user.email "builder@scattered.local"
git add -A
git diff --cached --quiet || git commit -q -m "Scattered %VERSION% build %DATE% %TIME%"

git remote get-url origin >nul 2>nul
if errorlevel 1 (
    echo Creating your private GitHub repository "Scattered" ...
    gh repo create Scattered --private --source . --remote origin --push
    if errorlevel 1 (
        echo [!] Mac skipped: couldn't create the GitHub repo. Click "Connect GitHub (first time)" to see why.
        goto :collect
    )
) else (
    for /f "delims=" %%b in ('git rev-parse --abbrev-ref HEAD') do set "BRANCH=%%b"
    git push -u origin !BRANCH!
    if errorlevel 1 (
        echo [!] Mac skipped: push to GitHub failed.
        goto :collect
    )
)

for /f "delims=" %%s in ('git rev-parse HEAD') do set "SHA=%%s"
for /f "delims=" %%b in ('git rev-parse --abbrev-ref HEAD') do set "BRANCH=%%b"

REM A push starts the build automatically; if there was nothing new, start one by hand.
set "RUN="
for /l %%i in (1,1,6) do if not defined RUN (
    ping -n 6 127.0.0.1 >nul
    for /f "delims=" %%r in ('gh run list --workflow build.yml --commit !SHA! --limit 1 --json databaseId --jq ".[0].databaseId" 2^>nul') do set "RUN=%%r"
)
if not defined RUN (
    gh workflow run build.yml --ref !BRANCH! >nul 2>nul
    for /l %%i in (1,1,12) do if not defined RUN (
        ping -n 6 127.0.0.1 >nul
        for /f "delims=" %%r in ('gh run list --workflow build.yml --commit !SHA! --limit 1 --json databaseId --jq ".[0].databaseId" 2^>nul') do set "RUN=%%r"
    )
)
if not defined RUN (
    echo [!] Mac: couldn't find the cloud build. Use "Check cloud status" in a minute.
    goto :collect
)

echo Cloud build #!RUN! started. The Mac build takes about 10-15 minutes - this window updates as it goes...
gh run watch !RUN! --interval 30 --exit-status
if errorlevel 1 (
    echo [!] The cloud build reported a problem. Downloading whatever finished...
)
if exist dist\Cloud rmdir /s /q dist\Cloud
mkdir dist\Cloud
gh run download !RUN! -D dist\Cloud
if exist "dist\Cloud\Scattered-Installer-macOS" set "MAC_OK=1"

REM ---------------------------------------------------------------- 4. Collect
:collect
echo.
echo ===== STEP 4/4: Collecting everything =====
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"

if exist "dist\Installers\Scattered-%VERSION%-Windows-Setup.exe" copy /y "dist\Installers\Scattered-%VERSION%-Windows-Setup.exe" "%OUT%\" >nul
if "%WIN_OK%"=="1" powershell -NoProfile -Command "Compress-Archive -Path 'dist\Windows\*' -DestinationPath '%OUT%\Scattered-%VERSION%-Windows-plugin.zip' -Force"
if exist "dist\Cloud\Scattered-Installer-macOS" copy /y "dist\Cloud\Scattered-Installer-macOS\*.pkg" "%OUT%\" >nul
if exist "dist\Cloud\Scattered-macOS\Scattered-macOS.zip" copy /y "dist\Cloud\Scattered-macOS\Scattered-macOS.zip" "%OUT%\Scattered-%VERSION%-macOS-plugin.zip" >nul
if exist "docs\manual\Scattered-Manual.html" copy /y "docs\manual\Scattered-Manual.html" "%OUT%\" >nul

echo.
echo ############################################################
echo   DONE - everything is in %OUT%
echo ############################################################
if "%WIN_OK%"=="1"  (echo   [OK] Windows plugin + app) else (echo   [X]  Windows plugin)
if "%INST_OK%"=="1" (echo   [OK] Windows installer  Scattered-%VERSION%-Windows-Setup.exe) else (echo   [!]  Windows installer not built)
if "%MAC_OK%"=="1"  (echo   [OK] Mac installer      Scattered-%VERSION%-macOS.pkg) else (echo   [!]  Mac installer not built - see STEP 3 above)
echo.
dir /b "%OUT%"
start "" explorer "%OUT%"
exit /b 0
