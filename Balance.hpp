#pragma once

enum class AttackShape { Single, Circle, Sector, Line };
struct DamageShape {
    AttackShape kind=AttackShape::Single;
    double radius=0, angleDegrees=0, length=0, width=0;
    static constexpr DamageShape circle(double r) { return {AttackShape::Circle,r}; }
    static constexpr DamageShape sector(double r,double degrees) { return {AttackShape::Sector,r,degrees}; }
    static constexpr DamageShape line(double length,double width) { return {AttackShape::Line,0,0,length,width}; }
};
struct Weapon {
    double damage,range,interval;
    DamageShape area{};
};
namespace combat {
// Edge-to-edge ranges in tiles. Preserve the same melee arrival tolerance.
constexpr double meleeFlowRange=.65, bossFlowRange=1.10;
constexpr double meleeRangeTolerance=.15;
constexpr double meleeAttackRange=meleeFlowRange+meleeRangeTolerance;
constexpr Weapon turret{18,6,.75};
// Acquisition starts at the footprint edge. The sector starts at the center.
constexpr int flameSide=2;
constexpr double sqrtTwo=1.4142135623730951;
constexpr double flameRange=4, flameRadius=flameRange+flameSide*sqrtTwo/2;
constexpr double baseCost=0,playerCost=12,turretCost=9,wallMultiplier=1,retargetInterval=.25;
}

struct UnitStats {
    const char* name;
    double radius, separation, speed, weight;
    int maxHP;
    double armor;
    int reward;
    Weapon weapon;
    double flowRange;
};
struct BuildingTemplate {
    int size;
    double maxHP;
    bool blocksMovement;
    bool canToggle;
    double armor=0;
    int reward=0;
    int buildPrice=1;
    Weapon weapon{};
    void validate() const;
};

namespace balance {
// UnitType order. Weapons: damage, actual range, interval (seconds), optional damage shape (default Single).
constexpr double small=.375, medium=.875, large=1.375;
constexpr int wanderRewardMultiplier=3;

// Slots 1..3. Range is edge-to-edge, shape lengths start at the Player center.
struct PlayerWeapon { const char* name; Weapon stats; };
constexpr double shotgunRange=3.5;
constexpr auto sniperPiercing=DamageShape::line(12,.75); // Optional, disabled by default.
inline constexpr PlayerWeapon playerWeapons[] = {
    {"Machine Gun",  { 9, 5, .20}},
    {"Sniper Rifle", {75,10,1.60}},
    {"Shotgun",      {42,shotgunRange,.95,DamageShape::sector(shotgunRange+small,60)}}
};
constexpr auto defaultWeapon=playerWeapons[0].stats;
constexpr double bossRange=combat::bossFlowRange+combat::meleeRangeTolerance;
// Name           radius  sep  speed weight HP armor reward   weapon                         flow range
inline constexpr UnitStats units[] = {
    {"baseunit1",   small,.375, 2.25,  1,   45, 0,  1, {12,combat::meleeAttackRange,.6}, combat::meleeFlowRange},
    {"baseunit2",  medium,   1, 2.25,  4,  150, 2,  2, {20,combat::meleeAttackRange,.8}, combat::meleeFlowRange},
    {"baseunit3",   large,   1,1.875,  9,  400, 4,  3, {34,combat::meleeAttackRange, 1}, combat::meleeFlowRange},
    {"Player",      small,.375, 2.25,  1,  100, 1,  0, defaultWeapon,                      defaultWeapon.range},
    {"Normal Zombie",small,.375,1.50,  1,   50, 0,  1, { 8,combat::meleeAttackRange, 1}, combat::meleeFlowRange},
    {"Fast Zombie", small,.375, 3.25,  1,   40, 0,  2, {10,combat::meleeAttackRange,.8}, combat::meleeFlowRange},
    {"Heavy Zombie",medium,  1, 1.25,  4,  250, 3,  4, {28,combat::meleeAttackRange, 1}, combat::meleeFlowRange},
    {"Boss Zombie", large,1.375,1.00,  9, 1000, 5, 10, {50,bossRange,1.25},              combat::bossFlowRange}
};

static_assert([] {
    for(const auto& u:units)
        if(u.radius!=small && u.radius!=medium && u.radius!=large) return false;
    return true;
}(), "Choose a supported navigation radius for each unit");

// BuildingType order: size, HP, blocks, toggle, armor, reward, build price, optional weapon.
inline constexpr BuildingTemplate buildings[] = {
    {1, 100, true,  false, 0, 0, 1}, // StoneWall
    {2, 200, true,  false, 0, 5, 1}, // Test 2x2
    {3, 300, true,  false, 0, 5, 1}, // Test 3x3
    {4, 400, true,  false, 0, 5, 1}, // Test 4x4
    {1, 100, true,  true,  0, 0, 1}, // StoneGate
    {1, 100, false, false, 0, 0, 1, {20,0,1.0,DamageShape::circle(1.5)}}, // Electric Trap (no acquisition range)
    {4, 450, true,  false, 3, 0, 1}, // Base
    {2, 180, true,  false, 0, 5, 1, combat::turret}, // Test Turret
    {2, 180, true,  false, 1, 0, 1, {8,6,.25}}, // Machine Gun Tower
    {2, 220, true,  false, 2, 0, 1, {45,8,1.5,DamageShape::circle(1.7)}}, // Cannon Tower
    {combat::flameSide, 200, true, false, 1, 0, 1,
        {14,combat::flameRange,.40,DamageShape::sector(combat::flameRadius,60)}}, // Flame Tower
    {2, 200, true,  false, 1, 0, 1, {25,7,.90,DamageShape::line(9,.75)}}, // Piercing Tower
    {1, 100, true,  false, 0, 0, 1}, // WoodWall
    {1, 100, true,  true,  0, 0, 1}, // WoodGate
};
}