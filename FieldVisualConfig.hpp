#pragma once
#include "Units.hpp"
#include <limits>

namespace fieldArt {
// Player sheets are 48x48, ordered up, right, down, left.
constexpr Vec2 playerFeet{24,45};
constexpr double playerReference=28, playerHeight=39;
constexpr double idleStep=.24, walkStep=.12, fireStep=.085, hurtStep=.07, deathStep=.10;
constexpr double playerCorpseTime=2.0, playerFlashScale=.30;
constexpr Vec2 playerMuzzle[]={{24,10},{35,32},{24,39},{12,32}};
inline int playerDirection(Vec2 facing) {
    if(std::abs(facing.x)>=std::abs(facing.y)) return facing.x>=0?1:3;
    return facing.y>=0?2:0;
}
constexpr double normalStep=.20, fastStep=.11, heavyStep=.30;
constexpr double attackTime=.12, heavyAttackTime=.16;
constexpr double corpseTime=1.5, heavyCorpseTime=2.5, fadeTime=.35;
constexpr double tileReference=96;
constexpr int bossSkin=3;
constexpr double bossStep=.36, bossWindup=.24, bossSlam=.21, bossCorpseTime=3;
constexpr double impactTime=.10, spreadTime=.23, impactWidth=3.1;
// Each asymmetric slam lands at a different palm pixel, clockwise from N.
constexpr Vec2 palm[]={{264,284},{256,302},{236,308},{100,312},
                       {89,310},{66,308},{63,290},{75,286}};
constexpr Vec2 impactAnchor[]={{512,510},{512,384}};
constexpr double ringPixels=890;
inline int bossAttackFrame(double cooldown,double interval,bool engaged,int direction) {
    if(cooldown<=0) return -1;
    if(interval-cooldown<bossSlam) return 16+direction;
    if(engaged && cooldown<=bossWindup) return 25+direction;
    return -1;
}
// A has ~106 visible pixels, B ~130. Match their height independently of gameplay stats.
constexpr double zombieScale[]={1,.82,1,1.30};
constexpr Vec2 zombieFeet[]={{80,139},{80,131},{128,224},{160,280}};
constexpr double zombieHeight[]={106,130,192,255};
constexpr Vec2 postAnchor[]={{80,144},{64,124}};
// Source rectangles in GatePanels/panels.png. Hinges meet the adjacent posts.
constexpr int panelTop[]={80,634};
constexpr int railX=260,railY=33,railWidth=790,railHeight=37;
constexpr int stileX=598,stileY=14,stileWidth=56;
constexpr int panelX=230, panelWidth=850, panelHeight=486;
constexpr double hingeX[]={.66,.68},hingeY=.80,doorHeight=1.04,doorThickness=.27;

// Cosmetic hash: both small templates use exactly the same pool. No simulation RNG.
inline int skin(UnitType type,UnitId id,std::uint32_t seed) {
    if(type==UnitType::BossZombie) return bossSkin;
    if(type==UnitType::HeavyZombie) return 2;
    if(type!=UnitType::FastZombie && type!=UnitType::NormalZombie) return -1;
    std::uint32_t x=std::uint32_t(id)^seed;
    x^=x>>16; x*=0x7feb352dU; x^=x>>15; x*=0x846ca68bU; x^=x>>16;
    return int(x&1);
}
// Index names the OUTSIDE. The leaves open towards the nearest friendly base.
enum Outside { North, East, South, West };
inline Outside gateDirection(const Map& map,const BuildingManager& buildings,Cell cell,Team team) {
    Vec2 p=Map::cellCenter(cell),inside{map.width()*.5,map.height()*.5};
    double nearest=std::numeric_limits<double>::infinity();
    buildings.forEachAlive([&](const Building& b){
        if(b.type()!=BuildingType::Base || b.team!=team) return;
        auto q=b.footprint().center();
        double d=std::hypot(p.x-q.x,p.y-q.y);
        if(d<nearest) { nearest=d; inside=q; }
    });
    auto wall=[&](int x,int y){return buildings.wallAt({cell.x+x,cell.y+y},team);};
    int ew=wall(-1,0)+wall(1,0), ns=wall(0,-1)+wall(0,1);
    double dx=inside.x-p.x,dy=inside.y-p.y;
    bool horizontal=ew==ns ? std::abs(dy)>=std::abs(dx) : ew>ns;
    if(horizontal) return dy>=0?North:South;
    return dx>=0?West:East;
}
}
