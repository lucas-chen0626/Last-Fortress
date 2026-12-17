#include "FieldVisual.hpp"
#include "BuildingVisual.hpp"
#include <allegro5/allegro_image.h>
#include <algorithm>
#include <allegro5/allegro_primitives.h>
#include <cmath>
#include <iostream>
#include <random>
#include <string>

namespace {
using B=BuildingType;
using U=UnitType;
using namespace fieldArt;
constexpr const char* compass[]={"n","ne","e","se","s","sw","w","nw"};
int compassIndex(Vec2 facing) {
    return (int(std::round(std::atan2(facing.x,-facing.y)/(3.141592653589793/4)))+8)%8;
}
enum WallFrame { Post, EW, NS, RubbleA, RubbleB };
// B has a light matte baked into partially transparent pixels. Work once in
// Allegro's premultiplied RGBA, fading pale fringe without cutting dark shadows.
void removeLightMatte(ALLEGRO_BITMAP* image) {
    auto lock=al_lock_bitmap(image,ALLEGRO_PIXEL_FORMAT_ABGR_8888_LE,ALLEGRO_LOCK_READWRITE);
    if(!lock) return;
    for(int y=0;y<al_get_bitmap_height(image);++y) {
        auto p=static_cast<unsigned char*>(lock->data)+y*lock->pitch;
        for(int x=0;x<al_get_bitmap_width(image);++x,p+=4) {
            if(!p[3] || p[3]>=240) continue;
            double light=255.*std::min({p[0],p[1],p[2]})/p[3];
            double keep=std::clamp((205.-light)/45.,0.,1.);
            // Preserve highlights in the higher-opacity interior.
            keep=std::max(keep,(p[3]-226.)/14.);
            for(int i=0;i<4;++i) p[i]=static_cast<unsigned char>(p[i]*keep+.5);
        }
    }
    al_unlock_bitmap(image);
}

// A leaf seen edge-on shows its end stile and the top rail. The other
// orientation shows the full face. Both pivot around the same wall contact.
void drawGate(const Camera& camera,ALLEGRO_BITMAP* atlas,Vec2 center,bool wood,int index,double opacity) {
    auto p=camera.toScreen(center);
    float x=float(p.x),y=float(p.y),s=float(camera.pixelsPerTile()),ratio=float(camera.groundRatio());
    float a=float(opacity),h=float(doorHeight)*s,t=float(doorThickness)*s;
    auto tint=al_map_rgba_f(a,a,a,a);
    float top=float(panelTop[wood]),half=panelWidth*.5f;
    auto face=[&](float left,float bottom,float width,int leaf) {
        al_draw_tinted_scaled_bitmap(atlas,tint,panelX+leaf*half,top,half,panelHeight,left,bottom-h,width,h,0);
    };
    auto edge=[&](float mid,float back,float front) {
        al_draw_tinted_scaled_bitmap(atlas,tint,stileX,top+stileY,stileWidth,panelHeight-20,mid-t/2,front-h,t,h,0);
        auto dark=al_map_rgba_f(.14f*a,.10f*a,.09f*a,a);
        al_draw_filled_rectangle(mid-t/2,back-h,mid+t/2,front-h,dark);
        float rim=s*.025f;
        al_draw_tinted_scaled_rotated_bitmap_region(atlas,railX,top+railY,railWidth,railHeight,tint,
            0,0,mid+t/2-rim,back-h+rim,(front-back-2*rim)/railWidth,(t-2*rim)/railHeight,1.57079633f,0);
    };
    float dx=float(hingeX[wood])*s,dy=float(hingeY)*s*ratio;
    int outside=index%4;
    bool horizontal=outside==North || outside==South;
    if(index<4) {
        if(horizontal) {
            face(x-dx,y,dx,0);
            face(x,y,dx,1);
        } else edge(x,y-dy,y+dy);
    } else if(horizontal) {
        float end=y+(outside==North?dx:-dx)*ratio;
        for(float mid:{x-dx,x+dx}) edge(mid,std::min(y,end),std::max(y,end));
    } else {
        float left=outside==East?x-dx:x;
        face(left,y-dy,dx,0);
        face(left,y+dy,dx,1);
    }
}
void draw(const Camera& camera,ALLEGRO_BITMAP* image,Vec2 at,Vec2 anchor,double reference,double opacity) {
    SpritePlacement p(camera,at,anchor,1,reference);
    auto corner=p.screen({0,0});
    float w=float(al_get_bitmap_width(image)), h=float(al_get_bitmap_height(image));
    float a=float(std::clamp(opacity,0.,1.));
    al_draw_tinted_scaled_bitmap(image,al_map_rgba_f(a,a,a,a),0,0,w,h,float(corner.x),float(corner.y),
                                 float(w*p.scale),float(h*p.scale),0);
}
}

