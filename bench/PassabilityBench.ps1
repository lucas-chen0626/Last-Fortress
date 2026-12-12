param([string]$Source = '.', [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label = 'current')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$src = (Resolve-Path $Source).Path
$out = Join-Path $root "build/local134/run-$Label"
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item "$src/*.hpp","$src/*.cpp","$PSScriptRoot/PassabilityBench.cpp" $out
# Test-only access to the real tick. Instrument the entire refresh call in both builds.
$header = Get-Content "$out/Game.hpp" -Raw -Encoding UTF8
$header.Replace('private:', 'public:') | Set-Content "$out/Game.hpp" -Encoding UTF8
$timer = @'
#include <chrono>
extern double benchNavMs;
struct BenchNavTimer {
    std::chrono::steady_clock::time_point start=std::chrono::steady_clock::now();
    ~BenchNavTimer() {benchNavMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();}
};
'@
$units = Get-Content "$out/Units.cpp" -Raw -Encoding UTF8
$needle = 'void Units::refreshNavigation() {'
$combat = ''
if (Test-Path "$src/Combat.cpp") {
    $combat = 'Combat.cpp'
    $needle = 'void Units::refreshNavigation(const std::vector<CombatBody>& scene) {'
}
if (!$units.Contains($needle)) {throw 'Navigation timing hook missing'}
($timer + [Environment]::NewLine + $units.Replace($needle, "$needle BenchNavTimer timer;")) | Set-Content "$out/Units.cpp" -Encoding UTF8
$sdk = Join-Path $root 'build/sdk/build/native'
$vs = Get-Content "$root/build/vsdir.txt" -First 1
$compile = @"
@echo off
call "$vs\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
cl /nologo /O2 /std:c++17 /utf-8 /EHsc /W4 /MD /external:I"$sdk\include" /external:W0 PassabilityBench.cpp Game.cpp Units.cpp $combat FlowField.cpp Map.cpp BuildingManager.cpp Building.cpp Camera.cpp /Fe:bench.exe /link /LIBPATH:"$sdk\v143\x64\lib" allegro.lib allegro_primitives.lib allegro_font.lib user32.lib || exit /b 1
for %%a in (allegro allegro_primitives allegro_font) do copy /y "$sdk\v143\x64\bin\%%a-5.2.dll" . >nul || exit /b 1
bench.exe > samples.csv
exit /b %errorlevel%
"@
Push-Location $out
try {
    $compile | Set-Content compile.cmd -Encoding ASCII
    & .\compile.cmd
    if ($LASTEXITCODE) {throw "Benchmark failed ($LASTEXITCODE)"}
} finally {Pop-Location}
