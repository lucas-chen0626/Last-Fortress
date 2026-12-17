#include "BuildingVisual.hpp"
#include <allegro5/allegro_image.h>
#include <cmath>
#include <iostream>
#include <string>

namespace {
using namespace artConfig;
constexpr double step=3.141592653589793/4;
constexpr const char* directions[]={"n","ne","e","se","s","sw","w","nw"};
bool fixedFacing(B type) { return type==B::ElectricTrap || type==B::Base; }
int frame(Vec2 facing,const Building& b) {
    int direction=fixedFacing(b.type()) ? 0 : (int(std::round(std::atan2(facing.x,-facing.y)/step))+8)%8;
    return direction+(b.hp()<damagedThreshold*b.maxHP()?8:0);
}
void draw(ALLEGRO_BITMAP* image,Vec2 pivot,Vec2 point,double sx,double sy,double angle=0,double opacity=1) {
    float a=float(std::clamp(opacity,0.,1.));
    al_draw_tinted_scaled_rotated_bitmap(image,al_map_rgba_f(a,a,a,a),float(pivot.x),float(pivot.y),
                                         float(point.x),float(point.y),float(sx),float(sy),float(angle),0);
}
SpritePlacement placement(const Camera& camera,Vec2 center,const Body& body) {
    double side=buildingTemplate(body.type).size;
    Vec2 foot{center.x+body.offset.x,center.y+side/2+body.offset.y};
    return {camera,foot,body.anchor,side,body.baseWidth};
}
void sprite(const SpritePlacement& p,ALLEGRO_BITMAP* image,double opacity=1) {
    draw(image,p.anchor,p.ground,p.scale,p.scale,0,opacity);
}
bool occupied(const Map& map,Vec2 center,B type) {
    int side=buildingTemplate(type).size;
    Cell cell=Map::worldToCell({center.x-side*.5,center.y-side*.5});
    for(int y=0;y<side;++y) for(int x=0;x<side;++x)
        if(map.buildingAt({cell.x+x,cell.y+y})) return true;
    return false;
}
}

void BuildingVisual::load() {
    if(!al_init_image_addon()) { std::cerr<<"Image addon unavailable, using geometry\n"; return; }
    for(const auto& body:artConfig::bodies) {
        auto path=al_get_standard_path(ALLEGRO_RESOURCES_PATH);
        if(!path) return;
        al_append_path_component(path,"assets");
        al_append_path_component(path,body.folder);
        Pack p{};
        p.body=&body;
        bool valid=true;
        auto loadImage=[&](Bitmap& dest,std::string name,int width=256,int height=256) {
            name+=".png";
            al_set_path_filename(path,name.c_str());
            auto file=al_path_cstr(path,ALLEGRO_NATIVE_PATH_SEP);
            dest.reset(al_load_bitmap(file));
            if(!dest || al_get_bitmap_width(dest.get())!=width || al_get_bitmap_height(dest.get())!=height) {
                std::cerr<<"Missing or invalid texture: "<<file<<", using geometry for "<<body.prefix<<"\n";
                valid=false;
            }
        };
        bool fixed=fixedFacing(body.type);
        std::string prefix=body.prefix;
        int size=body.type==B::Base?768:body.type==B::ElectricTrap?128:256;
        for(int d=0;d<(fixed?1:8);++d) {
            std::string suffix=fixed?"":std::string("_")+directions[d];
            loadImage(p.frames[d],prefix+"_idle"+suffix,size,size);
            loadImage(p.frames[d+8],prefix+"_damaged"+suffix,size,size);
        }
        loadImage(p.wreck,prefix+"_destroyed",size,size);
        switch(body.type) {
        case B::MachineGunTower:
            loadImage(p.flash,"mg_muzzle_flash");
            loadImage(p.spark,"hit_spark");
            break;
        case B::CannonTower:
            loadImage(p.flash,"cannon_muzzle_flash");
            loadImage(p.animation[0],"cannon_explosion_01");
            loadImage(p.animation[1],"cannon_explosion_02");
            break;
        case B::FlameTower:
            loadImage(p.flash,"flame_muzzle_flash",512,512);
            loadImage(p.animation[0],"flame_stream_01",512,512);
            loadImage(p.animation[1],"flame_stream_02",512,512);
            break;
        case B::PiercingTower:
            loadImage(p.flash,"rail_muzzle_ring");
            loadImage(p.spark,"rail_hit_spark");
            loadImage(p.animation[0],"rail_beam",1024,128);
            loadImage(p.animation[1],"rail_beam_decay",1024,128);
            break;
        case B::ElectricTrap:
            loadImage(p.animation[0],"electric_discharge_start",512,512);
            loadImage(p.animation[1],"electric_discharge_peak",512,512);
            loadImage(p.animation[2],"electric_discharge_decay",512,512);
            break;
        default: break;
        }
        al_destroy_path(path);
        if(valid) packs.emplace(body.type,std::move(p));
    }
}

