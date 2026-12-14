param([string]$Compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe')
$ErrorActionPreference='Stop'
if(-not(Test-Path -LiteralPath $Compiler)){throw "Missing compiler: $Compiler"}
$out=Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Path $out -Force|Out-Null
& $Compiler '-std=c++17' '-O2' '-msse4.1' '-ffp-contract=off' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-shared' '-static' (Join-Path $PSScriptRoot 'font_raster.cpp') (Join-Path $PSScriptRoot '..\font_metrics\font_metrics.cpp') (Join-Path $PSScriptRoot '..\font_tables\font_tables.cpp') (Join-Path $PSScriptRoot 'probe.cpp') '-o' (Join-Path $out 'font_raster_probe.dll')
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
