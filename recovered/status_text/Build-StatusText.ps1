param([Parameter(Mandatory)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB2'){throw 'Run only in verified EB2'}
if((Get-CimInstance Win32_ComputerSystemProduct).UUID -ne 'F354E9DB-7FDA-4CB3-90D7-9387EC9E9F4B'){throw 'Wrong VM identity'}
if(Test-Path -LiteralPath $OutputDirectory){throw 'Preserve existing build output'}
New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
$compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe'
& $compiler -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static "$PSScriptRoot\status_text.cpp" "$PSScriptRoot\probe.cpp" -o "$OutputDirectory\status_text_probe.exe"
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
