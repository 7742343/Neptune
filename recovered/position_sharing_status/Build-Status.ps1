param([Parameter(Mandatory)][string]$SourceRoot,[Parameter(Mandatory)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB2'){throw 'Identity-verified EB2 only'}
$compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe'
if(-not(Test-Path -LiteralPath $compiler)){throw 'Existing guest GCC missing'}
if(Test-Path -LiteralPath $BuildDirectory){throw 'Use a new bounded build directory'}
New-Item -ItemType Directory -Path $BuildDirectory | Out-Null
$common=@('-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-ffp-contract=off','-static')
$args1=$common+@('-shared',"$SourceRoot\position_sharing_status\position_sharing_status.cpp","$SourceRoot\position_sharing_status\probe.cpp","$SourceRoot\text_format\text_format.cpp",'-o',"$BuildDirectory\position_sharing_status_probe.dll")
$args2=$common+@("$SourceRoot\position_sharing_init\position_sharing_init.cpp","$SourceRoot\position_sharing_init\position_sharing_windows.cpp","$SourceRoot\position_sharing_init\probe.cpp",'-lntdll','-o',"$BuildDirectory\position_sharing_init_probe.exe")
@{compiler=$compiler;status=$args1;initialization=$args2} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$BuildDirectory\compile-command.json"
& $compiler @args1 2>&1 | Tee-Object -FilePath "$BuildDirectory\status-build.log"
if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
& $compiler @args2 2>&1 | Tee-Object -FilePath "$BuildDirectory\init-build.log"
if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
Write-Output 'BUILD PASS: status publisher and unchanged-layout initializer'
