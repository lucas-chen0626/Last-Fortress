#pragma once
#include "Camera.hpp"
#include "Units.hpp"
#include <allegro5/allegro.h>
#include <memory>

class MachineGunTowerVisual {
public:
    void load();
    bool ready() const { return bool(images.back()); }
    void update(const Units&,const BuildingManager&,const Map&,double dt);
    double drawTower(const Camera&,const Building&) const; // Screen Y for the health bar.
    void drawDebris(const Camera&,const Map&) const;
    void drawEffects(const Camera&,const BuildingManager&) const;
private:
    struct Destroy { void operator()(ALLEGRO_BITMAP* b) const { al_destroy_bitmap(b); } };
    std::array<std::unique_ptr<ALLEGRO_BITMAP,Destroy>,19> images;
    struct Effects {
        Vec2 center{},spark{};
        int shotFrame=0;
        double fire=0,hit=0,delay=0,debris=0;
    };
    std::map<BuildingId,Effects> active;
};
