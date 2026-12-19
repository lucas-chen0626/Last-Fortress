#pragma once
#include "Camera.hpp"
#include "Units.hpp"
#include <allegro5/allegro.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_primitives.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>

// Player card VFX only. Units::resolveCombat remains the authority for hits.
class CardVisual {
public:
    void load() {
        if(!al_is_image_addon_initialized()) return;
        for(std::size_t i=0;i<waveFrames.size();++i) {
            const auto file="arc_0"+std::to_string(i)+".png";
            waveFrames[i].reset(loadFrame("07_wave",file));
            if(!waveFrames[i]) {
                for(auto& frame:waveFrames) frame.reset();
                std::cerr<<"Wave arc frames missing; using animated arc fallback\n";
                break;
            }
        }
        for(std::size_t i=0;i<names.size();++i) {
            if(i==index(CardFx::Wave)) continue; // Arc animation has its own eight frames.
            bool ok=true;
            for(std::size_t f=0;f<4;++f) {
                const std::string file="frame_0"+std::to_string(f+1)+".png";
                auto& slot=frames[i][f];
                // Prefer resources next to the built exe; also allow running
                // from the project root if the assets are there.
                slot.reset(loadFrame(names[i],file));
                if(!slot || al_get_bitmap_width(slot.get())!=443 || al_get_bitmap_height(slot.get())!=443) {
                    ok=false;
                    break;
                }
            }
            if(!ok) {
                for(auto& frame:frames[i]) frame.reset();
                std::cerr<<"Card effect "<<names[i]<<" missing/invalid; using geometric fallback\n";
            }
        }
    }

    bool drawEffect(const Camera& camera,const CombatEffect& e) const {
        // The single group sprite substitutes for these underlying per-ray visuals.
        // Leave old debug markers intact if this particular asset pack is missing.
        if(e.cardFx==CardFx::MultiRay) return ready(CardFx::MultiShot);
        if(e.cardFx==CardFx::RingRay) return ready(CardFx::Ring);
        if(e.cardFx==CardFx::WaveRay) return ready(CardFx::Wave);
        // The continuously drawn status sprite substitutes for the old burn tick marker.
        if(e.cardFx==CardFx::Burn) return ready(CardFx::Burn);
        if(!ready(e.cardFx) || e.fxDuration<=0) return false;
        const double elapsed=std::clamp(e.fxDuration-e.time,0.,e.fxDuration);
        const auto frame=static_cast<std::size_t>(std::min(3,int(elapsed/e.fxDuration*4)));
        auto* image=frames[index(e.cardFx)][frame].get();
        switch(e.cardFx) {
        case CardFx::Beam:
            directional(camera,image,e.from,e.to,std::max(.5,e.fxWidth),31,387,230,132);
            return true;
        case CardFx::MultiShot:
            directional(camera,image,e.from,e.to,e.fxWidth,36,369,224,220);
            return true;
        case CardFx::Pierce:
            directional(camera,image,e.from,e.to,e.fxWidth,28,388,230,100);
            return true;
        case CardFx::Ricochet: {
            // The hit chain has arbitrary bends. Each genuine segment gets
            // its own animated purple spark trail, rather than faking the targets.
            auto a=camera.toScreen(e.from), b=camera.toScreen(e.to);
            al_draw_line(float(a.x),float(a.y),float(b.x),float(b.y),al_map_rgb(214,146,255),1.5f);
            directional(camera,image,e.from,e.to,e.fxWidth,32,379,210,154);
            return true;
        }
        case CardFx::Ring:
            ground(camera,image,e.from,e.fxWidth,221,215,374);
            return true;
        case CardFx::Wave:
            directional(camera,image,e.from,e.to,e.fxWidth,21,400,234,146);
            return true;
        case CardFx::Explosion:
            ground(camera,image,e.to,2*e.radius,221,217,378);
            return true;
        default: return false;
        }
    }

