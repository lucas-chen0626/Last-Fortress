#include "MachineGunTowerVisual.hpp"
#include <allegro5/allegro_image.h>
#include <cmath>
#include <iostream>
#include <string>

namespace {
// Source pixels unless noted. Frame order matches manifest.json, clockwise from north.
constexpr int canvas=256, destroyed=16, flash=17, spark=18;
constexpr double baseWidth=136, visualScale=1, damagedThreshold=.5;
constexpr Vec2 anchor{128,209}, offset{0,-.28}; // Offset in tiles from footprint bottom center.
constexpr double barY=-39; // Clear the north-facing flash.
constexpr Vec2 pivot{128,128}, hitCenter{128,133};
constexpr double hitOffset=43, flashScale=.78, flashWidth=.42, sparkScale=1;
constexpr double fireSeconds=.08, hitSeconds=.12, hitInterval=.05, debrisSeconds=3;
constexpr double step=3.141592653589793/4;
constexpr const char* directions[]={"n","ne","e","se","s","sw","w","nw"};
// Two barrel tips per sprite, measured on the original 256 px canvases.
constexpr Vec2 muzzle[][2]={
    {{118,12},{137,12}}, {{173,34},{187,45}}, {{212,60},{212,77}}, {{189,101},{175,112}},
    {{118,120},{138,120}}, {{63,96},{78,106}}, {{43,61},{43,78}}, {{66,46},{81,34}},
    {{118,11},{137,11}}, {{178,31},{193,43}}, {{210,64},{210,83}}, {{184,109},{170,119}},
    {{118,118},{138,118}}, {{62,99},{77,110}}, {{44,64},{44,82}}, {{62,43},{77,32}}
};
int frame(Vec2 facing,const Building& b) {
    int direction=(int(std::round(std::atan2(facing.x,-facing.y)/step))+8)%8;
    return direction+(b.hp()<damagedThreshold*b.maxHP()?8:0);
}
struct Placement {
    Vec2 ground;
    double scale;
    Placement(const Camera& camera,Vec2 center) {
        double side=buildingTemplate(BuildingType::MachineGunTower).size;
        ground=camera.toScreen({center.x+offset.x,center.y+side/2+offset.y});
        double tile=camera.toScreen({1,0}).x-camera.toScreen({0,0}).x;
        scale=tile*side/baseWidth*visualScale;
    }
    Vec2 screen(Vec2 px) const {
        return {ground.x+(px.x-anchor.x)*scale,ground.y+(px.y-anchor.y)*scale};
    }
    void draw(ALLEGRO_BITMAP* bitmap,Vec2 px,double angle=0,double scaleX=1,double scaleY=1) const {
        auto p=screen(px);
        al_draw_scaled_rotated_bitmap(bitmap,float(pivot.x),float(pivot.y),float(p.x),float(p.y),float(scale*scaleX),float(scale*scaleY),float(angle),0);
    }
};
bool occupied(const Map& map,Vec2 center) {
    int side=buildingTemplate(BuildingType::MachineGunTower).size;
    Cell cell=Map::worldToCell({center.x-side*.5,center.y-side*.5});
    for(int y=0;y<side;++y) for(int x=0;x<side;++x)
        if(map.buildingAt({cell.x+x,cell.y+y})) return true;
    return false;
}
}

void MachineGunTowerVisual::load() {
    if(!al_init_image_addon()) { std::cerr<<"Image addon unavailable, using MG geometry\n"; return; }
    auto path=al_get_standard_path(ALLEGRO_RESOURCES_PATH);
    if(!path) { std::cerr<<"Missing Allegro resources path, using MG geometry\n"; return; }
    al_append_path_component(path,"assets");
    al_append_path_component(path,"Last_Fortress_MG_19_Assets");
    decltype(images) loaded;
    for(int i=0;i<int(loaded.size());++i) {
        std::string file;
        if(i<destroyed) file=std::string(i<8?"mg_turret_idle_":"mg_turret_damaged_")+directions[i%8]+".png";
        else file=i==destroyed?"mg_turret_destroyed.png":i==flash?"mg_muzzle_flash.png":"hit_spark.png";
        al_set_path_filename(path,file.c_str());
        const char* name=al_path_cstr(path,ALLEGRO_NATIVE_PATH_SEP);
        loaded[i].reset(al_load_bitmap(name));
        auto bmp=loaded[i].get();
        if(!bmp || al_get_bitmap_width(bmp)!=canvas || al_get_bitmap_height(bmp)!=canvas) {
            std::cerr<<"Missing or invalid MG texture: "<<name<<", using geometry\n";
            al_destroy_path(path);
            return;
        }
    }
    al_destroy_path(path);
    images=std::move(loaded);
}

void MachineGunTowerVisual::update(const Units& units,const BuildingManager& buildings,const Map& map,double dt) {
    if(!ready()) return;
    for(auto it=active.begin();it!=active.end();) {
        auto& e=it->second;
        e.fire-=dt; e.hit-=dt; e.delay-=dt; e.debris-=dt;
        bool keep=e.debris>1e-8 ? !occupied(map,e.center) :
            (e.fire>0 || e.hit>0 || e.delay>0) && buildings.find(it->first);
        if(keep) ++it;
        else it=active.erase(it);
    }
    // Consume each combat event once, after cleanup, even if rendering skips a tick.
    for(size_t i=units.firstNewEffect();i<units.effects().size();++i) {
        const auto& v=units.effects()[i];
        if(!v.mgTower) continue;
        if(v.kind==CombatEffect::Death) {
            auto& e=active[v.mgTower];
            e={}; e.center=v.to; e.debris=debrisSeconds;
            continue;
        }
        auto b=buildings.find(v.mgTower);
        if(!b) continue;
        auto& e=active[v.mgTower];
        e.center=b->footprint().center();
        Vec2 d{v.to.x-v.from.x,v.to.y-v.from.y};
        double len=std::hypot(d.x,d.y);
        if(v.kind==CombatEffect::Shot) {
            e.shotFrame=frame(len>0?d:b->facing,*b);
            e.fire=fireSeconds;
        } else if(v.kind==CombatEffect::Hit && e.delay<=1e-8) {
            e.spark=hitCenter;
            if(len>0) { e.spark.x-=hitOffset*d.x/len; e.spark.y-=hitOffset*d.y/len; }
            e.hit=hitSeconds; e.delay=hitInterval;
        }
    }
}

double MachineGunTowerVisual::drawTower(const Camera& camera,const Building& b) const {
    Placement p(camera,b.footprint().center());
    p.draw(images[frame(b.facing,b)].get(),pivot);
    return p.screen({anchor.x,barY}).y-6;
}
void MachineGunTowerVisual::drawDebris(const Camera& camera,const Map& map) const {
    for(const auto& entry:active) {
        auto& e=entry.second;
        if(e.debris>0 && !occupied(map,e.center)) Placement(camera,e.center).draw(images[destroyed].get(),pivot);
    }
}
void MachineGunTowerVisual::drawEffects(const Camera& camera,const BuildingManager& buildings) const {
    for(const auto& entry:active) {
        auto& e=entry.second;
        if(e.debris>0 || !buildings.find(entry.first)) continue;
        Placement p(camera,e.center);
        if(e.hit>0) p.draw(images[spark].get(),e.spark,0,sparkScale,sparkScale);
        if(e.fire>0) {
            double angle=(e.shotFrame%8-2)*step;
            for(Vec2 tip:muzzle[e.shotFrame])
                p.draw(images[flash].get(),tip,angle,flashScale,flashWidth);
        }
    }
}
