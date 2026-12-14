[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$ToolchainBin,
    [Parameter(Mandatory=$true)][string]$OriginalRuntime,
    [string]$BuildDirectory=(Join-Path $PSScriptRoot 'build-local'),
    [string]$InstallDirectory=(Join-Path $PSScriptRoot 'dist-local'),
    [ValidateRange(1,32)][int]$Jobs=3
)
$ErrorActionPreference='Stop'
if($PSVersionTable.PSVersion.Major -lt 7){throw 'Run with C:\Program Files\PowerShell\7\pwsh.exe'}
$bin=(Resolve-Path -LiteralPath $ToolchainBin).ProviderPath
$runtime=(Resolve-Path -LiteralPath $OriginalRuntime).ProviderPath
# CMake serializes RC compiler paths into CMakeRCCompiler.cmake. Native
# backslashes there become escape sequences (for example \R).
$cmakeBin=$bin.Replace('\','/')
$cmakeRuntime=$runtime.Replace('\','/')
foreach($name in @('cmake.exe','gcc.exe','c++.exe','windres.exe','mingw32-make.exe')){
    if(-not (Test-Path -LiteralPath (Join-Path $bin $name) -PathType Leaf)){throw "Missing installed tool: $bin\$name"}
}
if(Test-Path -LiteralPath $InstallDirectory){throw 'Use a new install directory; existing files are not overwritten'}
$previousPath=$env:Path
try{
    $env:Path="$bin;$previousPath"
    & "$bin\cmake.exe" -S $PSScriptRoot -B $BuildDirectory -G 'MinGW Makefiles' `
        "-DCMAKE_C_COMPILER:FILEPATH=$cmakeBin/gcc.exe" "-DCMAKE_CXX_COMPILER:FILEPATH=$cmakeBin/c++.exe" `
        "-DCMAKE_RC_COMPILER:FILEPATH=$cmakeBin/windres.exe" "-DCMAKE_MAKE_PROGRAM:FILEPATH=$cmakeBin/mingw32-make.exe" `
        "-DNEPTUNE_ORIGINAL_RUNTIME_DIR:PATH=$cmakeRuntime"
    if($LASTEXITCODE){throw "CMake configuration failed: $LASTEXITCODE"}
    & "$bin\cmake.exe" --build $BuildDirectory --target neptune_local_application -j $Jobs
    if($LASTEXITCODE){throw "Application build failed: $LASTEXITCODE"}
    & "$bin\cmake.exe" --install $BuildDirectory --prefix $InstallDirectory
    if($LASTEXITCODE){throw "Application installation failed: $LASTEXITCODE"}
    Write-Output "Built and installed: $InstallDirectory\Neptune1111D.exe"
    Write-Output 'Build success does not establish complete runtime equivalence.'
}finally{
    $env:Path=$previousPath
}
