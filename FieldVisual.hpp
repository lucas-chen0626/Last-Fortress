#pragma once
#include "Camera.hpp"
#include "RenderItem.hpp"
#include "FieldVisualConfig.hpp"
#include <allegro5/allegro.h>
#include <array>
#include <map>
#include <memory>
#include <vector>

class BuildingVisual;
class FieldVisual {
public:
    void load();
    bool ready(BuildingType) const;
    void rememberGate(const Map&,const BuildingManager&,Cell,Team);
    void update(const Units&,const BuildingManager&,const Map&,double dt);
    void gather(std::vector<RenderItem>&,const Map&) const;
    void links(std::vector<RenderItem>&,const Building&,const BuildingManager&) const;
    void drawItem(const Camera&,const RenderItem&) const;
    void preview(const Camera&,BuildingType,Cell,Team,const Map&,const BuildingManager&) const;
    double barTop(const Camera&,const Building&) const;
    int variant(const Unit& u) const;
    bool playerReady() const { return idle[0] && walk[0] && fire[0] && hurt[0] && death[0]; }
    void drawPlayer(const Camera&,const Unit&,const BuildingVisual&) const;
    bool drawZombie(const Camera&,const Unit&) const;
private:
    struct Destroy { void operator()(ALLEGRO_BITMAP* b) const { al_destroy_bitmap(b); } };
    using Bitmap=std::unique_ptr<ALLEGRO_BITMAP,Destroy>;
    struct Material {
        std::array<Bitmap,5> walls;
    };
    std::array<Material,2> materials;
    std::array<Bitmap,1> panels;
    std::array<std::array<Bitmap,25>,3> zombies;
    std::array<Bitmap,12> idle;
    std::array<Bitmap,16> walk,death;
    std::array<Bitmap,8> hurt,fire;
    struct PlayerPose {
        double hp=0,shotAt=-1,hurtAt=-1;
        int shotDirection=0;
    };
    std::map<UnitId,PlayerPose> poses;
    std::array<Bitmap,33> boss;
    std::array<Bitmap,2> shock;
    ALLEGRO_BITMAP* sprite(int skin,int frame) const {
        return skin==fieldArt::bossSkin?boss[frame].get():zombies[skin][frame].get();
    }
    struct Impact { Vec2 center; int direction; double age; };
    std::vector<Impact> impacts;
    std::uint32_t seed=0;
    double elapsed=0;
    std::map<BuildingId,fieldArt::Outside> gates;
    struct Corpse { Vec2 center; int skin; double left; int playerDir=-1; };
    struct Ruin { Vec2 center; BuildingType type; int index; double left; };
    std::vector<Corpse> corpses;
    std::vector<Ruin> ruins;
    int gateIndex(const Building&) const;
    void drawPiece(const Camera&,Vec2 center,BuildingType,int index,double alpha=1) const;
};
