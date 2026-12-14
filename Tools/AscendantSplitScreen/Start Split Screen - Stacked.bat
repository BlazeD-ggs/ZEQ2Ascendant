@echo off
set "scriptDir=%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%scriptDir%Start-AscendantSplitScreen.ps1" -Layout Stacked
if errorlevel 1 pause
