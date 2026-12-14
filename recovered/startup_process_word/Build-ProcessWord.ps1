param([Parameter(Mandatory=$true)][string]$OriginalCase,
      [Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB3' -or
   (Get-CimInstance Win32_ComputerSystemProduct).UUID -ne '230B1CC6-5643-4F31-A083-61E9D5010F05') {throw 'Verified EB3 only'}
if(Test-Path -LiteralPath $BuildDirectory){throw 'Choose a new build directory'}
if(-not [IO.Path]::GetFullPath($BuildDirectory).StartsWith('D:\',[StringComparison]::OrdinalIgnoreCase)){throw 'Output must be on D:'}
$gcc='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe'
$python='C:\Users\Administrator\AppData\Local\Programs\Python\Python314\python.exe'
New-Item -ItemType Directory -Path $BuildDirectory | Out-Null
$exe=Join-Path $BuildDirectory 'process_word_probe.exe'
& $gcc -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static "$PSScriptRoot\process_word.cpp" "$PSScriptRoot\probe.cpp" -o $exe
if($LASTEXITCODE -ne 0){throw 'Build failed'}
& $python "$PSScriptRoot\verify.py" $OriginalCase $exe "$BuildDirectory\verification"
if($LASTEXITCODE -ne 0){throw 'Original-instruction comparison failed'}
