param([string]$Compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe')
$ErrorActionPreference='Stop'
if(-not(Test-Path -LiteralPath $Compiler)){throw "Missing compiler: $Compiler"}
$out=Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Path $out -Force | Out-Null
& $Compiler '-std=c++17' '-O2' '-ffp-contract=off' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-static' (Join-Path $PSScriptRoot 'font_tables.cpp') (Join-Path $PSScriptRoot 'probe.cpp') '-o' (Join-Path $out 'font_tables_probe.exe')
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
