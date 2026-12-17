param([int[]]$Cases=(0..7))
$ErrorActionPreference="Stop"
Push-Location (Join-Path $PSScriptRoot "../build")
try {
    $src=Get-Content -Raw -Encoding utf8 ../Game.cpp
    $src=$src.Replace('#include "Game.hpp"','#include "../Game.hpp"').Replace('#include "GameKeyboard.hpp"','#include "../GameKeyboard.hpp"')
    $body=Get-Content -Raw -Encoding utf8 ../bench/SpawnBench.inc
    $src=$src.Substring(0,$src.IndexOf("void Game::run()"))+$body+$src.Substring($src.IndexOf("void Game::syncViewport"))
    [IO.File]::WriteAllText((Join-Path $PWD "SpawnBench.cpp"),$src)
    $vs=Get-Content -First 1 vsdir.txt
    $build=@"
@echo off
call "$vs\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
cl /nologo /std:c++17 /O2 /utf-8 /EHsc /MD /I.. /Isdk\build\native\include SpawnBench.cpp Units.obj Survival.obj Spawner.obj Combat.obj Camera.obj Map.obj Building.obj BuildingManager.obj FieldVisual.obj BuildingVisual.obj main.obj FlowField.obj /Fe:SpawnBench.exe /link /LIBPATH:sdk\build\native\v143\x64\lib allegro.lib allegro_primitives.lib allegro_font.lib allegro_image.lib user32.lib
"@
    [IO.File]::WriteAllText((Join-Path $PWD "compile-spawn.cmd"),$build)
    .\compile-spawn.cmd
    if($LASTEXITCODE){throw "Build failed"}
    "case,phase,requested,spawned,spawn_ms,distribution,ticks,mean_ms,p95_ms,max_ms,fps,tps,orders,engaged,near7,damage,passed,width,height" | Set-Content -Encoding ascii spawn-results.csv
    foreach($i in $Cases) {
        $env:SPAWN_CASE=$i
        .\SpawnBench.exe
        if($LASTEXITCODE){throw "Case $i failed"}
    }
} finally {
    Remove-Item Env:SPAWN_CASE -ErrorAction SilentlyContinue
    Pop-Location
}
