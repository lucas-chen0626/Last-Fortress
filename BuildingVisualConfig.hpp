#pragma once
#include "Building.hpp"

namespace artConfig {
using B=BuildingType;
// Source pixels, except offset (tiles relative to footprint bottom center).
struct Body {
    B type;
    const char* folder;
    const char* prefix;
    double baseWidth;
    Vec2 anchor,offset;
    double barY;
    double depthOffset=0; // Tiles, independent of bitmap placement.
};
constexpr Body bodies[]={
    // Visible foundation spans ~465 pixels. Align its front lip with the footprint.
    {B::Base,"Last_Fortress_Base_3_Assets","base",465,{384,630},{0,-.82},120},
    {B::MachineGunTower,"Last_Fortress_MG_19_Assets","mg_turret",136,{128,209},{0,-.28},-39},
    {B::CannonTower,"Last_Fortress_Cannon_21_Assets(1)","cannon_turret",124,{128,209},{0,-.32},-30},
    {B::FlameTower,"Last_Fortress_Flame_20_Assets","flame_turret",136,{128,209},{0,-.28},4},
    {B::PiercingTower,"Last_Fortress_Rail_21_Assets(1)","rail_turret",136,{128,209},{0,-.30},-24},
    {B::ElectricTrap,"Last_Fortress_Electric_Trap_6_Assets(1)","electric_trap",112,{64,64},{0,-.5},0}
};
constexpr double damagedThreshold=.5, previewOpacity=.55, debrisSeconds=3;
constexpr double hitSeconds=.12, hitInterval=.05, hitOffset=43, sparkScale=1, trapSparkScale=.5;
constexpr Vec2 baseHitCenter{384,504};
constexpr double baseHitOffset=145,baseSparkScale=1.7;
constexpr Vec2 hitCenter{128,133}, sparkPivot{128,128};
constexpr double mgSeconds=.08, mgScale=.78, mgWidth=.42;
constexpr Vec2 mgPivot{128,128};
// N, NE, E, SE, S, SW, W, NW. MG has separate damaged barrel tips.
constexpr Vec2 mgTips[][2]={
    {{118,12},{137,12}}, {{173,34},{187,45}}, {{212,60},{212,77}}, {{189,101},{175,112}},
    {{118,120},{138,120}}, {{63,96},{78,106}}, {{43,61},{43,78}}, {{66,46},{81,34}},
    {{118,11},{137,11}}, {{178,31},{193,43}}, {{210,64},{210,83}}, {{184,109},{170,119}},
    {{118,118},{138,118}}, {{62,99},{77,110}}, {{44,64},{44,82}}, {{62,43},{77,32}}
};

constexpr Vec2 cannonTips[]={{126,16},{177,42},{205,88},{173,132},{128,150},{71,131},{55,86},{75,40}};
constexpr Vec2 cannonPivot{75,128}, explosionPivot{128,209};
constexpr double cannonScale=.73, cannonSeconds=.09, explosionSwitch=.10, explosionSeconds=.30, explosionWidth=216;

constexpr Vec2 flameTips[]={{128,48},{207,90},{236,106},{195,132},{128,149},{56,132},{25,106},{74,91}};
constexpr Vec2 flamePivot[]={{32,289},{32,282}}, flameFlashPivot{32,256};
constexpr double flameSeconds=.35, flameFrame=.08, flameFlashSeconds=.08, flameFlashScale=.32;
constexpr double streamLength=448, streamHeight=300, flameOpacity=.65;

constexpr Vec2 railTips[]={{128,11},{211,21},{248,105},{219,150},{128,151},{40,143},{30,105},{45,22}};
constexpr Vec2 ringPivot{101,124}, beamPivot{8,68}, railHitPivot{125,125};
constexpr double beamLength=1008, beamWidth=100, ringScale=.55, railHitSize=1.25; // hit canvas in tiles
constexpr double beamBright=.07, beamSeconds=.19, ringSeconds=.10;
constexpr Vec2 dischargePivot{256,256};
constexpr double dischargeDiameter=464, startSeconds=.08, peakSeconds=.10, decaySeconds=.14;
}
