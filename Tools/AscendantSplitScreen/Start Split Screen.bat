@echo off
set "scriptDir=%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%scriptDir%Start-AscendantSplitScreen.ps1" -Layout SideBySide
if errorlevel 1 pause
