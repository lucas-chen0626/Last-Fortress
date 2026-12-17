param([int[]]$Cases=(0..7))
$ErrorActionPreference="Stop"
Push-Location (Join-Path $PSScriptRoot "../build")
try {
    $src=Get-Content -Raw -Encoding utf8 ../Game.cpp
    $src=$src.Replace('#include "Game.hpp"','#include "../Game.hpp"').Replace('#include "GameKeyboard.hpp"','#include "../GameKeyboard.hpp"')
    $body=Get-Content -Raw -Encoding utf8 ../bench/BatchBench.inc
    $src=$src.Substring(0,$src.IndexOf("void Game::run()"))+$body+$src.Substring($src.IndexOf("void Game::syncViewport"))
    $src=$src.Replace('    auto finished=spawnJobs.update(1.0/config::hz);','    double jobStart=al_get_time(); auto finished=spawnJobs.update(1.0/config::hz); jobMs=1000*(al_get_time()-jobStart);')
    $src=$src.Replace('    al_flip_display();','    if(!snapshot.empty()) al_save_bitmap(snapshot.c_str(),al_get_backbuffer(display.get())); al_flip_display();')
    $src=$src.Replace('#include "../Game.hpp"','#include "BatchGame.hpp"')
    $header=(Get-Content -Raw -Encoding utf8 ../Game.hpp).Replace('Spawner spawner{map,units};','Spawner spawner{map,units,19};')
    [IO.File]::WriteAllText((Join-Path $PWD "BatchGame.hpp"),$header)
    [IO.File]::WriteAllText((Join-Path $PWD "BatchBench.cpp"),$src)
    $vs=Get-Content -First 1 vsdir.txt
    $build=@"
@echo off
call "$vs\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
cl /nologo /std:c++17 /O2 /utf-8 /EHsc /MD /I.. /Isdk\build\native\include BatchBench.cpp Units.obj Survival.obj Spawner.obj Combat.obj Camera.obj Map.obj Building.obj BuildingManager.obj FieldVisual.obj BuildingVisual.obj main.obj FlowField.obj /Fe:BatchBench.exe /link /LIBPATH:sdk\build\native\v143\x64\lib allegro.lib allegro_primitives.lib allegro_font.lib allegro_image.lib user32.lib
"@
    [IO.File]::WriteAllText((Join-Path $PWD "compile-batch.cmd"),$build)
    .\compile-batch.cmd
    if($LASTEXITCODE){throw "Build failed"}
    "case,actual,done_s,first_ms,max_later_ms,max_live_tick_ms,max_tick_ms,fps,peak_north,north12,past12,near32,fields,builds,damage" | Set-Content -Encoding ascii batch.csv
    "case,tick,total,spawn_ms,north,fields,pending" | Set-Content -Encoding ascii batch-events.csv
    foreach($i in $Cases) {
        $env:SPAWN_CASE=$i
        .\BatchBench.exe
        if($LASTEXITCODE){throw "Case $i failed"}
    }
} finally {
    Remove-Item Env:SPAWN_CASE -ErrorAction SilentlyContinue
    Pop-Location
}