    // Render the travelling arc in world space, not a stretched projectile line.
    void drawWaveFront(const Camera& camera,const CombatEffect& e,bool sprites) const {
        const double elapsed=e.fxDuration-e.time; // Negative means still queued.
        if(elapsed<0 || e.fxDuration<=0) return;
        const double dx=e.to.x-e.from.x,dy=e.to.y-e.from.y,range=std::hypot(dx,dy);
        if(range<1e-8) return;
        const double ux=dx/range,uy=dy/range;
        const double radius=range*std::clamp(elapsed/e.fxDuration,0.,1.);
        const double angle=cardConfig::waveAngleDegrees*3.141592653589793/360.;
        const double halfWidth=radius*std::sin(angle);
        const double thickness=std::max(.12,e.fxWidth*.85);
        auto world=[&](double forward,double side) {
            return Vec2{e.from.x+ux*forward-uy*side,e.from.y+uy*forward+ux*side};
        };
        if(sprites && waveFrames[0] && radius>.25) {
            const auto index=static_cast<std::size_t>(std::min(7,int(elapsed/e.fxDuration*8)));
            auto* image=waveFrames[index].get();
            const float iw=float(al_get_bitmap_width(image)),ih=float(al_get_bitmap_height(image));
            const double back=radius*std::cos(angle)-thickness*.5;
            const double front=radius+thickness*.5;
            const double side=halfWidth+thickness*.4;
            const Vec2 corners[]={world(back,-side),world(front,-side),world(back,side),world(front,side)};
            ALLEGRO_VERTEX vertices[4]{};
            for(int i=0;i<4;++i) {
                const auto point=camera.toScreen(corners[i]);
                vertices[i].x=float(point.x); vertices[i].y=float(point.y); vertices[i].z=0;
                vertices[i].u=(i%2)?iw:0.f; vertices[i].v=(i>=2)?ih:0.f;
                vertices[i].color=al_map_rgb(255,255,255);
            }
            al_draw_prim(vertices,nullptr,image,0,4,ALLEGRO_PRIM_TRIANGLE_STRIP);
            return;
        }
        // Same geometric arc if the PNGs are missing or sprites are disabled.
        const float lineWidth=std::max(2.f,float(camera.pixelsPerTile()*thickness));
        Vec2 previous=camera.toScreen(world(radius*std::cos(-angle),radius*std::sin(-angle)));
        for(int i=1;i<=24;++i) {
            const double a=-angle+2*angle*i/24.;
            const Vec2 next=camera.toScreen(world(radius*std::cos(a),radius*std::sin(a)));
            al_draw_line(float(previous.x),float(previous.y),float(next.x),float(next.y),al_map_rgba(161,88,255,130),lineWidth);
            al_draw_line(float(previous.x),float(previous.y),float(next.x),float(next.y),al_map_rgb(230,207,255),std::max(1.f,lineWidth*.22f));
            previous=next;
        }
    }

