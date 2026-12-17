#pragma once
#include "Config.hpp"
#include <iosfwd>
#include <functional>
#include <cstdint>
using BuildingId = std::uint64_t;
#include <vector>

struct Vec2 { double x, y; };
struct Cell { int x, y; };
enum class Terrain { Walkable, Blocked };

class Map {
public:
    int width() const { return config::columns; }
    int height() const { return config::rows; }
    Map();
    Map(const Map&) = delete;
    Map& operator=(const Map&) = delete;
    BuildingId buildingAt(Cell c) const;
    bool canBuild(Cell c) const;
    bool terrainWalkable(Cell c) const;
    std::uint64_t walkRevision() const { return revision; }
    // Each consumer can catch up independently, even after missing several revisions.
    std::uint64_t cellWalkRevision(int x,int y) const { return changedAt[y*width()+x]; }
    static Cell worldToCell(Vec2 world);
    static Vec2 cellCenter(Cell cell);
    bool isInside(Cell cell) const;
    bool isWalkable(Cell cell) const;
    bool setTerrain(Cell cell, Terrain value);
    void visitLine(Cell start, Cell end, const std::function<void(Cell)>& visit) const;
    void visitWallLine(Cell start, Cell end, const std::function<void(Cell)>& visit) const;
    void paintLine(Cell start, Cell end, Terrain value);
    void write(std::ostream& out) const;
private:
    friend class BuildingManager;
    struct Occupant { BuildingId id = 0; bool blocks = false; };
    std::vector<Terrain> terrain;
    std::vector<Occupant> occupancy;
    std::vector<std::uint64_t> changedAt;
    void recordWalkChange(Cell anchor,int side);
    std::uint64_t revision = 0;
};
