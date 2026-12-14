param([Parameter(Mandatory=$true)][string]$CaseRoot,[Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB3' -or (Get-CimInstance Win32_ComputerSystemProduct).UUID -ne '230B1CC6-5643-4F31-A083-61E9D5010F05'){throw 'Execute only in verified EB3'}
$gcc='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe'
$python='C:\Users\Administrator\AppData\Local\Programs\Python\Python314\python.exe'
if(!(Test-Path -LiteralPath $gcc)){throw 'Existing compiler unavailable'}
New-Item -ItemType Directory -Path $BuildDirectory -ErrorAction Stop | Out-Null
$exe=Join-Path $BuildDirectory 'worker_clock_probe.exe'
& $gcc -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static (Join-Path $PSScriptRoot 'worker_clock.cpp') (Join-Path $PSScriptRoot 'probe.cpp') -o $exe
if($LASTEXITCODE -ne 0){throw 'Build failed'}
& $python (Join-Path $PSScriptRoot 'verify_clock.py') --case $CaseRoot --probe $exe --output (Join-Path $BuildDirectory 'verification')
if($LASTEXITCODE -ne 0){throw 'Verification failed'}
