[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build/local-checks'
$cmake = (Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $cmake) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $cmake = & $vswhere -latest -prerelease -products '*' -find 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe' |
            Select-Object -First 1
    }
}
if (-not $cmake) { throw 'Cannot find CMake. Install the Visual Studio C++ CMake tools or add CMake to PATH.' }
$ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
if (-not (Test-Path -LiteralPath $ctest)) { throw "Cannot find CTest next to $cmake" }

# Visual Studio selects the configuration at build time. Single-configuration
# generators need it in the cache instead.
& $cmake -S $root -B $build -DNEPTUNE_BUILD_CORE=OFF -DBUILD_TESTING=ON
if ($LASTEXITCODE) { throw 'Could not configure the standalone checks.' }
$cache = Join-Path $build 'CMakeCache.txt'
if (-not (Select-String -LiteralPath $cache -Pattern '^CMAKE_CONFIGURATION_TYPES:' -Quiet)) {
    & $cmake -S $root -B $build "-DCMAKE_BUILD_TYPE=$Configuration"
    if ($LASTEXITCODE) { throw 'Could not set the build configuration.' }
}
# Rebuild the isolated test targets even on toolchains that miss header changes.
& $cmake --build $build --config $Configuration --clean-first --parallel 4
if ($LASTEXITCODE) { throw 'Could not build the standalone checks.' }
& $ctest --test-dir $build -C $Configuration --output-on-failure --no-tests=error
if ($LASTEXITCODE) { throw 'Standalone checks failed.' }