void FieldVisual::load() {
    if(!al_is_image_addon_initialized()) return;
    auto path=al_get_standard_path(ALLEGRO_RESOURCES_PATH);
    if(!path) return;
    seed=std::random_device{}();
    al_append_path_component(path,"assets");
    // Load a whole set or fall back to geometry for that set only.
    auto read=[&](auto& set,const std::string& folder,auto filename) {
        al_append_path_component(path,folder.c_str());
        for(int i=0;i<int(set.size());++i) {
            auto file=filename(i)+".png";
            al_set_path_filename(path,file.c_str());
            auto name=al_path_cstr(path,ALLEGRO_NATIVE_PATH_SEP);
            set[i].reset(al_load_bitmap(name));
            if(!set[i]) {
                std::cerr<<"Cannot load "<<name<<", using geometry\n";
                set={};
                break;
            }
        }
        al_remove_path_component(path,-1);
    };
    for(int i=0;i<2;++i) {
        std::string folder=i?"Last_Fortress_Wood":"Last_Fortress_Stone";
        std::string prefix=i?"wood":"stone";
        read(materials[i].walls,folder+"_Wall_5_Assets_v4",[&](int j){
            const char* parts[]={"post","link_ew","link_ns","destroyed_a","destroyed_b"};
            return prefix+"_wall_"+parts[j];
        });
    }
    read(panels,"GatePanels",[](int){return std::string("panels");});
    for(int i=0;i<3;++i) {
        std::string folder="Last_Fortress_Zombie_"+std::string(1,char('A'+i))+"_25_Assets";
        std::string prefix="zombie_"+std::string(1,char('a'+i));
        read(zombies[i],folder,[&](int j){
            if(j==24) return prefix+"_dead";
            if(j>=16) return prefix+"_attack_"+compass[j%8];
            return prefix+"_walk_"+compass[j%8]+(j<8?"_01":"_02");
        });
    }
    for(auto& frame:zombies[1]) if(frame) removeLightMatte(frame.get());
    al_append_path_component(path,"armed_character_sprites");
    auto action=[&](auto& frames,const char* folder,bool skipFlash=false) {
        read(frames,folder,[&](int i){
            constexpr const char* names[]={"up","right","down","left"};
            int count=int(frames.size()/4),frame=i%count;
            // Attack frames 1 and 2 include baked-in flashes, sometimes behind the gun.
            if(skipFlash && frame==1) frame=3;
            return std::string(names[i/count])+"_"+std::to_string(frame);
        });
    };
    action(idle,"idle"); action(walk,"walk"); action(fire,"attack",true);
    action(hurt,"hurt"); action(death,"death");
    al_remove_path_component(path,-1);
    al_append_path_component(path,"Last_Fortress_Zombie_D_35_Assets");
    read(boss,"sprites",[](int j){
        if(j==24) return std::string("zombie_d_dead");
        if(j>=25) return std::string("zombie_d_windup_")+compass[j-25];
        const char* poses[]={"walk_01_","walk_02_","slam_"};
        return std::string("zombie_d_")+poses[j/8]+compass[j%8];
    });
    read(shock,"effects",[](int j){return std::string(j?"zombie_d_spread":"zombie_d_impact");});
    al_destroy_path(path);
}

bool FieldVisual::ready(B type) const {
    bool wood=isWooden(type);
    if(isWall(type)) return bool(materials[wood].walls[0]);
    if(isGate(type)) return panels[0] && materials[wood].walls[0];
    return false;
}
int FieldVisual::variant(const Unit& u) const {
    int k=skin(u.type,u.id,seed);
    return k>=0 && sprite(k,0)?k:-1;
}
void FieldVisual::rememberGate(const Map& map,const BuildingManager& buildings,Cell c,Team team) {
    gates.emplace(map.buildingAt(c),gateDirection(map,buildings,c,team));
}
int FieldVisual::gateIndex(const Building& b) const {
    auto it=gates.find(b.id());
    return (it==gates.end()?North:it->second)+(b.blocksMovement()?0:4);
}

