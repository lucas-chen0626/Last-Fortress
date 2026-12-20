#pragma once
#include "Map.hpp"
#include "Balance.hpp"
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
struct TargetId {
    bool building=false;
    std::uint64_t id=0;
    bool operator==(TargetId b) const { return building==b.building && id==b.id; }
    bool operator!=(TargetId b) const { return !(*this==b); }
};
enum class Order { Move, Advance, Attack, Siege };
struct CombatBody;
struct AttackArea {
    DamageShape shape;
    Vec2 origin; // Impact point for Circle, source center for Sector and Line.
    Vec2 facing; // Unit vector at the instant of attack.
    TargetId target;
    bool intersects(const CombatBody& body) const;
    double halfAngle() const { return shape.angleDegrees*3.141592653589793/360.; }
};
enum class BuildingType;
enum class CardFx { None, Beam, MultiShot, Pierce, Explosion, Ricochet, Ring, Wave, Burn, MultiRay, RingRay, WaveRay };
struct CombatEffect {
    Vec2 from,to;
    double radius,time;
    enum Kind { Shot,Hit,Death,Blast,BeamShot,WaveShot,CardBullet,CardShell,CardExplosion,Burning,CardGroup } kind;
    AttackArea area{};
    BuildingId buildingId=0; // Shot/Blast source or Hit/Death recipient, survives cleanup.
    BuildingType buildingType{};
    bool railHit=false;
    // Rendering metadata only; no effect on hit or economy calculations.
    CardFx cardFx=CardFx::None;
    double fxDuration=0,fxWidth=0;
    bool shopSkill=false;
    Team victimTeam=Team::Blue; // Hit/death markers outlive the target.
};
