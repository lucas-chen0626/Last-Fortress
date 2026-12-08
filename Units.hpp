#pragma once
#include "BuildingManager.hpp"
#include "FlowField.hpp"
#include <set>
#include <array>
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
    double waitSeconds=-1, stallSeconds=0, bestRemaining=0;
    std::uint64_t checkedRevision=0;
    // All three templates are player-controllable and invulnerable.
    int hp() const { return unitStats(type).maxHP; }
};

class Units {
public:
    Units(Map& map, BuildingManager& buildings) : map(map), buildings(buildings) {}
    const std::vector<Unit>& all() const { return units; }
    UnitId spawn(UnitType type, Vec2 point);
    void move(UnitId id, Vec2 point);
    bool moveGroup(const std::set<UnitId>& ids,Vec2 destination);
    const NavigationGrid& navigation(UnitType type=UnitType::baseunit2) const { return grids[static_cast<size_t>(type)]; }
    const FlowField& activeFlow(UnitType type=UnitType::baseunit2) const { return fields[static_cast<size_t>(type)]; }
    const char* navigationStatus() const { return navStatus; }
    Units(const Units&) = delete;
    Units& operator=(const Units&) = delete;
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
    NavigationGrid makeGrid(UnitType type);
    static constexpr size_t typeCount=static_cast<size_t>(UnitType::baseunit3)+1;
    std::array<NavigationGrid,typeCount> grids{makeGrid(UnitType::baseunit1),
        makeGrid(UnitType::baseunit2),makeGrid(UnitType::baseunit3)};
    std::array<FlowField,typeCount> fields;
    const char* navStatus="No route";
    void refreshNavigation();
    std::optional<Vec2> flowWaypoint(Unit& unit,double dt);
    UnitId nextId = 1;
};
