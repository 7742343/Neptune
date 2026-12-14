param([string]$Compiler='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin\g++.exe')
$ErrorActionPreference='Stop'
if(-not(Test-Path -LiteralPath $Compiler)){throw "Missing compiler: $Compiler"}
$out=Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$common=@('-std=c++17','-O2','-msse4.1','-ffp-contract=off','-Wall','-Wextra','-Wpedantic','-Werror','-static')
foreach($spec in @(
    @{Name='defaults_probe';Files=@('config_defaults.cpp','probe.cpp')},
    @{Name='tables_probe';Files=@('config_defaults.cpp','config_tables.cpp','tables_probe.cpp')},
    @{Name='file_probe';Files=@('config_file.cpp','file_probe.cpp')},
    @{Name='controller_probe';Files=@('config_defaults.cpp','config_tables.cpp','config_controller.cpp','controller_probe.cpp')},
    @{Name='storage_probe';Files=@('config_defaults.cpp','config_tables.cpp','config_file.cpp','config_storage.cpp','../startup_environment/startup_environment.cpp','storage_probe.cpp')},
    @{Name='storage_win32_probe';Files=@('config_defaults.cpp','config_tables.cpp','config_file.cpp','config_controller.cpp','config_storage.cpp','win32_storage.cpp','../startup_environment/startup_environment.cpp','storage_win32_probe.cpp')}
)) {
    $inputs=@($spec.Files | ForEach-Object {Join-Path $PSScriptRoot $_})
    & $Compiler @common @inputs '-ladvapi32' '-o' (Join-Path $out ($spec.Name+'.exe'))
    if($LASTEXITCODE -ne 0){throw "Compiler exit $LASTEXITCODE for $($spec.Name)"}
}
