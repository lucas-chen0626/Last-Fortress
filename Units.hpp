#pragma once
#include "BuildingManager.hpp"
#include "Economy.hpp"
#include "CardSystem.hpp"
#include "ShopSystem.hpp"
#include "SoundCue.hpp"
#include "FlowField.hpp"
#include <set>
#include <random>
#include <array>
#include <optional>
#include <vector>

enum class UnitType { baseunit1, baseunit2, baseunit3, Player,
                      NormalZombie, FastZombie, HeavyZombie, BossZombie, Count };
static_assert(std::size(balance::units)==static_cast<size_t>(UnitType::Count));
using UnitId = std::uint64_t;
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
    double radius; // Shared by all templates with the same navigation requirements.
    Team team;
    Order order;
    Vec2 point;
    TargetId object;
    double goalRange=0; // Only Attack and Siege generate endpoints using attack reach.
    FlowField field;
    std::optional<std::uint64_t> revision;
    std::vector<CombatBody> goals;
    double sampledAt=0;
    std::uint64_t generation=0;
    bool keepWarm=false;
};
struct QueuedOrder { Order order; Vec2 destination; };
enum class Behavior { Horde, Wander };
struct WanderState {
    Vec2 home;
    std::minstd_rand random;
    double moveLeft=0, turnLeft=0, stalled=0;
};
struct BurnState {
    double remaining=0, untilTick=1, damage=0;
    Team attacker=Team::Blue;
};
struct Unit {
    BurnState burn;
    std::optional<WanderState> wander;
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
    std::vector<Weapon> loadout; // Only Players copy the templates at spawn.
    size_t weaponSlot=0;
    std::array<double,std::size(balance::playerWeapons)> cooldowns{}; // NPCs only use slot 0.
    double shopRangeMultiplier=1.;
    Weapon currentWeapon() const {
        return type==UnitType::Player ? shopConfig::scaleRange(loadout[weaponSlot],shopRangeMultiplier) : weapon(type);
    }
    double currentFlowRange() const {
        return type==UnitType::Player ? currentWeapon().range : flowRange(type);
    }
    double cooldown() const { return cooldowns[weaponSlot]; }
    BuildingId obstacle=0;
    double hp() const { return life.current; }
};

class Units {
public:
    Units(Map& map, BuildingManager& buildings) : map(map), buildings(buildings) {}
    const std::vector<Unit>& all() const { return units; }
    UnitId spawn(UnitType type, Vec2 point,Team team=Team::Blue,Behavior behavior=Behavior::Horde);
    Economy economy;
    CardSystem cards;
    ShopSystem shop;
    bool buyShopItem(ShopItem item);
    Weapon buildingWeapon(const Building& b) const {
        auto attack=buildingTemplate(b.type()).weapon;
        if(b.team==Team::Blue && isTower(b.type())) {
            attack.damage*=1+shopConfig::towerDamage*shop.level(ShopItem::TowerDamage);
            attack=shopConfig::scaleRange(attack,1+shopConfig::towerRange*shop.level(ShopItem::TowerRange));
        }
        return attack;
    }
    double heroRangeMultiplier() const { return 1+shopConfig::heroRange*shop.level(ShopItem::HeroRange); }
    std::size_t cardWeaponSlot() const;
    bool chooseCard(std::size_t index);
    void beginSurvival();
    const Building* survivalBase() const { return buildings.find(baseId); }
    bool respawnPlayer(int searchRings);
    bool godMode() const { return buildings.godMode(); }
    void setGodMode(bool enabled);
    bool setKillReward(UnitId id,int amount);
    bool demolish(BuildingId id,Team team);
    // Drain once per team. Combat kills only, independent of cleanup.
    std::uint64_t takeKillRewards(Team team);
    void move(UnitId id, Vec2 point);
    bool appendMove(const std::set<UnitId>& ids,Vec2 destination,Order order=Order::Move);
    bool moveGroup(const std::set<UnitId>& ids,Vec2 destination);
    const NavigationGrid& navigation(UnitType type=UnitType::baseunit2) const { return grids[layer(unitStats(type).radius)]; }
    const FlowField& activeFlow(UnitType type=UnitType::baseunit2,Team team=Team::Blue) const;
    const NavigationGrid& navigation(const Route& r) const;
    const Route* observedRoute(UnitType type,Team team) const;
    bool command(const std::set<UnitId>& ids,Order order,Vec2 point={},TargetId object={});
    const std::vector<CombatEffect>& effects() const { return visuals; }
    const std::vector<SoundCue>& soundCues() const { return soundEvents; }
    size_t firstNewEffect() const { return newEffectIndex; }
    const char* navigationStatus() const { return navStatus; }
    Units(const Units&) = delete;
    Units& operator=(const Units&) = delete;
    void prepareSiege(Team team);
    void stop(UnitId id);
    void remove(UnitId id);
    void update(double dt);
    void cleanup();
    bool clearPath(Vec2 from, Vec2 to, double radius) const;
    bool canPlace(BuildingType type, Cell anchor,Team team=Team::Blue) const;
    bool place(BuildingType type, Cell anchor,Team team=Team::Blue);
    bool toggleGate(BuildingId id);
    enum class GateResult { Done, NoPlayer, Blocked };
    GateResult setPlayerGates(Team team,bool open);
    const Unit* player(Team team) const;
    bool setPlayerWeaponShape(UnitId id,size_t slot,DamageShape shape);
    bool switchWeapon(Team team,size_t slot);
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
    BuildingId baseId=0;
    struct PlayerProgress {
        Vitality life;
        std::vector<Weapon> loadout;
        size_t slot;
    };
    std::optional<PlayerProgress> deadPlayer;
    std::vector<Unit> units;
    // Scratch indices, rebuilt after active movement and valid only for this tick.
    std::vector<size_t> pushHeads, pushNext;
    std::vector<std::vector<size_t>> pushNeighbors;
    void collectPushNeighbors(double maxTravel);
    NavigationGrid makeGrid(double radius);
    std::array<NavigationGrid,3> grids{makeGrid(balance::small),makeGrid(balance::medium),makeGrid(balance::large)};
    static size_t layer(double radius) {
        return radius==balance::small ? 0 : radius==balance::medium ? 1 : 2;
    }
    std::map<std::pair<Team,size_t>,NavigationGrid> attackGrids;
    std::vector<std::shared_ptr<Route>> routes;
    void applyShopHero(Vitality& life);
    void applyShopHeroRange(Unit& u);
    void applyShopBuilding(Building& building);
    std::array<double,3> shopCooldowns{};
    std::array<double,3> skillCooldowns{}; // Beam, Ring, Wave
    struct TravellingWave {
        Vec2 origin,facing;
        double range,age,width;
        std::vector<TargetId> hit;
    };
    std::vector<TravellingWave> travellingWaves;
    std::vector<CombatEffect> visuals;
    std::vector<SoundCue> soundEvents;
    size_t newEffectIndex=0;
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
    void wanderStep(Unit& u,double dt);
    std::array<std::uint64_t,2> pendingRewards{};
    UnitId nextId = 1;
};
