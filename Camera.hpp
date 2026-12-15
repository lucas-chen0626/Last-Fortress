#pragma once
#include "Map.hpp"

class Camera {
public:
    Camera(Vec2 viewportPixels, Vec2 worldSize);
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
    double scale = config::initialScale;
};
