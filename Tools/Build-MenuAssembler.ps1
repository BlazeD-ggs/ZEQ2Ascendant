$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$previous=$env:PATH
try{
 $cc=Join-Path $project 'Tools/MinGW/bin/gcc.exe';$env:PATH=(Split-Path $cc)+';'+$env:PATH
 & $cc '-O2' '-DWIN32' (Join-Path $project 'Engine/tools/asm/q3asm.c') (Join-Path $project 'Engine/tools/asm/cmdlib.c') '-lm' '-o' (Join-Path $project 'Tools/Compiler/q3asm-ascendant.exe')
 if($LASTEXITCODE -ne 0){throw 'Assembler build failed'}
}finally{$env:PATH=$previous}
