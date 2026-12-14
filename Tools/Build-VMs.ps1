# Compile the three portable game modules with the in-tree LCC and assembler.
# Read the existing lists in Game/*/*.bat so the two entry points stay in sync.
param([switch]$UsePath)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$oldPath = $env:PATH
Push-Location -LiteralPath $root
try {
    if (-not $UsePath -and (Test-Path -LiteralPath 'Tools/MinGW-w64/bin/gcc.exe')) {
        $env:PATH = "$root\Tools\MinGW-w64\bin;$oldPath"
    } elseif (-not $UsePath -and (Test-Path -LiteralPath 'Tools/MinGW/bin/gcc.exe')) {
        $env:PATH = "$root\Tools\MinGW\bin;$root\Tools\MinGW\msys\1.0\bin;$oldPath"
    }
    $make = (Get-Command make.exe -CommandType Application).Source
    $options = @('COMPILE_PLATFORM=mingw32', 'COMPILE_ARCH=x86', 'ARCH=x86', 'CC=gcc',
                 'B=Build/VMTools', 'BUILD_GAME_SO=0', 'BUILD_GAME_QVM=0')
    & $make @options makedirs
    if ($LASTEXITCODE) { throw 'Unable to prepare the build directory.' }
    & $make @options 'Build/VMTools/tools/q3lcc.exe' 'Build/VMTools/tools/q3asm.exe'
    if ($LASTEXITCODE) { throw 'Unable to build the QVM tools.' }
    $bin = Join-Path $root 'Build/VMTools/tools'
    $out = Join-Path $root 'Build/ZEQ2/vm'
    New-Item -ItemType Directory -Path $out -Force | Out-Null
    foreach ($module in 'Game', 'CGame', 'UI') {
        $key = $module.ToLowerInvariant()
        $flags = @('-D_stdcall=', '-DQ3_VM', '-S', '-Wf-target=bytecode', '-Wf-g', '-I../../CGame', '-I../../Game', '-I../../UI')
        if ($module -eq 'CGame') { $flags += '-DCGAME' }
        $sources = Get-Content -LiteralPath "Game/$module/$key.bat" | ForEach-Object {
            if ($_ -match '^\s*%cc%\s+(\S+\.c)\s*$') { $Matches[1] }
            elseif ($_ -match '^\s*%cc%') { throw "Unrecognized compiler arguments in $key.bat" }
        }
        if (-not $sources) { throw "No sources listed for $module" }
        $intermediate = Join-Path $root "Game/$module/vm"
        New-Item -ItemType Directory -Path $intermediate -Force | Out-Null
        Push-Location -LiteralPath $intermediate
        try {
            foreach ($source in $sources) {
                $asm = [IO.Path]::GetFileNameWithoutExtension($source) + '.asm'
                & "$bin/q3lcc.exe" @flags -o $asm $source
                if ($LASTEXITCODE) { throw "Compilation failed for $source" }
            }
            & "$bin/q3asm.exe" -f "../$key"
            if ($LASTEXITCODE) { throw "Assembly failed for $module" }
            Get-FileHash -LiteralPath "$out/$key.qvm" -Algorithm SHA256
        } finally { Pop-Location }
    }
} finally {
    $env:PATH = $oldPath
    Pop-Location
}