bool BuildingVisual::replacesMarker(const CombatEffect& v) const {
    if(v.railHit && ready(B::PiercingTower)) return true;
    if(!v.buildingId || !ready(v.buildingType)) return false;
    return v.kind==CombatEffect::Death || (v.kind==CombatEffect::Hit && ready(B::MachineGunTower));
}

void BuildingVisual::update(const Units& units,const BuildingManager& buildings,const Map& map,double dt) {
    using namespace artConfig;
    for(auto it=active.begin();it!=active.end();) {
        auto& e=it->second;
        e.age+=dt; e.hit-=dt; e.delay-=dt; e.debris-=dt;
        bool keep=e.debris>1e-8 ? !occupied(map,e.center,e.type) :
            (e.age<e.duration || e.hit>0 || e.delay>0) && buildings.find(it->first);
        if(keep) ++it;
        else it=active.erase(it);
    }
    for(auto it=explosions.begin();it!=explosions.end();) {
        it->age+=dt;
        if(it->age>=explosionSeconds) it=explosions.erase(it);
        else ++it;
    }
    // Only consume new events. Building IDs and type survive same-tick cleanup.
    for(size_t i=units.firstNewEffect();i<units.effects().size();++i) {
        const auto& v=units.effects()[i];
        if(!v.buildingId || !ready(v.buildingType)) continue;
        if(v.kind==CombatEffect::Death) {
            auto& e=active[v.buildingId];
            e={}; e.type=v.buildingType; e.center=v.to; e.debris=debrisSeconds;
            continue;
        }
        if(v.kind==CombatEffect::Blast && v.buildingType==B::CannonTower)
            explosions.push_back({v.area.origin,v.area.shape.radius,0});
        // The other area weapons also produce a Shot. Animate once per activation.
        if(v.kind==CombatEffect::Shot && v.buildingType!=B::MachineGunTower) continue;
        auto b=buildings.find(v.buildingId);
        if(!b) continue;
        auto& e=active[v.buildingId];
        e.type=v.buildingType;
        e.center=b->footprint().center();
        if(v.kind==CombatEffect::Shot || v.kind==CombatEffect::Blast) {
            e.frame=frame(v.area.facing,*b);
            e.area=v.area;
            e.age=0;
            switch(e.type) {
            case B::MachineGunTower: e.duration=mgSeconds; break;
            case B::CannonTower: e.duration=cannonSeconds; break;
            case B::FlameTower: e.duration=flameSeconds; break;
            case B::PiercingTower: e.duration=beamSeconds; break;
            case B::ElectricTrap: e.duration=startSeconds+peakSeconds+decaySeconds; break;
            default: break;
            }
        } else if(!v.railHit && e.delay<=1e-8) {
            Vec2 d{v.to.x-v.from.x,v.to.y-v.from.y};
            double len=std::hypot(d.x,d.y);
            bool base=e.type==B::Base;
            e.spark=base?baseHitCenter:hitCenter;
            double offset=base?baseHitOffset:hitOffset;
            if(len>0) { e.spark.x-=offset*d.x/len; e.spark.y-=offset*d.y/len; }
            e.hit=hitSeconds; e.delay=hitInterval;
        }
    }
}

double BuildingVisual::depthOffset(BuildingType type) const {
    auto it=packs.find(type);
    return it==packs.end()?0:it->second.body->depthOffset;
}
double BuildingVisual::barTop(const Camera& camera,const Building& b) const {
    const auto& body=*packs.at(b.type()).body;
    auto p=placement(camera,b.footprint().center(),body);
    return p.screen({body.anchor.x,body.barY}).y-6;
}
void BuildingVisual::drawBuilding(const Camera& camera,const Building& b) const {
    const auto& pack=packs.at(b.type());
    auto p=placement(camera,b.footprint().center(),*pack.body);
    // Keep a lingering stream attached to its barrel even if targeting changes mid-shot.
    int index=frame(b.facing,b);
    auto it=active.find(b.id());
    bool firing=it!=active.end() && it->second.age<it->second.duration;
    if(firing) index=index/8*8+it->second.frame%8;
    // North flame originates behind its own barrel. Discharge stays on the ground.
    if(firing && b.type()==B::FlameTower && index%8==0) drawAttack(camera,it->second);
    sprite(p,pack.frames[index].get());
    if(firing && b.type()==B::ElectricTrap) drawAttack(camera,it->second);
}
void BuildingVisual::drawPreview(const Camera& camera,B type,Vec2 center) const {
    const auto& pack=packs.at(type);
    sprite(placement(camera,center,*pack.body),pack.frames[fixedFacing(type)?0:2].get(),artConfig::previewOpacity);
}
void BuildingVisual::gather(std::vector<RenderItem>& items,const Map& map) const {
    for(const auto& entry:active) {
        const auto& e=entry.second;
        if(e.debris<=0 || occupied(map,e.center,e.type)) continue;
        // A broken trap is flat. Tower rubble still has volume but a lower silhouette.
        auto kind=e.type==B::ElectricTrap?RenderItem::Ground:RenderItem::Wreck;
        items.push_back({e.center.y,kind,entry.first});
    }
    for(size_t i=0;i<explosions.size();++i)
        items.push_back({explosions[i].center.y,RenderItem::Explosion,i});
}
void BuildingVisual::drawItem(const Camera& camera,const RenderItem& item) const {
    using namespace artConfig;
    if(item.kind==RenderItem::Explosion) {
        const auto& ex=explosions[item.id];
        int phase=ex.age<explosionSwitch?0:1;
        double scale=2*ex.radius*camera.pixelsPerTile()/explosionWidth;
        double alpha=phase?(explosionSeconds-ex.age)/(explosionSeconds-explosionSwitch):1.;
        draw(packs.at(B::CannonTower).animation[phase].get(),explosionPivot,camera.toScreen(ex.center),scale,scale,0,alpha);
    } else {
        const auto& e=active.at(item.id);
        const auto& pack=packs.at(e.type);
        sprite(placement(camera,e.center,*pack.body),pack.wreck.get());
    }
}

