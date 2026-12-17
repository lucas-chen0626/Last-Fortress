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
// [平衡] 近戰射程｜流場終點距離（格）。實際射程另加 meleeRangeTolerance，Boss 也套用。
constexpr double meleeFlowRange=.65, bossFlowRange=1.10;
constexpr double meleeRangeTolerance=.15;
constexpr double meleeAttackRange=meleeFlowRange+meleeRangeTolerance;
// [平衡] 測試塔｜只影響舊 Turret。正式機槍塔請改下方 buildings 表。
constexpr Weapon turret{18,6,.75};
// Acquisition starts at the footprint edge. The sector starts at the center.
// [平衡] 火焰塔｜flameSide 是占地邊長，flameRange 是索敵距離（格）。扇形半徑從塔中心換算。
constexpr int flameSide=2;
constexpr double sqrtTwo=1.4142135623730951;
constexpr double flameRange=4, flameRadius=flameRange+flameSide*sqrtTwo/2;
// [平衡] 攻城｜Base、Player、塔的目標附加成本越低越優先，負值排除。retargetInterval 為移動目標重取樣間隔（秒）。
// wallMultiplier 乘在穿過可破壞敵方建築的路段上。越低越傾向破牆，1 與空地等價，越高越傾向繞路。
constexpr double baseCost=0,playerCost=12,turretCost=9,wallMultiplier=.9,retargetInterval=.25;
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
// [平衡] 體型｜三種碰撞半徑（格）同時決定導航層與生成占位，調整會影響所有共用體型。
constexpr double small=.375, medium=.875, large=1.375;
// [平衡] 擊殺收入｜遊蕩版的獎勵倍數。各體型基礎金額請改下方 units 的 reward。
constexpr int wanderRewardMultiplier=3;
// [平衡] 金錢｜正式局起始金額（元）、主動拆除退款率（%）。按實付金額計算，無條件捨去。
constexpr int startingMoney=1600, refundPercent=50;
static_assert(startingMoney>=0 && refundPercent>=0 && refundPercent<=100);

// Slots 1..3. Range is edge-to-edge, shape lengths start at the Player center.
struct PlayerWeapon { const char* name; Weapon stats; };
// [平衡] 玩家武器｜下表依序為傷害、射程（格）、間隔（秒）、形狀。shotgunRange 控制散彈射程。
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
// [平衡] 單位｜名稱、碰撞半徑、分離半徑、移速（格／秒）、推擠權重、HP、護甲、擊殺獎勵（元）、武器、流場射程。
inline constexpr UnitStats units[] = {
    {"baseunit1",   small,.375, 2.25,  1,   45, 0,  1, {12,combat::meleeAttackRange,.6}, combat::meleeFlowRange},
    {"baseunit2",  medium,   1, 2.25,  4,  150, 2,  2, {20,combat::meleeAttackRange,.8}, combat::meleeFlowRange},
    {"baseunit3",   large,   1,1.875,  9,  400, 4,  3, {34,combat::meleeAttackRange, 1}, combat::meleeFlowRange},
    {"Player",      small,.375, 2.25,  1,  100, 1,  0, defaultWeapon,                      defaultWeapon.range},
    // [平衡] 正式殭屍｜每列武器大括號前的整數是擊殺金額，括號內為傷害、實際射程、攻擊間隔（秒）。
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
// [平衡] 建築｜占地邊長、HP、阻擋通行、可切換、護甲、被擊殺獎勵、建造價格（元）、武器。順序須對應 BuildingType。
inline constexpr BuildingTemplate buildings[] = {
    {1, 100, true,  false, 0, 0, 4}, // StoneWall
    {2, 200, true,  false, 0, 5, 20}, // Test 2x2
    {3, 300, true,  false, 0, 5, 40}, // Test 3x3
    {4, 400, true,  false, 0, 5, 60}, // Test 4x4
    {1, 100, true,  true,  0, 0, 12}, // StoneGate
    // [平衡] 陷阱與基地｜陷阱以自身為圓心，半徑看 circle，射程欄 0 不代表無傷害。預置 Base 免費。
    {1, 100, false, false, 0, 0, 30, {20,0,1.0,DamageShape::circle(1.5)}}, // Electric Trap (no acquisition range)
    {4, 450, true,  false, 3, 0, 500}, // Base
    {2, 180, true,  false, 0, 5, 60, combat::turret}, // Test Turret
    // [平衡] 正式砲塔｜武器前一欄是價格。武器依序為傷害、射程（格）、間隔（秒）、形狀。縮短間隔會提高攻速。
    // circle 為爆炸半徑，sector 為半徑與總角度，line 為長度與總寬度（格）。
    {2, 180, true,  false, 1, 0, 80, {26,6,.14}}, // Machine Gun Tower
    {2, 220, true,  false, 2, 0, 130, {115,8,.85,DamageShape::circle(1.7)}}, // Cannon Tower
    {combat::flameSide, 200, true, false, 1, 0, 90,
        {40,combat::flameRange,.20,DamageShape::sector(combat::flameRadius,60)}}, // Flame Tower
    {2, 200, true,  false, 1, 0, 100, {45,7,.24,DamageShape::line(9,.75)}}, // Piercing Tower
    // [平衡] 木牆與木門｜第 2 欄是 HP，第 7 欄是價格。石材版本分別在表首及 StoneGate 列。
    {1, 100, true,  false, 0, 0, 2}, // WoodWall
    {1, 100, true,  true,  0, 0, 8}, // WoodGate
};
}