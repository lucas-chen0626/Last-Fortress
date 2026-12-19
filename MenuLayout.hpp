#pragma once
#include "Map.hpp"
#include <algorithm>
enum class MenuScreen { Title, Victory, Defeat };
enum class MenuAction { None, Start, Exit };
struct MenuRect {
    double x1,y1,x2,y2;
    bool contains(Vec2 p) const { return p.x>=x1 && p.x<=x2 && p.y>=y1 && p.y<=y2; }
};
struct MenuLayout {
    static constexpr double imageWidth=1672,imageHeight=941;
    double scale,x,y;
    explicit MenuLayout(Vec2 view) {
        scale=std::max(.001,std::min(view.x/imageWidth,view.y/imageHeight));
        x=(view.x-imageWidth*scale)*.5; y=(view.y-imageHeight*scale)*.5;
    }
    static MenuRect button(MenuScreen screen,MenuAction action) {
        const bool start=action==MenuAction::Start;
        switch(screen) {
        case MenuScreen::Victory: return start?MenuRect{110,456,570,560}:MenuRect{110,590,570,694};
        case MenuScreen::Defeat: return start?MenuRect{65,509,540,636}:MenuRect{65,669,540,795};
        default: return start?MenuRect{54,442,584,552}:MenuRect{54,579,584,690};
        }
    }
    MenuRect screenRect(MenuScreen screen,MenuAction action) const {
        auto r=button(screen,action);
        return {x+r.x1*scale,y+r.y1*scale,x+r.x2*scale,y+r.y2*scale};
    }
    MenuAction actionAt(MenuScreen screen,Vec2 point) const {
        if(screenRect(screen,MenuAction::Start).contains(point)) return MenuAction::Start;
        if(screenRect(screen,MenuAction::Exit).contains(point)) return MenuAction::Exit;
        return MenuAction::None;
    }
};
