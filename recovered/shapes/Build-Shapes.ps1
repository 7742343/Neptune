param([string]$Compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe')
$ErrorActionPreference='Stop'
if(-not(Test-Path -LiteralPath $Compiler)){throw "Missing compiler: $Compiler"}
$out=Join-Path $PSScriptRoot 'build';New-Item -ItemType Directory -Path $out -Force|Out-Null
$sources=@('shapes.cpp','probe.cpp','..\text_geometry\text_geometry.cpp','..\text_geometry\probe.cpp','..\font_cache\font_cache.cpp','..\font_cache\probe.cpp','..\font_raster\font_raster.cpp','..\font_metrics\font_metrics.cpp','..\font_tables\font_tables.cpp','..\resource_core\atlas_cpu.cpp')|ForEach-Object {Join-Path $PSScriptRoot $_}
& $Compiler '-std=c++17' '-O2' '-msse4.1' '-ffp-contract=off' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-shared' '-static' @sources '-o' (Join-Path $out 'shape_probe.dll')
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
