param(
    [Parameter(Mandatory=$true)][string]$SourceDirectory,
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [Parameter(Mandatory=$true)][string]$MappedImage,
    [string]$GccRoot='D:\ReverseTools\20261015\Apps\WinLibs-GCC\mingw64\bin',
    [string]$Python='C:\Users\Administrator\AppData\Local\Programs\Python\Python314\python.exe'
)
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'PC-20260922EB3' -or
   (Get-CimInstance Win32_ComputerSystemProduct).UUID -ne '230B1CC6-5643-4F31-A083-61E9D5010F05') {
    throw 'Run only inside identity-verified EB3, never on the host.'
}
$source=[IO.Path]::GetFullPath($SourceDirectory)
$dest=[IO.Path]::GetFullPath($BuildDirectory)
$mapped=[IO.Path]::GetFullPath($MappedImage)
if(-not $dest.StartsWith('D:\',[StringComparison]::OrdinalIgnoreCase)) {throw 'Build output must be on D:.'}
if(Test-Path -LiteralPath $dest) {throw 'Choose a new build directory; existing evidence is preserved.'}
foreach($p in @($Python,"$GccRoot\g++.exe",$mapped,"$source\startup_flow.cpp","$source\contract.json")) {
    if(-not(Test-Path -LiteralPath $p)) {throw "Missing prerequisite: $p"}
}
New-Item -ItemType Directory -Path $dest | Out-Null
& "$GccRoot\g++.exe" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static `
    "$source\startup_flow.cpp" "$source\probe.cpp" -o "$dest\neptune_startup_flow_probe.exe"
if($LASTEXITCODE -ne 0) {throw 'Startup-flow build failed'}
& $Python "$source\verify_startup_flow.py" --source $source `
    --probe "$dest\neptune_startup_flow_probe.exe" --image $mapped --output "$dest\verification"
if($LASTEXITCODE -ne 0) {throw 'Startup-flow original-instruction differential failed'}
$result=Get-Content -Raw "$dest\verification\verification.json" | ConvertFrom-Json
if($result.status -ne 'PASS') {throw 'Verification report is not PASS'}
[pscustomobject]@{
    Status='PASS'; Scope='Startup independent logic only; protected edges unresolved';
    MatrixCases=$result.matrix_total; KnownVectors=$result.known_vector_checks;
    TotalComparisons=$result.total_native_cpp_comparisons; Mismatches=$result.mismatch_count;
    Guest=$env:COMPUTERNAME
} | ConvertTo-Json | Set-Content -LiteralPath "$dest\build-result.json" -Encoding utf8
Get-Content -Raw "$dest\build-result.json"
