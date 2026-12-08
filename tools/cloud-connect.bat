@echo off
REM ==========================================================================
REM  Connects this Scattered folder to YOUR-GITHUB-NAME/Scattered (private) and uploads it.
REM  Used by "Connect GitHub" and "Send to cloud and build".
REM    - repo doesn't exist yet          -> creates it (private)
REM    - repo already exists             -> uses it
REM    - repo has an older Scattered in it (e.g. you unzipped a new version)
REM                                      -> replaces it with this folder
REM  Exit code 0 = uploaded.
REM ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0.."

set "GHUSER="
for /f "delims=" %%u in ('gh api user --jq .login 2^>nul') do set "GHUSER=%%u"
if not defined GHUSER (echo [X] Not logged in to GitHub - click "1. Connect GitHub" first. & exit /b 1)
set "REPO=%GHUSER%/Scattered"

REM ---- local repository
if not exist ".git" (
    git init -q -b main
    echo [OK] New local repository.
)
git config user.name  >nul 2>nul || git config user.name  "%GHUSER%"
git config user.email >nul 2>nul || git config user.email "%GHUSER%@users.noreply.github.com"
for /f "delims=" %%b in ('git rev-parse --abbrev-ref HEAD 2^>nul') do set "BRANCH=%%b"
if not defined BRANCH set "BRANCH=main"
if "%BRANCH%"=="HEAD" set "BRANCH=main"
git add -A
git diff --cached --quiet
if errorlevel 1 (
    git commit -q -m "Scattered %DATE% %TIME%"
    echo [OK] Saved your latest changes.
)

REM ---- GitHub repository
git remote get-url origin >nul 2>nul
if errorlevel 1 (
    gh repo view "%REPO%" >nul 2>nul
    if errorlevel 1 (
        echo Creating private repository %REPO% ...
        gh repo create Scattered --private
        if errorlevel 1 (echo [X] Could not create %REPO%. & exit /b 1)
    ) else (
        echo [OK] Found your existing repository %REPO% - using it.
    )
    git remote add origin "https://github.com/%REPO%.git"
)
for /f "delims=" %%r in ('git remote get-url origin') do echo     GitHub repo: %%r

REM ---- upload
echo Uploading...
git push -u origin %BRANCH% 2>nul
if not errorlevel 1 goto :uploaded

REM Push refused: GitHub has commits we don't have.
git fetch -q origin %BRANCH% 2>nul
git merge-base HEAD FETCH_HEAD >nul 2>nul
if errorlevel 1 (
    echo GitHub has an older, separate copy of Scattered ^(normal after unzipping a new version^).
    echo Replacing it with this folder...
    git push --force -u origin %BRANCH%
    if errorlevel 1 (echo [X] Upload failed - see the message above. & exit /b 1)
    goto :uploaded
)
echo [X] GitHub has newer changes than this folder ^(were files edited on github.com?^).
echo     Nothing was overwritten. Download them first with:  git pull origin %BRANCH%
exit /b 1

:uploaded
echo [OK] Uploaded to %REPO% ^(%BRANCH%^) - the cloud build starts automatically.
exit /b 0