// Called after combat and before cleanup. Only copy positions, never retain live pointers.
void FieldVisual::update(const Units& units,const BuildingManager& buildings,const Map& map,double dt) {
    elapsed+=dt;
    corpses.erase(std::remove_if(corpses.begin(),corpses.end(),[&](Corpse& c){
        c.left-=dt; return c.left<=0;
    }),corpses.end());
    ruins.erase(std::remove_if(ruins.begin(),ruins.end(),[&](Ruin& r){
        r.left-=dt; return r.left<=0 || map.buildingAt(Map::worldToCell(r.center));
    }),ruins.end());
    impacts.erase(std::remove_if(impacts.begin(),impacts.end(),[&](Impact& v){
        v.age+=dt; return v.age>=impactTime+spreadTime;
    }),impacts.end());
    for(const auto& u:units.all()) {
        if(u.type==U::Player && playerReady()) {
            if(u.removed) {
                poses.erase(u.id);
                if(u.hp()<=0) corpses.push_back({u.position,-1,playerCorpseTime,playerDirection(u.facing)});
            } else {
                auto& pose=poses.try_emplace(u.id,PlayerPose{u.life.maximum}).first->second;
                if(u.hp()<pose.hp) pose.hurtAt=elapsed;
                pose.hp=u.hp();
                if(u.cooldown()==u.currentWeapon().interval) {
                    pose.shotAt=elapsed;
                    pose.shotDirection=playerDirection(u.facing);
                }
            }
            continue;
        }
        // Combat sets the full interval only on the tick a hit is committed.
        if(u.type==U::BossZombie && boss[0] && shock[0] && u.cooldown()==u.currentWeapon().interval) {
            impacts.push_back({u.position,compassIndex(u.facing),0});
        }
        if(!u.removed || u.hp()>0) continue;
        int k=variant(u);
        if(k>=0) corpses.push_back({u.position,k,k==bossSkin?bossCorpseTime:k==2?heavyCorpseTime:corpseTime});
    }
    for(size_t i=units.firstNewEffect();i<units.effects().size();++i) {
        const auto& v=units.effects()[i];
        if(!v.buildingId || v.kind!=CombatEffect::Death || !ready(v.buildingType)) continue;
        int index=(v.buildingId%2)?RubbleA:RubbleB;
        // A gate leaves only its own tile of debris, never extra pillars.
        ruins.push_back({v.to,isWooden(v.buildingType)?B::WoodWall:B::StoneWall,index,artConfig::debrisSeconds});
    }
    for(auto it=gates.begin();it!=gates.end();) {
        if(!buildings.find(it->first)) it=gates.erase(it);
        else ++it;
    }
}

void FieldVisual::gather(std::vector<RenderItem>& items,const Map& map) const {
    for(size_t i=0;i<impacts.size();++i)
        items.push_back({impacts[i].center.y,RenderItem::Impact,i});
    for(size_t i=0;i<corpses.size();++i)
        items.push_back({corpses[i].center.y,RenderItem::Corpse,i});
    for(size_t i=0;i<ruins.size();++i) {
        const auto& r=ruins[i];
        if(ready(r.type) && !map.buildingAt(Map::worldToCell(r.center)))
            items.push_back({r.center.y,RenderItem::Ruin,i});
    }
}
void FieldVisual::links(std::vector<RenderItem>& items,const Building& b,const BuildingManager& buildings) const {
    auto c=b.footprint().anchor();
    // Only east and south own an edge. Gates connect directly to posts.
    if(buildings.wallAt({c.x+1,c.y},b.team))
        items.push_back({c.y+.5,RenderItem::LinkEW,b.id(),&b});
    if(buildings.wallAt({c.x,c.y+1},b.team))
        items.push_back({c.y+1.,RenderItem::LinkNS,b.id(),&b});
}
void FieldVisual::drawPiece(const Camera& camera,Vec2 center,B type,int index,double alpha) const {
    bool wood=isWooden(type);
    const auto& m=materials[wood];
    if(isWall(type))
        draw(camera,m.walls[index].get(),center,postAnchor[wood],tileReference,alpha);
    else
        drawGate(camera,panels[0].get(),center,wood,index,alpha);
}

