#pragma once
#include "BuildingManager.hpp"
#include "FlowField.hpp"
#include <set>
#include <array>
#include <optional>
#include <vector>

enum class UnitType { baseunit1, baseunit2, baseunit3, Player };
using UnitId = std::uint64_t;
struct UnitStats {
    const char* name;
    double radius, separation, speed, weight;
    int maxHP;
};
const UnitStats& unitStats(UnitType type);
const Weapon& weapon(UnitType type);
double flowRange(UnitType type);
struct CombatBody {
    TargetId key;
    Team team;
    Vec2 center;
    double size; // Circle radius or square half-side.
    bool incidental;
    double goalCost; // Negative excludes this object from strategic destinations.
    double distanceTo(Vec2 point) const;
};
struct Route {
    UnitType type;
    Team team;
    Order order;
    Vec2 point;
    TargetId object;
    FlowField field;
    std::optional<std::uint64_t> revision;
    std::vector<CombatBody> goals;
    double sampledAt=0;
    std::uint64_t generation=0;
};
struct QueuedOrder { Order order; Vec2 destination; };
struct Unit {
    UnitId id;
    UnitType type;
    Vec2 position;
    Vec2 facing{1,0}, velocity{};
    std::optional<Vec2> target;
    std::vector<QueuedOrder> queuedOrders; // Only the active order owns a route.
    bool removed = false;
    double waitSeconds=-1, stallSeconds=0, bestRemaining=0;
    bool displacedSinceGuide=false;
    void displaceTo(Vec2 point) {
        if(point.x!=position.x || point.y!=position.y) {
            position=point;
            displacedSinceGuide=true;
        }
    }
    std::uint64_t checkedRevision=0;
    Team team=Team::Blue;
    Vitality life;
    std::shared_ptr<Route> route;
    TargetId enemy;
    double cooldown=0;
    BuildingId obstacle=0;
    double hp() const { return life.current; }
};

class Units {
public:
    Units(Map& map, BuildingManager& buildings) : map(map), buildings(buildings) {}
    const std::vector<Unit>& all() const { return units; }
    UnitId spawn(UnitType type, Vec2 point,Team team=Team::Blue);
    void move(UnitId id, Vec2 point);
    bool appendMove(const std::set<UnitId>& ids,Vec2 destination,Order order=Order::Move);
    bool moveGroup(const std::set<UnitId>& ids,Vec2 destination);
    const NavigationGrid& navigation(UnitType type=UnitType::baseunit2) const { return grids[layer(type)]; }
    const FlowField& activeFlow(UnitType type=UnitType::baseunit2,Team team=Team::Blue) const;
    const NavigationGrid& navigation(const Route& r) const;
    const Route* observedRoute(UnitType type,Team team) const;
    bool command(const std::set<UnitId>& ids,Order order,Vec2 point={},TargetId object={});
    const std::vector<CombatEffect>& effects() const { return visuals; }
    const char* navigationStatus() const { return navStatus; }
    Units(const Units&) = delete;
    Units& operator=(const Units&) = delete;
    void stop(UnitId id);
    void remove(UnitId id);
    void update(double dt);
    void cleanup();
    bool clearPath(Vec2 from, Vec2 to, double radius) const;
    bool canPlace(BuildingType type, Cell anchor) const;
    bool place(BuildingType type, Cell anchor,Team team=Team::Blue);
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
    static size_t layer(UnitType t) { return t==UnitType::Player ? 0 : static_cast<size_t>(t); }
    std::map<std::pair<Team,size_t>,NavigationGrid> attackGrids;
    std::vector<std::shared_ptr<Route>> routes;
    std::vector<CombatEffect> visuals;
    double now=0;
    NavigationGrid& graph(const Route& route);
    bool sweepPath(Vec2 a,Vec2 b,double radius,const Team* team,BuildingId* hit=nullptr) const;
    std::vector<CombatBody> bodies() const;
    void refreshNavigation(const std::vector<CombatBody>& scene);
    std::shared_ptr<Route> routeFor(const Unit& unit,Order order,Vec2 point,TargetId object);
    void refreshRoute(Route& route,const std::vector<CombatBody>& scene);
    void resolveCombat(double dt,const std::vector<CombatBody>& scene);
    static void clearOrder(Unit& u);
    static void cancelOrders(Unit& u);
    const char* navStatus="No route";
    std::optional<Vec2> flowWaypoint(Unit& unit,double dt);
    UnitId nextId = 1;
};
