param([string]$Compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe')
$ErrorActionPreference='Stop'
if(-not(Test-Path -LiteralPath $Compiler)){throw "Missing compiler: $Compiler"}
$out=Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$flags=@('-std=c++17','-O2','-ffp-contract=off','-Wall','-Wextra','-Wpedantic','-Werror','-static')
& $Compiler @flags (Join-Path $PSScriptRoot 'notifications.cpp') (Join-Path $PSScriptRoot 'notifications_win32.cpp') (Join-Path $PSScriptRoot '..\text_format\text_format.cpp') (Join-Path $PSScriptRoot 'probe.cpp') '-o' (Join-Path $out 'notifications_probe.exe')
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
& $Compiler @flags '-msse4.1' (Join-Path $PSScriptRoot 'notifications.cpp') (Join-Path $PSScriptRoot 'notifications_win32.cpp') (Join-Path $PSScriptRoot '..\text_format\text_format.cpp') (Join-Path $PSScriptRoot '..\config_defaults\config_defaults.cpp') (Join-Path $PSScriptRoot '..\config_defaults\config_tables.cpp') (Join-Path $PSScriptRoot '..\config_defaults\config_file.cpp') (Join-Path $PSScriptRoot '..\config_defaults\config_controller.cpp') (Join-Path $PSScriptRoot '..\config_defaults\config_storage.cpp') (Join-Path $PSScriptRoot '..\config_defaults\win32_storage.cpp') (Join-Path $PSScriptRoot '..\startup_environment\startup_environment.cpp') (Join-Path $PSScriptRoot 'config_integration_probe.cpp') '-ladvapi32' '-o' (Join-Path $out 'config_notifications_probe.exe')
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
& $Compiler @flags (Join-Path $PSScriptRoot '..\draw_commands\formatted_text.cpp') (Join-Path $PSScriptRoot '..\text_format\text_format.cpp') (Join-Path $PSScriptRoot '..\draw_commands\formatted_probe.cpp') '-o' (Join-Path $out 'formatted_probe.exe')
if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE"}
