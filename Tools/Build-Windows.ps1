# Builds only in this checkout. No game installation is modified.
param(
    [string]$ToolchainBin = "",
    [ValidateRange(1,32)][int]$Jobs = 3
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$oldPath = $env:PATH
Push-Location -LiteralPath $root
try {
    if ($root -match '\s') { throw 'Use a short checkout path without spaces, for example C:\Ascendant.' }
    if ($ToolchainBin) {
        $bin = (Resolve-Path -LiteralPath $ToolchainBin).Path
        $env:PATH = "$bin;$oldPath"
    } elseif (Test-Path -LiteralPath 'Tools/MinGW-w64/bin/gcc.exe') {
        $env:PATH = "$root\Tools\MinGW-w64\bin;$oldPath"
    } elseif (Test-Path -LiteralPath 'Tools/MinGW/bin/gcc.exe') {
        $env:PATH = "$root\Tools\MinGW\bin;$root\Tools\MinGW\msys\1.0\bin;$oldPath"
    }
    foreach ($tool in 'gcc','make','sh','sed','tr','uname','windres') {
        if (-not (Get-Command "$tool.exe" -CommandType Application -ErrorAction SilentlyContinue)) {
            throw "$tool.exe missing. See BUILDING.md for the i686 toolchain."
        }
    }
    $target = & gcc.exe -dumpmachine
    if ($target -notmatch '^(i[3-6]86-.*mingw32|mingw32)$') {
        throw "Selected GCC target is $target. Use the 32-bit i686 package."
    }
    & "$PSScriptRoot/Build-VMs.ps1" -UsePath
    & make.exe "-j$Jobs" release MAKE=make COMPILE_PLATFORM=mingw32 COMPILE_ARCH=x86 ARCH=x86 CC=gcc BUILD_GAME_SO=0 BUILD_GAME_QVM=0
    if ($LASTEXITCODE) { throw 'Engine build failed.' }
    foreach ($name in 'ZEQ2-Ascendant.exe','ZEQ2Dedicated.exe') {
        Get-Item -LiteralPath "Build/Release-mingw32-x86/$name" | Select-Object FullName, Length
    }
} finally {
    $env:PATH = $oldPath
    Pop-Location
}
