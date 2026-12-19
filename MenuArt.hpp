#pragma once
#include "MediaAsset.hpp"
#include "MenuLayout.hpp"
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_primitives.h>
#include <array>
#include <memory>
#include <iostream>
class MenuArt {
    struct Destroy { void operator()(ALLEGRO_BITMAP* p) const { if(p) al_destroy_bitmap(p); } };
    using Bitmap=std::unique_ptr<ALLEGRO_BITMAP,Destroy>;
    std::array<Bitmap,3> images{};
public:
    void load() {
        if(!al_is_image_addon_initialized()) return;
        constexpr const char* files[]={"Menu/title.png","Menu/victory.png","Menu/defeat.png"};
        for(std::size_t i=0;i<images.size();++i) {
            images[i].reset(loadMediaAsset(files[i],al_load_bitmap));
            if(!images[i]) std::cerr<<"Menu image missing: "<<files[i]<<"\n";
        }
    }
    void draw(MenuScreen screen,Vec2 view,Vec2 mouse,ALLEGRO_FONT* font) const {
        MenuLayout layout(view);
        auto* image=images[static_cast<std::size_t>(screen)].get();
        al_clear_to_color(al_map_rgb(12,14,17));
        if(image)
            al_draw_scaled_bitmap(image,0,0,float(al_get_bitmap_width(image)),float(al_get_bitmap_height(image)),
                float(layout.x),float(layout.y),float(layout.imageWidth*layout.scale),float(layout.imageHeight*layout.scale),0);
        else {
            auto label=screen==MenuScreen::Title?"LAST FORTRESS":screen==MenuScreen::Victory?"VICTORY":"DEFEAT";
            al_draw_text(font,al_map_rgb(245,198,113),float(view.x*.5),float(view.y*.25),ALLEGRO_ALIGN_CENTER,label);
        }
        const auto hovered=layout.actionAt(screen,mouse);
        for(auto action:{MenuAction::Start,MenuAction::Exit}) {
            auto box=layout.screenRect(screen,action);
            const float x=float(box.x1),y=float(box.y1),r=float(box.x2),b=float(box.y2);
            if(!image) {
                al_draw_filled_rectangle(x,y,r,b,al_map_rgb(56,62,60));
                al_draw_rectangle(x,y,r,b,al_map_rgb(220,176,96),2);
                const char* name=action==MenuAction::Exit?"EXIT":screen==MenuScreen::Title?"START GAME":screen==MenuScreen::Victory?"PLAY AGAIN":"TRY AGAIN";
                al_draw_text(font,al_map_rgb(255,242,218),(x+r)*.5f,(y+b-al_get_font_line_height(font))*.5f,ALLEGRO_ALIGN_CENTER,name);
            }
            if(hovered==action) {
                al_draw_filled_rectangle(x,y,r,b,al_map_rgba(255,220,128,30));
                al_draw_rectangle(x+1,y+1,r-1,b-1,al_map_rgb(255,224,139),3);
            }
        }
    }
};