void BuildingVisual::drawMGFlash(Vec2 screen,double scale,double angle) const {
    using namespace artConfig;
    auto it=packs.find(B::MachineGunTower);
    if(it!=packs.end()) draw(it->second.flash.get(),mgPivot,screen,scale*mgScale,scale*mgWidth,angle);
}

void BuildingVisual::drawAttack(const Camera& camera,const Effects& e) const {
    using namespace artConfig;
    const auto& pack=packs.at(e.type);
    auto p=placement(camera,e.center,*pack.body);
    const auto& shape=e.area.shape;
    int d=e.frame%8;
    double angle=(d-2)*step;
    if(e.type==B::MachineGunTower) {
        for(Vec2 tip:mgTips[e.frame])
            drawMGFlash(p.screen(tip),p.scale,angle);
    } else if(e.type==B::CannonTower) {
        draw(pack.flash.get(),cannonPivot,p.screen(cannonTips[d]),p.scale*cannonScale,p.scale*cannonScale,angle);
    } else if(e.type==B::ElectricTrap) {
        int phase=e.age<startSeconds?0:e.age<startSeconds+peakSeconds?1:2;
        double scale=2*shape.radius*camera.pixelsPerTile()/dischargeDiameter;
        draw(pack.animation[phase].get(),dischargePivot,p.ground,scale,scale*camera.groundRatio());
    } else {
        // The barrel is quantized to 8 views. Keep the far end at the continuous world-space endpoint.
        bool flame=e.type==B::FlameTower;
        Vec2 tip=p.screen(flame?flameTips[d]:railTips[d]);
        double range=flame?shape.radius:shape.length;
        Vec2 end=camera.toScreen({e.center.x+range*e.area.facing.x,e.center.y+range*e.area.facing.y});
        double length=std::hypot(end.x-tip.x,end.y-tip.y);
        angle=std::atan2(end.y-tip.y,end.x-tip.x);
        if(flame) {
            int phase=int(e.age/flameFrame)%2;
            double width=2*range*std::sin(e.area.halfAngle())*camera.pixelsPerTile();
            draw(pack.animation[phase].get(),flamePivot[phase],tip,length/streamLength,width/streamHeight,angle,flameOpacity);
            if(e.age<flameFlashSeconds)
                draw(pack.flash.get(),flameFlashPivot,tip,p.scale*flameFlashScale,p.scale*flameFlashScale,angle);
        } else {
            int phase=e.age<beamBright?0:1;
            double alpha=phase?(beamSeconds-e.age)/(beamSeconds-beamBright):1.;
            draw(pack.animation[phase].get(),beamPivot,tip,length/beamLength,shape.width*camera.pixelsPerTile()/beamWidth,angle,alpha);
            if(e.age<ringSeconds) draw(pack.flash.get(),ringPivot,tip,p.scale*ringScale,p.scale*ringScale,angle);
        }
    }
}
void BuildingVisual::drawEffects(const Camera& camera,const BuildingManager& buildings,const Units& units) const {
    using namespace artConfig;
    double tile=camera.pixelsPerTile();
    for(const auto& entry:active) {
        const auto& e=entry.second;
        if(e.debris>0 || !buildings.find(entry.first)) continue;
        if(e.hit>0 && ready(B::MachineGunTower)) {
            auto p=placement(camera,e.center,*packs.at(e.type).body);
            bool trap=e.type==B::ElectricTrap;
            double scale=p.scale*sparkScale*(trap?trapSparkScale:e.type==B::Base?baseSparkScale:1.);
            draw(packs.at(B::MachineGunTower).spark.get(),sparkPivot,trap?p.ground:p.screen(e.spark),scale,scale);
        }
        if(e.age<e.duration && e.type!=B::ElectricTrap && !(e.type==B::FlameTower && e.frame%8==0)) drawAttack(camera,e);
    }
    if(!ready(B::PiercingTower)) return;
    for(const auto& v:units.effects()) if(v.railHit) {
        double scale=tile*railHitSize/256;
        draw(packs.at(B::PiercingTower).spark.get(),railHitPivot,camera.toScreen(v.to),scale,scale);
    }
}
