#pragma once
#include "Camera.hpp"
#include "HudState.hpp"
#include <allegro5/allegro.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_primitives.h>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>

class HudVisual {
    struct BitmapDeleter {
        void operator()(ALLEGRO_BITMAP* bitmap) const { if(bitmap) al_destroy_bitmap(bitmap); }
    };
    using Bitmap=std::unique_ptr<ALLEGRO_BITMAP,BitmapDeleter>;
    using Frames=std::array<Bitmap,hudConfig::frameCount>;
public:
    void load() {
        if(!al_is_image_addon_initialized()) return;
        loadFrames(warningFrames,"HordeWarning","warning_",432,120);
        loadFrames(healthFrames,"HeroHealth","health_",428,132);
        healthFill.reset(loadImage("HeroHealth","health_fill.png"));
        if(healthFill && (al_get_bitmap_width(healthFill.get())!=255 ||
                         al_get_bitmap_height(healthFill.get())!=48)) healthFill.reset();
    }

    void draw(const Camera& camera,const Survival& match,const Units& units,ALLEGRO_FONT* font,double now) {
        const auto hero=units.player(Team::Blue);
        double dt=lastTime<0 ? 0. : std::max(0.,now-lastTime);
        lastTime=now;
        health.update(hero?hero->id:0,hero?hero->hp():0,hero?hero->life.maximum:0,dt);
        const auto viewport=camera.viewportSize();
        drawHealth(viewport,match,font,now);
        drawWarning(viewport,match,font);
    }
private:
    Frames warningFrames{},healthFrames{};
    Bitmap healthFill;
    HudHealth health;
    double lastTime=-1;

