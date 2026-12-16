#pragma once
#include "Building.hpp"
#include <tuple>

struct Unit;

// Non-owning references live only from gathering to drawing in the same frame.
struct RenderItem {
    enum Kind { Ground, Wreck, Structure, Actor, Explosion };
    double depth;
    Kind kind;
    std::uint64_t id;
    const Building* building=nullptr;
    const Unit* unit=nullptr;

    bool operator<(const RenderItem& other) const {
        bool raised=kind!=Ground, otherRaised=other.kind!=Ground;
        return std::tie(raised,depth,kind,id)<std::tie(otherRaised,other.depth,other.kind,other.id);
    }
};

// Use the middle of the front row, not the outer edge of the footprint.
inline double buildingDepth(const Footprint& area,double offset=0) {
    return area.anchor().y+area.size()-.5+offset;
}
