@echo off
setlocal
cd /d "%~dp0.."
set /p vsdir=<build\vsdir.txt
call "%vsdir%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
if not exist build\combat-bench mkdir build\combat-bench
pushd build\combat-bench
cl /nologo /std:c++17 /O2 /utf-8 /W4 /EHsc /MD /I..\.. ..\..\bench\CombatLoad.cpp ..\..\Combat.cpp ..\..\FlowField.cpp ..\..\Units.cpp ..\..\BuildingManager.cpp ..\..\Building.cpp ..\..\Map.cpp /Fe:load.exe || exit /b 1
load.exe
exit /b %errorlevel%
