@echo off

set "oldSystemPath=%PATH%"
set "mingwBin=%~dp0Tools\MinGW\bin"
set "msysBin=%~dp0Tools\MinGW\msys\1.0\bin"

set "PATH=%mingwBin%;%msysBin%;%PATH%"

make.exe release COMPILE_PLATFORM=mingw32 BUILD_GAME_SO=0 BUILD_GAME_QVM=0

set "PATH=%oldSystemPath%"
pause