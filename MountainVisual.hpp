#pragma once
#include "Camera.hpp"
#include "TerrainLayout.hpp"
#include "MediaAsset.hpp"
#include <allegro5/allegro_image.h>
#include <algorithm>
#include <array>
#include <iostream>
#include <memory>

class MountainVisual {
    struct Destroy {
        void operator()(ALLEGRO_BITMAP* bitmap) const {
            if(bitmap) al_destroy_bitmap(bitmap);
        }
    };
    using Bitmap=std::unique_ptr<ALLEGRO_BITMAP,Destroy>;
    static constexpr std::size_t count=terrainLayout::mountains.size();
    std::array<Bitmap,count> textures{};
    std::array<bool,count> active{};
public:
    void load() {
        if(!al_is_image_addon_initialized()) return;
        for(std::size_t i=0;i<count;++i) {
            const auto& m=terrainLayout::mountains[i];
            textures[i].reset(loadMediaAsset(std::string("Mountains/")+m.file,al_load_bitmap));
            auto* bitmap=textures[i].get();
            if(!bitmap || al_get_bitmap_width(bitmap)!=m.imageW || al_get_bitmap_height(bitmap)!=m.imageH) {
                std::cerr<<"Mountain texture missing or wrong dimensions: "<<m.file<<"\n";
                textures[i].reset();
            }
        }
    }

    // If terrain is edited in the sandbox, hide the affected whole sprite.
    // Remaining blocked cells continue using the original geometry overlay.
    void prepare(const Map& map,bool showSprites) {
        for(std::size_t i=0;i<count;++i)
            active[i]=showSprites && textures[i] && terrainLayout::mountains[i].intact(map);
    }
    bool visible(std::size_t i) const { return i<count && active[i]; }
    bool covers(Cell cell) const {
        for(std::size_t i=0;i<count;++i)
            if(active[i] && terrainLayout::mountains[i].contains(cell)) return true;
        return false;
    }
    void draw(const Camera& camera,std::size_t i) const {
        if(!visible(i)) return;
        const auto& m=terrainLayout::mountains[i];
        auto topLeft=camera.toScreen({double(m.x),double(m.y)});
        auto bottomRight=camera.toScreen({double(m.x+m.w),double(m.y+m.h)});
        const double width=bottomRight.x-topLeft.x;
        const double groundHeight=bottomRight.y-topLeft.y;
        const double naturalHeight=width*m.sh/m.sw;
        // Keep the bottom edge attached to the footprint. The rocky top may
        // rise above the ground plane, just as buildings and actors do.
        const double height=std::max(naturalHeight,groundHeight+.45*camera.pixelsPerTile());
        const double top=bottomRight.y-height;
        const auto viewport=camera.viewportSize();
        if(bottomRight.x<=0 || bottomRight.y<=0 || topLeft.x>=viewport.x || top>=viewport.y) return;
        al_draw_scaled_bitmap(textures[i].get(),
            float(m.sx),float(m.sy),float(m.sw),float(m.sh),
            float(topLeft.x),float(top),float(width),float(height),0);
    }
};
