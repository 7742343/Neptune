param([Parameter(Mandatory)][string]$SourceRoot,[Parameter(Mandatory)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB2'){throw 'Identity-verified EB2 only'}
$bin='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin'
foreach($name in @('cmake.exe','mingw32-make.exe','g++.exe')){if(-not(Test-Path -LiteralPath "$bin\$name")){throw "Existing guest tool missing: $name"}}
if(Test-Path -LiteralPath $BuildDirectory){throw 'Use a new bounded build directory'}
New-Item -ItemType Directory -Path $BuildDirectory | Out-Null
$env:PATH="$bin;$env:PATH"
$configure=@('-S',"$SourceRoot\position_sharing_reset",'-B',$BuildDirectory,'-G','MinGW Makefiles',"-DCMAKE_CXX_COMPILER=$bin\g++.exe","-DCMAKE_MAKE_PROGRAM=$bin\mingw32-make.exe",'-DCMAKE_BUILD_TYPE=Release','-DCMAKE_EXE_LINKER_FLAGS=-static')
$build=@('--build',$BuildDirectory,'--target','neptune_position_sharing_reset','position_sharing_reset_probe','neptune_position_sharing_probe','--parallel','2')
@{cmake="$bin\cmake.exe";configure=$configure;build=$build} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$BuildDirectory\cmake-command.json"
& "$bin\cmake.exe" @configure 2>&1 | Tee-Object -FilePath "$BuildDirectory\configure.log"
if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
& "$bin\cmake.exe" @build 2>&1 | Tee-Object -FilePath "$BuildDirectory\build.log"
if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
Write-Output 'BUILD PASS: local reset and original-layout initialization'
