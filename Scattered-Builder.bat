@echo off
REM Double-click this file to open the Scattered Builder window.
start "" powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0tools\ScatteredBuilder.ps1"
