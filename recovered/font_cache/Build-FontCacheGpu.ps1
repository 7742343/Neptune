param([string]$Compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe')
$ErrorActionPreference='Stop'
if(-not(Test-Path -LiteralPath $Compiler)){throw "Missing compiler: $Compiler"}
$out=Join-Path $PSScriptRoot 'build';New-Item -ItemType Directory -Path $out -Force|Out-Null
$sources=@('font_cache.cpp','gpu_probe.cpp','..\font_raster\font_raster.cpp','..\font_metrics\font_metrics.cpp','..\font_tables\font_tables.cpp','..\resource_core\atlas_cpu.cpp','..\resource_core\atlas_d3d11.cpp','..\resource_core\d3d11_abi.cpp')|ForEach-Object {Join-Path $PSScriptRoot $_}
& $Compiler '-std=c++17' '-O2' '-msse4.1' '-ffp-contract=off' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-static' @sources '-ld3d11' '-o' (Join-Path $out 'font_cache_gpu_probe.exe')
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
