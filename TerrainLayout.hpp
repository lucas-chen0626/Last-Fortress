#pragma once
#include "Map.hpp"
#include <array>

// One authoritative list for the original terrain and its matching art.
// Source rectangles include a small margin around the actual mountain silhouette.
namespace terrainLayout {
struct Mountain {
    int x,y,w,h;
    const char* file;
    int imageW,imageH;
    int sx,sy,sw,sh;
    bool contains(Cell c) const {
        return c.x>=x && c.x<x+w && c.y>=y && c.y<y+h;
    }
    bool intact(const Map& map) const {
        for(int row=y;row<y+h;++row)
            for(int col=x;col<x+w;++col)
                if(!map.isInside({col,row}) || map.terrainWalkable({col,row})) return false;
        return true;
    }
};
inline constexpr std::array<Mountain,4> mountains{{
    {5,4,8,2,"mountain_8x2.png",690,180,12,13,665,158},
    {16,10,3,8,"mountain_3x8.png",232,410,14,14,205,382},
    {30,26,12,3,"mountain_12x3.png",900,220,16,15,866,189},
    {52,50,4,9,"mountain_4x9.png",406,550,15,14,370,521}
}};
}