    void drawBurning(const Camera& camera,const Units& units,double simulationSeconds) const {
        for(const auto& u:units.all()) if(!u.removed && u.burn.remaining>0) {
            const double radius=unitStats(u.type).radius;
            const double height=std::max(1.25,2*radius*1.35);
            auto foot=camera.toScreen(u.position);
            if(!ready(CardFx::Burn)) {
                // Continuous status fallback when a texture is absent.
                const float r=float(camera.pixelsPerTile()*radius*1.2);
                al_draw_ellipse(float(foot.x),float(foot.y),r,r*float(camera.groundRatio()),al_map_rgb(255,120,25),2);
                continue;
            }
            // Four-frame loop. Offset phases so different zombies do not flicker in sync.
            const double phase=std::fmod(simulationSeconds+double(u.id%4)*.12,.48);
            auto k=static_cast<std::size_t>(std::clamp(int(phase/.12),0,3));
            auto* image=frames[index(CardFx::Burn)][k].get();
            // Upright (world Y projection applies only to the foot, not flame height).
            const float scale=float(camera.pixelsPerTile()*height/266.);
            al_draw_scaled_bitmap(image,0,0,443,443,float(foot.x)-221*scale,float(foot.y)-324*scale,
                                  443*scale,443*scale,0);
        }
    }
private:
    struct Destroy { void operator()(ALLEGRO_BITMAP* b) const { if(b) al_destroy_bitmap(b); } };
    using Bitmap=std::unique_ptr<ALLEGRO_BITMAP,Destroy>;
    inline static constexpr std::array<const char*,8> names={
        "01_beam","02_multishot","03_pierce","04_explosion",
        "05_ricochet","06_ring","07_wave","08_burn"};
    std::array<std::array<Bitmap,4>,8> frames{};
    std::array<Bitmap,8> waveFrames{};
    static std::size_t index(CardFx k) { return static_cast<std::size_t>(k)-1; }
    bool ready(CardFx k) const {
        return k>=CardFx::Beam && k<=CardFx::Burn && bool(frames[index(k)][0]);
    }
    static ALLEGRO_BITMAP* loadFrame(const char* name,const std::string& file) {
        // Both layouts are accepted, including extracting the ZIP directly into assets.
        for(bool nested:{true,false}) {
            auto path=al_get_standard_path(ALLEGRO_RESOURCES_PATH);
            if(path) {
                al_append_path_component(path,"assets");
                if(nested) al_append_path_component(path,"LastFortress_CardEffects");
                al_append_path_component(path,"animations");
                al_append_path_component(path,name);
                al_set_path_filename(path,file.c_str());
                auto* bitmap=al_load_bitmap(al_path_cstr(path,ALLEGRO_NATIVE_PATH_SEP));
                al_destroy_path(path);
                if(bitmap) return bitmap;
            }
            const std::string local=std::string("assets/")+(nested?"LastFortress_CardEffects/":"")+
                "animations/"+name+"/"+file;
            if(auto* bitmap=al_load_bitmap(local.c_str())) return bitmap;
        }
        return nullptr;
    }
    // Project a textured rectangle from world coordinates into the same
    // flattened ground plane used by the original game's damage outlines.
    template<class Transform>
    static void quad(const Camera& camera,ALLEGRO_BITMAP* bitmap,Transform world) {
        constexpr float uv[4][2]={{0,0},{443,0},{0,443},{443,443}};
        ALLEGRO_VERTEX v[4]{};
        for(int i=0;i<4;++i) {
            auto p=camera.toScreen(world(uv[i][0],uv[i][1]));
            v[i].x=float(p.x); v[i].y=float(p.y); v[i].z=0;
            v[i].u=uv[i][0]; v[i].v=uv[i][1]; v[i].color=al_map_rgb(255,255,255);
        }
        al_draw_prim(v,nullptr,bitmap,0,4,ALLEGRO_PRIM_TRIANGLE_STRIP);
    }
    static void directional(const Camera& camera,ALLEGRO_BITMAP* bitmap,Vec2 from,Vec2 to,
                            double width,double x0,double xSpan,double y0,double ySpan) {
        const double dx=to.x-from.x,dy=to.y-from.y,len=std::hypot(dx,dy);
        if(len<1e-8 || !(width>0)) return;
        const double ux=dx/len,uy=dy/len;
        quad(camera,bitmap,[&](double x,double y) {
            const double forward=(x-x0)*len/xSpan;
            const double side=(y-y0)*width/ySpan;
            return Vec2{from.x+ux*forward-uy*side,from.y+uy*forward+ux*side};
        });
    }
    static void ground(const Camera& camera,ALLEGRO_BITMAP* bitmap,Vec2 center,
                       double diameter,double x0,double y0,double span) {
        if(!(diameter>0)) return;
        quad(camera,bitmap,[&](double x,double y) {
            return Vec2{center.x+(x-x0)*diameter/span,center.y+(y-y0)*diameter/span};
        });
    }
};
