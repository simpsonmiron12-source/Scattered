@echo off
REM ==========================================================================
REM  One-time setup for the Mac cloud build.
REM  Logs you into GitHub and creates a private Scattered repository for you.
REM  GitHub then builds the Mac (and Windows + Linux) versions on its own machines.
REM ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0.."

where git >nul 2>nul || (echo [X] Git not found. Install: https://git-scm.com/download/win & goto :end)
where gh  >nul 2>nul || (echo [X] GitHub CLI not found. Install: https://cli.github.com/  then reopen the builder. & goto :end)

echo [1/2] Checking GitHub login...
gh auth status >nul 2>nul
if errorlevel 1 (
    echo You are not logged in yet. A browser window will open - approve the login there.
    gh auth login --web --git-protocol https
    if errorlevel 1 (echo [X] Login failed. & goto :end)
)
echo [OK] Logged in to GitHub.

echo.
echo [2/2] Connecting to your private GitHub repository and uploading...
call "%~dp0cloud-connect.bat"
if errorlevel 1 goto :end

echo.
echo ============================================================
echo   Cloud setup done. Your code is on GitHub and the first
echo   Mac + Windows + Linux build has started automatically.
echo   Use "Check Cloud Status" in the builder to follow it.
echo ============================================================

:end
echo.
pause
