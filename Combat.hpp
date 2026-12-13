#pragma once
#include "Map.hpp"
#include <algorithm>
#include <cmath>
enum class Team { Blue, Red };
struct Vitality {
    Vitality(double hp=1,double reduction=0,bool immune=false,int bounty=0)
        : maximum(hp),current(hp),armor(reduction),invincible(immune),reward(bounty) {}
    double maximum,current,armor;
    bool invincible=false;
    int reward=0;
    bool damage(double raw) {
        if(current<=0 || invincible || !(raw>0) || !std::isfinite(raw)) return false;
        current=std::max(0.,current-std::max(1.,raw-armor));
        return true;
    }
    void heal(double amount) {
        if(current>0 && amount>0 && std::isfinite(amount)) current=std::min(maximum,current+amount);
    }
};
struct Weapon { double damage,range,interval,splash; };
namespace combat {
// Edge-to-edge distances in tiles. Allow crowd displacement after approaching.
constexpr double meleeFlowRange=0.65;
constexpr double meleeRangeTolerance=0.15;
constexpr double meleeAttackRange=meleeFlowRange+meleeRangeTolerance;
// baseunit1, baseunit2, baseunit3: damage, edge range, interval (s), splash radius.
constexpr Weapon melee[]={
    {12,meleeAttackRange,.6,0},
    {20,meleeAttackRange,.8,0},
    {34,meleeAttackRange,1.,0}
};
constexpr Weapon player{24,5,.85,1.7}, turret{18,6,.75,0};
constexpr double armor[]={0,2,4,1}; // baseunit1, baseunit2, baseunit3, Player
constexpr double baseCost=0,playerCost=12,turretCost=9,wallMultiplier=1,retargetInterval=.25;
}
struct TargetId {
    bool building=false;
    std::uint64_t id=0;
    bool operator==(TargetId b) const { return building==b.building && id==b.id; }
    bool operator!=(TargetId b) const { return !(*this==b); }
};
enum class Order { Move, Advance, Attack, Siege };
struct CombatEffect { Vec2 from,to; double radius,time; enum Kind { Shot,Hit,Death,Blast } kind; };
