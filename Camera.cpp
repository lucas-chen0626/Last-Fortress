#include "Camera.hpp"
#include <algorithm>
#include <cmath>
#include <cassert>

Camera::Camera(Vec2 viewportPixels, Vec2 worldSize,double yScale) : viewport(viewportPixels), bounds(worldSize),ratio(yScale) {
    assert(ratio>0);
    constrain();
}
Vec2 Camera::toScreen(Vec2 p) const { return projectDelta({p.x-origin.x,p.y-origin.y}); }
Vec2 Camera::toWorld(Vec2 p) const { return {p.x/scale + origin.x, p.y/(scale*ratio) + origin.y}; }

void Camera::constrain() {
    auto axis = [](double position, double remaining) {
        return remaining < 0 ? remaining / 2 : std::clamp(position, 0.0, remaining);
    };
    origin.x = axis(origin.x, bounds.x - viewport.x / scale);
    origin.y = axis(origin.y, bounds.y - viewport.y / (scale*ratio));
}
void Camera::resize(Vec2 pixels) {
    if(pixels.x<=0 || pixels.y<=0) return;
    // Keep the world point under the viewport center unless a map edge intervenes.
    origin.x+=(viewport.x-pixels.x)/(2*scale);
    origin.y+=(viewport.y-pixels.y)/(2*scale*ratio);
    viewport=pixels;
    constrain();
}
void Camera::move(Vec2 direction, double seconds) {
    double length = std::hypot(direction.x, direction.y);
    if (length == 0) return;
    origin.x += direction.x / length * config::scrollSpeed * seconds;
    origin.y += direction.y / length * config::scrollSpeed * seconds;
    constrain();
}
void Camera::drag(Vec2 pixels) {
    origin.x += pixels.x * config::dragSensitivity / scale;
    origin.y += pixels.y * config::dragSensitivity / (scale*ratio);
    constrain();
}
void Camera::zoom(Vec2 anchor, double factor) {
    Vec2 before = toWorld(anchor);
    scale = std::clamp(scale * factor, config::minScale, config::maxScale);
    origin = {before.x - anchor.x / scale, before.y - anchor.y / (scale*ratio)};
    constrain();
}