    static ALLEGRO_BITMAP* loadImage(const char* folder,const std::string& file) {
        if(auto* path=al_get_standard_path(ALLEGRO_RESOURCES_PATH)) {
            al_append_path_component(path,"assets");
            al_append_path_component(path,"HUD");
            al_append_path_component(path,folder);
            al_set_path_filename(path,file.c_str());
            auto* bitmap=al_load_bitmap(al_path_cstr(path,ALLEGRO_NATIVE_PATH_SEP));
            al_destroy_path(path);
            if(bitmap) return bitmap;
        }
        std::string local=std::string("assets/HUD/")+folder+"/"+file;
        if(auto* bitmap=al_load_bitmap(local.c_str())) return bitmap;
        local="../"+local; // Running the EXE from build/ without copied art.
        return al_load_bitmap(local.c_str());
    }
    static void loadFrames(Frames& frames,const char* folder,const char* prefix,int width,int height) {
        for(std::size_t i=0;i<frames.size();++i) {
            const auto file=std::string(prefix)+"0"+std::to_string(i)+".png";
            frames[i].reset(loadImage(folder,file));
            if(!frames[i] || al_get_bitmap_width(frames[i].get())!=width ||
                             al_get_bitmap_height(frames[i].get())!=height) {
                for(auto& frame:frames) frame.reset();
                std::cerr<<"HUD "<<folder<<" missing/invalid; using geometric fallback\n";
                return;
            }
        }
    }
    void drawHealth(Vec2 viewport,const Survival& match,ALLEGRO_FONT* font,double now) const {
        // Bottom-left, above the existing survival clock/console.
        const float scale=std::min(.94f,float(viewport.x)/680.f);
        const float x=12.f,y=float(viewport.y)-69.f-132.f*scale;
        const float w=428.f*scale,h=132.f*scale;
        auto* image=healthFrames[hudFrame(now)].get();
        if(image) al_draw_scaled_bitmap(image,0,0,428,132,x,y,w,h,0);
        else {
            al_draw_filled_rectangle(x,y+15*scale,x+w,y+h-15*scale,al_map_rgba(24,24,29,230));
            al_draw_rectangle(x,y+15*scale,x+w,y+h-15*scale,al_map_rgb(178,70,68),2);
            al_draw_text(font,al_map_rgb(255,110,100),x+65*scale,y+56*scale,ALLEGRO_ALIGN_CENTER,"HP");
        }
        const float left=x+134.f*scale,top=y+43.f*scale;
        const float gaugeWidth=255.f*scale,gaugeHeight=48.f*scale;
        al_draw_filled_rectangle(left,top,left+gaugeWidth,top+gaugeHeight,al_map_rgb(25,19,23));
        const float trailW=gaugeWidth*float(health.trailRatio());
        if(trailW>0) al_draw_filled_rectangle(left,top,left+trailW,top+gaugeHeight,al_map_rgb(226,158,67));
        const float amount=float(health.ratio());
        if(amount>0) {
            if(healthFill)
                al_draw_scaled_bitmap(healthFill.get(),0,0,255.f*amount,48,left,top,gaugeWidth*amount,gaugeHeight,0);
            else al_draw_filled_rectangle(left,top,left+gaugeWidth*amount,top+gaugeHeight,al_map_rgb(220,52,55));
        }
        if(health.low()) {
            const float pulse=.5f+.5f*float(std::sin(now*12));
            al_draw_rectangle(x+3*scale,y+3*scale,x+w-3*scale,y+h-3*scale,
                              al_map_rgba_f(.95f*pulse,.12f*pulse,.12f*pulse,pulse),2);
        }
        const float center=left+gaugeWidth*.5f,baseline=top+gaugeHeight*.5f-al_get_font_line_height(font)*.5f;
        auto white=al_map_rgb(255,247,237);
        if(health.alive()) {
            al_draw_textf(font,al_map_rgb(25,10,10),center+1,baseline+1,ALLEGRO_ALIGN_CENTER,"HP %.0f / %.0f",health.hp(),health.maximum());
            al_draw_textf(font,white,center,baseline,ALLEGRO_ALIGN_CENTER,"HP %.0f / %.0f",health.hp(),health.maximum());
        } else if(!match.settled() && match.respawnRemaining()>0) {
            al_draw_textf(font,white,center,baseline,ALLEGRO_ALIGN_CENTER,"RESPAWN IN %ds",int(std::ceil(match.respawnRemaining())));
        } else {
            al_draw_text(font,white,center,baseline,ALLEGRO_ALIGN_CENTER,match.settled()?"HERO DOWN":"WAITING TO RESPAWN");
        }
    }
    void drawWarning(Vec2 viewport,const Survival& match,ALLEGRO_FONT* font) const {
        auto warning=hudWaveWarning(match);
        if(warning.phase==WaveWarning::Phase::Hidden) return;
        const float width=std::min({500.f,float(viewport.x)-24.f,(float(viewport.y)-50.f)*432.f/120.f});
        const float height=width*120.f/432.f;
        const float x=(float(viewport.x)-width)*.5f,y=80.f;
        auto* image=warningFrames[hudFrame(warning.animationTime)].get();
        if(image) al_draw_scaled_bitmap(image,0,0,432,120,x,y,width,height,0);
        else {
            al_draw_filled_rectangle(x,y,x+width,y+height,al_map_rgba(100,15,18,170));
            al_draw_rectangle(x,y,x+width,y+height,al_map_rgb(255,90,60),3);
            al_draw_text(font,al_map_rgb(255,230,70),x+width*.5f,y+height*.4f,ALLEGRO_ALIGN_CENTER,"HORDE INCOMING");
        }
        const float center=x+width*.5f;
        const float labelY=y+height+4;
        al_draw_filled_rectangle(center-104,labelY,center+104,labelY+18,al_map_rgba(20,10,12,200));
        if(warning.phase==WaveWarning::Phase::Incoming)
            al_draw_textf(font,al_map_rgb(255,222,100),center,labelY+5,ALLEGRO_ALIGN_CENTER,
                          "WAVE %d IN %d SECONDS",warning.wave,int(std::ceil(warning.seconds)));
        else al_draw_textf(font,al_map_rgb(255,170,100),center,labelY+5,ALLEGRO_ALIGN_CENTER,"WAVE %d HAS ARRIVED!",warning.wave);
    }
};
