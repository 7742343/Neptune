param(
    [Parameter(Mandatory=$true)][string]$SourceDirectory,
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [Parameter(Mandatory=$true)][string]$OriginalEvidenceDirectory,
    [string]$GccRoot='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin',
    [string]$Python='C:\Users\Administrator\AppData\Local\Programs\Python\Python314\python.exe'
)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB3' -or
   (Get-CimInstance Win32_ComputerSystemProduct).UUID -ne '230B1CC6-5643-4F31-A083-61E9D5010F05') {
    throw 'Run only inside identity-verified EB3.'
}
$src=[IO.Path]::GetFullPath($SourceDirectory)
$dest=[IO.Path]::GetFullPath($BuildDirectory)
if(-not $dest.StartsWith('D:\',[StringComparison]::OrdinalIgnoreCase)){throw 'Build output must be on D:.'}
if(Test-Path -LiteralPath $dest){throw 'Choose a new directory; previous evidence is preserved.'}
foreach($p in @($Python,"$GccRoot\g++.exe","$src\startup_environment.cpp","$src\verify_environment.py")) {
    if(-not(Test-Path -LiteralPath $p)){throw "Missing prerequisite: $p"}
}
New-Item -ItemType Directory -Path $dest | Out-Null
& "$GccRoot\g++.exe" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static `
    "$src\startup_environment.cpp" "$src\win32_environment.cpp" "$src\probe.cpp" -ladvapi32 `
    -o "$dest\neptune_environment_probe.exe" 2>&1 | Tee-Object -FilePath "$dest\build.log"
if($LASTEXITCODE -ne 0){throw 'Environment module build failed'}
& $Python "$src\verify_environment.py" $src "$dest\neptune_environment_probe.exe" `
    $OriginalEvidenceDirectory "$dest\verification"
if($LASTEXITCODE -ne 0){throw 'Protected-code evidence comparison failed'}
