@echo off
setlocal
if not "%~2"=="" goto usage
set "optimization=/O2"
set "logic=logic-tests.exe"
if /i "%~1"=="debug" (
    set "optimization=/Od"
) else if /i "%~1"=="asan" (
    set "optimization=/O1 /Zi /fsanitize=address"
    set "logic=logic-asan.exe"
) else if not "%~1"=="" goto usage
echo MSVC optimization: %optimization%
cd /d "%~dp0"
if not exist build mkdir build
set "sdk=%cd%\build\sdk\build\native"
if not exist "%sdk%\v143\x64\lib\allegro_primitives.lib" (
    if not exist build\allegro-sdk.zip (
        curl.exe -fLsS -o build\sdk-download.tmp https://api.nuget.org/v3-flatcontainer/allegro/5.2.11.3/allegro.5.2.11.3.nupkg || exit /b 1
        move /y build\sdk-download.tmp build\allegro-sdk.zip >nul || exit /b 1
    )
    if not exist build\sdk mkdir build\sdk
    tar -xf build\allegro-sdk.zip -C build\sdk build/native/include build/native/v143/x64 || exit /b 1
)
set "finder=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
"%finder%" -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > build\vsdir.txt
set "vsdir="
set /p vsdir=<build\vsdir.txt
if not defined vsdir (
    echo Visual Studio 2022 C++ x64 tools required.
    exit /b 1
)
call "%vsdir%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
pushd build
set "flags=/nologo /std:c++17 /EHsc /utf-8 /W4 /MD %optimization%"
cl %flags% ..\Survival.cpp ..\Spawner.cpp ..\Combat.cpp ..\FlowField.cpp ..\Units.cpp ..\BuildingManager.cpp ..\Building.cpp ..\Map.cpp ..\Camera.cpp ..\EconomyTests.cpp ..\SurvivalTests.cpp ..\SpawnerTests.cpp ..\CombatTests.cpp ..\FlowTests.cpp ..\RadixHeapTests.cpp ..\UnitTests.cpp ..\tests.cpp /Fe:%logic% || exit /b 1
%logic% || (
    echo Regression tests failed. LastFortress.exe was NOT updated.
    exit /b 1
)
if /i "%~1"=="asan" (
    popd
    exit /b 0
)
cl %flags% /external:I"%sdk%\include" /external:W0 ..\Survival.cpp ..\Spawner.cpp ..\Combat.cpp ..\FlowField.cpp ..\Units.cpp ..\BuildingManager.cpp ..\Building.cpp ..\Map.cpp ..\Camera.cpp ..\Game.cpp ..\BuildingVisual.cpp ..\FieldVisual.cpp ..\main.cpp /Fe:LastFortress.exe /link /LIBPATH:"%sdk%\v143\x64\lib" allegro.lib allegro_primitives.lib allegro_font.lib allegro_image.lib allegro_audio.lib allegro_acodec.lib user32.lib || exit /b 1
copy /y "%sdk%\v143\x64\bin\*.dll" . >nul || exit /b 1
for %%d in ("Last_Fortress_Base_3_Assets" "armed_character_sprites\idle" "armed_character_sprites\walk" "armed_character_sprites\attack" "armed_character_sprites\hurt" "armed_character_sprites\death" "Last_Fortress_MG_19_Assets" "Last_Fortress_Cannon_21_Assets(1)" "Last_Fortress_Flame_20_Assets" "Last_Fortress_Rail_21_Assets(1)" "Last_Fortress_Electric_Trap_6_Assets(1)" "Last_Fortress_Stone_Wall_5_Assets_v4" "Last_Fortress_Wood_Wall_5_Assets_v4" "GatePanels" "Last_Fortress_Zombie_A_25_Assets" "Last_Fortress_Zombie_B_25_Assets" "Last_Fortress_Zombie_C_25_Assets" "Last_Fortress_Zombie_D_35_Assets\sprites" "Last_Fortress_Zombie_D_35_Assets\effects") do (
    if not exist "assets\%%~d" mkdir "assets\%%~d" || exit /b 1
    copy /y "..\assets\%%~d\*.png" "assets\%%~d\" >nul || echo Warning: textures unavailable for %%~d
)
rem Card PNG animations (both extracted folder layouts are accepted).
for %%d in (01_beam 02_multishot 03_pierce 04_explosion 05_ricochet 06_ring 07_wave 08_burn) do (
    if not exist "assets\LastFortress_CardEffects\animations\%%d" mkdir "assets\LastFortress_CardEffects\animations\%%d" || exit /b 1
    if exist "..\assets\LastFortress_CardEffects\animations\%%d\frame_01.png" (
        copy /y "..\assets\LastFortress_CardEffects\animations\%%d\*.png" "assets\LastFortress_CardEffects\animations\%%d\" >nul || exit /b 1
    ) else if exist "..\assets\animations\%%d\frame_01.png" (
        copy /y "..\assets\animations\%%d\*.png" "assets\LastFortress_CardEffects\animations\%%d\" >nul || exit /b 1
    ) else (
        echo Warning: Card animation %%d unavailable, using fallback.
    )
)
rem New eight-frame arc wave animation (works even without the old wave PNGs).
if exist "..\assets\LastFortress_CardEffects\animations\07_wave\arc_00.png" (
    copy /y "..\assets\LastFortress_CardEffects\animations\07_wave\arc_*.png" "assets\LastFortress_CardEffects\animations\07_wave\" >nul || echo Warning: wave arc copy failed.
) else if exist "..\assets\animations\07_wave\arc_00.png" (
    copy /y "..\assets\animations\07_wave\arc_*.png" "assets\LastFortress_CardEffects\animations\07_wave\" >nul || echo Warning: wave arc copy failed.
)
rem HUD animation frames (optional; fallback remains available).
for %%d in (HordeWarning HeroHealth) do (
    if not exist "assets\HUD\%%d" mkdir "assets\HUD\%%d" || exit /b 1
    copy /y "..\assets\HUD\%%d\*.png" "assets\HUD\%%d\" >nul || echo Warning: HUD animation %%d unavailable, using fallback.
)
rem Menu pictures and audio files (optional runtime fallback).
for %%d in ("Menu" "Audio\SFX" "Audio\BGM" "Mountains") do (
    if not exist "assets\%%~d" mkdir "assets\%%~d" || exit /b 1
    if exist "..\assets\%%~d\*.*" copy /y "..\assets\%%~d\*.*" "assets\%%~d\" >nul || echo Warning: media copy failed for %%~d
)
popd
exit /b 0

:usage
echo Usage: build.cmd [debug or asan]
exit /b 2