void FieldVisual::drawItem(const Camera& camera,const RenderItem& item) const {
    if(item.kind==RenderItem::Impact) {
        const auto& v=impacts[item.id];
        double fade=std::min(1.,(impactTime+spreadTime-v.age)/spreadTime);
        int stage=v.age>=impactTime;
        SpritePlacement pose(camera,v.center,zombieFeet[bossSkin],zombieScale[bossSkin],tileReference);
        auto contact=camera.toWorld(pose.screen(palm[v.direction]));
        draw(camera,shock[stage].get(),contact,impactAnchor[stage],ringPixels/impactWidth,fade);
    } else if(item.kind==RenderItem::Corpse) {
        const auto& c=corpses[item.id];
        if(c.playerDir>=0) {
            int frame=std::clamp(int((playerCorpseTime-c.left)/deathStep),0,3);
            draw(camera,death[c.playerDir*4+frame].get(),c.center,playerFeet,playerReference,c.left/fadeTime);
            return;
        }
        draw(camera,sprite(c.skin,24),c.center,zombieFeet[c.skin],tileReference/zombieScale[c.skin],c.left/fadeTime);
    } else if(item.kind==RenderItem::Ruin) {
        const auto& r=ruins[item.id];
        drawPiece(camera,r.center,r.type,r.index,r.left/fadeTime);
    } else {
        const auto& b=*item.building;
        auto p=b.footprint().center();
        if(item.kind==RenderItem::LinkEW) drawPiece(camera,{p.x+.5,p.y},b.type(),EW);
        else if(item.kind==RenderItem::LinkNS) drawPiece(camera,{p.x,p.y+.5},b.type(),NS);
        else drawPiece(camera,p,b.type(),isGate(b.type())?gateIndex(b):Post);
    }
}

void FieldVisual::preview(const Camera& camera,B type,Cell c,Team team,const Map& map,const BuildingManager& buildings) const {
    Vec2 p=Map::cellCenter(c);
    if(isWall(type)) {
        for(Cell delta:{Cell{-1,0},{1,0},{0,-1},{0,1}}) {
            if(buildings.wallAt({c.x+delta.x,c.y+delta.y},team))
                drawPiece(camera,{p.x+delta.x*.5,p.y+delta.y*.5},type,delta.x?EW:NS,artConfig::previewOpacity);
        }
        drawPiece(camera,p,type,Post,artConfig::previewOpacity);
    } else drawPiece(camera,p,type,gateDirection(map,buildings,c,team),artConfig::previewOpacity);
}
double FieldVisual::barTop(const Camera& camera,const Building& b) const {
    double height=isGate(b.type())?doorHeight+hingeY*camera.groundRatio():postAnchor[isWooden(b.type())].y/tileReference;
    return camera.toScreen(b.footprint().center()).y-camera.pixelsPerTile()*height-5;
}

void FieldVisual::drawPlayer(const Camera& camera,const Unit& u,const BuildingVisual& art) const {
    int dir=playerDirection(u.facing);
    auto it=poses.find(u.id);
    const PlayerPose pose=it==poses.end()?PlayerPose{}:it->second;
    double shot=elapsed-pose.shotAt,hit=elapsed-pose.hurtAt;
    bool flash=shot<artConfig::mgSeconds;
    ALLEGRO_BITMAP* image;
    if(flash || (shot<2*fireStep && hit>=2*hurtStep)) {
        dir=pose.shotDirection;
        image=fire[dir*2+int(shot>=fireStep)].get();
    } else if(hit<2*hurtStep) image=hurt[dir*2+int(hit/hurtStep)].get();
    else if(std::hypot(u.velocity.x,u.velocity.y)>.01) image=walk[dir*4+int(elapsed/walkStep)%4].get();
    else image=idle[dir*3+int(elapsed/idleStep)%3].get();
    draw(camera,image,u.position,playerFeet,playerReference,1);
    if(flash) {
        SpritePlacement p(camera,u.position,playerFeet,1,playerReference);
        art.drawMGFlash(p.screen(playerMuzzle[dir]),p.scale*playerFlashScale,(dir-1)*1.57079633);
    }
}

bool FieldVisual::drawZombie(const Camera& camera,const Unit& u) const {
    int k=variant(u);
    if(k<0) return false;
    int direction=compassIndex(u.facing);
    double attack=k==2?heavyAttackTime:attackTime;
    int frame=k==bossSkin ? bossAttackFrame(u.cooldown(),u.currentWeapon().interval,u.enemy.id!=0,direction)
        : (u.cooldown()>0 && u.currentWeapon().interval-u.cooldown()<attack ? direction+16 : -1);
    if(frame<0) {
        frame=direction;
        double step=k==bossSkin?bossStep:k==2?heavyStep:u.type==U::FastZombie?fastStep:normalStep;
        // Stagger loops without advancing the simulation RNG.
        double phase=(u.id%101)/101.;
        if(std::hypot(u.velocity.x,u.velocity.y)>.01 && std::fmod(elapsed/step+2*phase,2.)>=1) frame+=8;
    }
    draw(camera,sprite(k,frame),u.position,zombieFeet[k],tileReference/zombieScale[k],1);
    return true;
}
