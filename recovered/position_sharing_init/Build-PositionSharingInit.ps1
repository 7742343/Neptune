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
foreach($p in @($Python,"$GccRoot\g++.exe","$GccRoot\objdump.exe",$mapped,"$source\position_sharing_init.cpp","$source\contract.json")) {
    if(-not(Test-Path -LiteralPath $p)) {throw "Missing prerequisite: $p"}
}
New-Item -ItemType Directory -Path $dest | Out-Null
try {
    & "$GccRoot\g++.exe" --version | Set-Content "$dest\compiler-version.txt" -Encoding utf8
    $compileArgs=@('-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-static',
        "$source\position_sharing_init.cpp","$source\position_sharing_windows.cpp","$source\probe.cpp",
        '-lntdll','-o',"$dest\neptune_position_sharing_probe.exe")
    [ordered]@{program="$GccRoot\g++.exe";arguments=$compileArgs} | ConvertTo-Json -Depth 4 |
        Set-Content "$dest\compile-command.json" -Encoding utf8
    & "$GccRoot\g++.exe" @compileArgs 2>&1 | Tee-Object -FilePath "$dest\compiler-output.txt"
    if($LASTEXITCODE -ne 0) {throw 'Position-sharing initialization build failed'}
    & $Python "$source\verify_position_sharing.py" --source $source `
        --probe "$dest\neptune_position_sharing_probe.exe" --image $mapped `
        --objdump "$GccRoot\objdump.exe" --output "$dest\verification" 2>&1 |
        Tee-Object -FilePath "$dest\verification-output.txt"
    if($LASTEXITCODE -ne 0) {throw 'Position-sharing original-instruction differential failed'}
    $result=Get-Content -Raw "$dest\verification\verification.json" | ConvertFrom-Json
    if($result.status -ne 'PASS') {throw 'Verification report is not PASS'}
    [ordered]@{
        Status='PASS';Scope='Complete RVA 0x1E18C native initializer only; not whole application';
        MatrixCases=$result.matrix_cases;StateComparisons=$result.state_snapshot_comparisons;
        ApiComparisons=$result.api_event_comparisons;Mismatches=$result.mismatch_count;
        WindowsSmokeChecks=$result.windows_smoke_checks;Guest=$env:COMPUTERNAME
    } | ConvertTo-Json | Set-Content -LiteralPath "$dest\build-result.json" -Encoding utf8
    Get-Content -Raw "$dest\build-result.json"
} catch {
    [ordered]@{Status='FAIL';Error=$_.ToString();Guest=$env:COMPUTERNAME} | ConvertTo-Json |
        Set-Content -LiteralPath "$dest\build-result.json" -Encoding utf8
    throw
}
