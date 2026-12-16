#pragma once
#include "Map.hpp"

class Camera {
public:
    Camera(Vec2 viewportPixels, Vec2 worldSize,double yScale=config::groundYScale);
    double pixelsPerTile() const { return scale; }
    double groundRatio() const { return ratio; }
    Vec2 projectDelta(Vec2 d) const { return {d.x*scale,d.y*scale*ratio}; }
    Vec2 toScreen(Vec2 world) const;
    Vec2 toWorld(Vec2 screen) const;
    Vec2 viewportSize() const { return viewport; }
    void resize(Vec2 pixels);
    void move(Vec2 direction, double seconds);
    void drag(Vec2 pixels);
    void zoom(Vec2 anchorPixels, double factor);
private:
    void constrain();
    Vec2 viewport, bounds, origin{0,0};
    double ratio;
    double scale = config::initialScale;
};

// Project the ground once. All pixels of an upright sprite, including its
// attachments, use one uniform zoom independent of ground foreshortening.
struct SpritePlacement {
    Vec2 ground,anchor;
    double scale;
    SpritePlacement(const Camera& camera,Vec2 world,Vec2 anchorPx,double widthTiles,double widthPx)
        : ground(camera.toScreen(world)),anchor(anchorPx),scale(camera.pixelsPerTile()*widthTiles/widthPx) {}
    Vec2 screen(Vec2 px) const {
        return {ground.x+(px.x-anchor.x)*scale,ground.y+(px.y-anchor.y)*scale};
    }
};
