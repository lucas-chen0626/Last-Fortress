#pragma once
#include "Map.hpp"
#include <functional>
#include <optional>
#include <vector>

// Edges are radius-specific; this graph can serve many destinations.
class NavigationGrid {
public:
    using Sweep = std::function<bool(Vec2,Vec2,double)>;
    NavigationGrid(int width,int height,double radius,Sweep test);
    bool refresh(std::uint64_t revision); // Full rebuild when only a version is available.
    bool refresh(const Map& map);
    int index(int x,int y) const { return y*columns+x; }
    Vec2 point(int i) const;
    int neighbor(int i,int direction) const;
    bool clear(Vec2 a,Vec2 b) const { return sweep(a,b,radius); }
    double cost(int direction) const;
    int columns,rows;
    std::vector<unsigned char> walkable,edges;
    double buildMs = 0;
    std::optional<std::uint64_t> revision;
private:
    double radius;
    Sweep sweep;
};

struct Guidance { Vec2 waypoint; double remaining; };

struct FlowSeed { int node; double cost; Vec2 endpoint; };
class FlowField {
public:
    void build(const NavigationGrid& grid,Vec2 destination);
    void build(const NavigationGrid& grid,const std::vector<FlowSeed>& seeds,const NavigationGrid& physical,double multiplier,bool stopAtPhysical=false);
    std::optional<Guidance> attackGuide(const NavigationGrid& grid,const NavigationGrid& physical,Vec2 position,double multiplier) const;
    std::vector<Vec2> endpoints;
    std::optional<Guidance> guide(const NavigationGrid& grid,Vec2 position) const;
    std::optional<Vec2> goal;
    int root = -1;
    std::vector<double> distance;
    std::vector<int> next;
    double buildMs = 0;
};
