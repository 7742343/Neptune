param([Parameter(Mandatory=$true)][string]$MappedImage,[Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB3'){throw 'Execute only in verified EB3'}
$gcc='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe'
$python='C:\Users\Administrator\AppData\Local\Programs\Python\Python314\python.exe'
if(!(Test-Path -LiteralPath $gcc)){throw 'Expected existing compiler unavailable'}
New-Item -ItemType Directory -Path $BuildDirectory -ErrorAction Stop | Out-Null
$exe=Join-Path $BuildDirectory 'process_lookup_probe.exe'
& $gcc -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static (Join-Path $PSScriptRoot 'process_lookup.cpp') (Join-Path $PSScriptRoot 'win32_process_lookup.cpp') (Join-Path $PSScriptRoot 'probe.cpp') -o $exe 2>&1 | Tee-Object -FilePath (Join-Path $BuildDirectory 'build.log')
if($LASTEXITCODE -ne 0){throw 'Compilation failed'}
& $python (Join-Path $PSScriptRoot 'verify_process_lookup.py') --mapped-image $MappedImage --probe $exe --output (Join-Path $BuildDirectory 'verification')
if($LASTEXITCODE -ne 0){throw 'Verification failed'}
& $exe --win32-smoke | Tee-Object -FilePath (Join-Path $BuildDirectory 'win32-smoke.json')
if($LASTEXITCODE -ne 0){throw 'Win32 snapshot self lookup failed'}
