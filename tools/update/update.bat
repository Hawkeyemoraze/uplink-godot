@echo off
rem ReImagined: double-click to fetch the latest build. See update.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0update.ps1" %*
pause
