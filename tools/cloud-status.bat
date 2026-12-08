@echo off
REM Shows the latest cloud builds and the details of the newest one.
setlocal EnableExtensions
cd /d "%~dp0.."
where gh >nul 2>nul || (echo [X] GitHub CLI not found - run "Connect GitHub" first. & exit /b 1)

echo Recent cloud builds:
gh run list --workflow build.yml --limit 5
echo.
for /f "delims=" %%i in ('gh run list --workflow build.yml --limit 1 --json databaseId --jq ".[0].databaseId"') do set "RUN=%%i"
if not defined RUN (echo No builds yet. & exit /b 0)
echo Details of the latest build (#%RUN%):
gh run view %RUN%
exit /b 0
