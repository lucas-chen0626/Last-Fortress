#pragma once
#include "Camera.hpp"
#include "RenderItem.hpp"
#include "Units.hpp"
#include "BuildingVisualConfig.hpp"
#include <allegro5/allegro.h>
#include <array>
#include <map>
#include <memory>
#include <vector>

class BuildingVisual {
public:
    void load();
    bool ready(BuildingType type) const { return packs.count(type)!=0; }
    bool replacesMarker(const CombatEffect&) const;
    void update(const Units&,const BuildingManager&,const Map&,double dt);
    double depthOffset(BuildingType type) const;
    double barTop(const Camera&,const Building&) const;
    void drawMGFlash(Vec2 screen,double scale,double angle) const;
    void drawBuilding(const Camera&,const Building&) const;
    void drawPreview(const Camera&,BuildingType,Vec2 center) const;
    void gather(std::vector<RenderItem>&,const Map&) const;
    void drawItem(const Camera&,const RenderItem&) const;
    void drawEffects(const Camera&,const BuildingManager&,const Units&) const;
private:
    struct Destroy { void operator()(ALLEGRO_BITMAP* b) const { al_destroy_bitmap(b); } };
    using Bitmap=std::unique_ptr<ALLEGRO_BITMAP,Destroy>;
    struct Pack {
        const artConfig::Body* body;
        std::array<Bitmap,16> frames;
        Bitmap wreck,flash,spark;
        std::array<Bitmap,3> animation;
    };
    std::map<BuildingType,Pack> packs;
    struct Effects {
        BuildingType type{};
        Vec2 center{},spark{};
        AttackArea area{};
        int frame=0;
        double age=0,duration=0,hit=0,delay=0,debris=0;
    };
    std::map<BuildingId,Effects> active;
    struct Explosion { Vec2 center; double radius,age; };
    std::vector<Explosion> explosions;
    void drawAttack(const Camera&,const Effects&) const;
};
