#include "Map.hpp"
#include <algorithm>
#include <cmath>
#include <ostream>

Map::Map() : terrain(width() * height(), Terrain::Walkable), occupancy(terrain.size()), changedAt(terrain.size()) {
    struct Rect { int x, y, w, h; };
    for (Rect r : {Rect{5, 4, 8, 2}, {16, 10, 3, 8}, {30, 26, 12, 3}, {52, 50, 4, 9}}) {
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x)
                setTerrain({x,y}, Terrain::Blocked);
    }
}

Cell Map::worldToCell(Vec2 p) {
    return {static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y))};
}
Vec2 Map::cellCenter(Cell c) { return {c.x + 0.5, c.y + 0.5}; }
bool Map::isInside(Cell c) const {
    return c.x >= 0 && c.y >= 0 && c.x < width() && c.y < height();
}
BuildingId Map::buildingAt(Cell c) const {
    return isInside(c) ? occupancy[c.y * width() + c.x].id : 0;
}
bool Map::canBuild(Cell c) const { return terrainWalkable(c) && !buildingAt(c); }
bool Map::isWalkable(Cell c) const {
    return terrainWalkable(c) && !occupancy[c.y * width() + c.x].blocks;
}
bool Map::terrainWalkable(Cell c) const {
    return isInside(c) && terrain[c.y * width() + c.x] == Terrain::Walkable;
}
void Map::recordWalkChange(Cell a,int side) {
    ++revision;
    for(int y=a.y;y<a.y+side;++y)
        for(int x=a.x;x<a.x+side;++x) changedAt[y*width()+x]=revision;
}

bool Map::setTerrain(Cell c, Terrain value) {
    if (!isInside(c) || (value == Terrain::Blocked && buildingAt(c))) return false;
    if (terrain[c.y * width() + c.x] != value) recordWalkChange(c,1);
    terrain[c.y * width() + c.x] = value;
    return true;
}

void Map::paintLine(Cell start, Cell end, Terrain value) {
    visitLine(start,end,[&](Cell c) { setTerrain(c,value); });
}
void Map::visitLine(Cell start,Cell end,const std::function<void(Cell)>& visit) const {
    if (!isInside(start) || !isInside(end)) return;
    // One sample per cell on the longer axis keeps fast strokes connected.
    int dx = end.x - start.x, dy = end.y - start.y;
    int steps = std::max(std::abs(dx), std::abs(dy));
    visit(start);
    for (int i = 1; i <= steps; ++i) {
        double t = static_cast<double>(i) / steps;
        visit({static_cast<int>(std::lround(start.x + t * dx)),
                    static_cast<int>(std::lround(start.y + t * dy))});
    }
}

void Map::visitWallLine(Cell start,Cell end,const std::function<void(Cell)>& visit) const {
    Cell prev=start;
    visitLine(start,end,[&](Cell c) {
        // Wall sprites join along edges. Choose the same elbow in reverse.
        if(c.x!=prev.x && c.y!=prev.y)
            visit(c.x>prev.x ? Cell{c.x,prev.y} : Cell{prev.x,c.y});
        visit(c);
        prev=c;
    });
}

void Map::write(std::ostream& out) const {
    for (int y = 0; y < height(); ++y) {
        for (int x = 0; x < width(); ++x) out.put(terrainWalkable({x,y}) ? '0' : '1');
        out.put('\n');
    }
}
