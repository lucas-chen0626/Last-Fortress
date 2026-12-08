#pragma once
#include "BuildingManager.hpp"
#include <optional>
#include <vector>

enum class UnitType { baseunit1, baseunit2, baseunit3 };
using UnitId = std::uint64_t;
struct UnitStats {
    const char* name;
    double radius, separation, speed, weight;
    int maxHP;
};
const UnitStats& unitStats(UnitType type);
struct Unit {
    UnitId id;
    UnitType type;
    Vec2 position;
    Vec2 facing{1,0}, velocity{};
    std::optional<Vec2> target;
    bool removed = false;
    // All three templates are player-controllable and invulnerable.
    int hp() const { return unitStats(type).maxHP; }
};

class Units {
public:
    Units(Map& map, BuildingManager& buildings) : map(map), buildings(buildings) {}
    const std::vector<Unit>& all() const { return units; }
    UnitId spawn(UnitType type, Vec2 point);
    void move(UnitId id, Vec2 point);
    void stop(UnitId id);
    void remove(UnitId id);
    void update(double dt);
    void cleanup();
    bool clearPath(Vec2 from, Vec2 to, double radius) const;
    bool canPlace(BuildingType type, Cell anchor) const;
    bool place(BuildingType type, Cell anchor);
    bool toggleGate(BuildingId id);
    bool paint(Cell cell, Terrain value);
private:
    struct Shift { std::size_t index; Vec2 point; };
    using Plan = std::vector<Shift>;
    std::optional<Plan> planChange(Cell anchor,int side,bool displace) const;
    void apply(const Plan& plan);
    Vec2 slide(Vec2 p,Vec2 delta,double radius) const;
    Unit* find(UnitId id);
    Map& map;
    BuildingManager& buildings;
    std::vector<Unit> units;
    UnitId nextId = 1;
};
