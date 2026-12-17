#pragma once
#include "Combat.hpp"
#include <cstdint>
#include <iterator>

enum class BuildingType { StoneWall, Size2, Size3, Size4, StoneGate, Trap, Base, Turret,
                          MachineGunTower, CannonTower, FlameTower, PiercingTower,
                          WoodWall, WoodGate, Count,
                          Size1=StoneWall, Wall=StoneWall, Gate=StoneGate, ElectricTrap=Trap };
constexpr bool isWall(BuildingType t) {
    return t==BuildingType::StoneWall || t==BuildingType::WoodWall;
}
constexpr bool isGate(BuildingType t) {
    return t==BuildingType::StoneGate || t==BuildingType::WoodGate;
}
constexpr bool isWooden(BuildingType t) {
    return t==BuildingType::WoodWall || t==BuildingType::WoodGate;
}
static_assert(std::size(balance::buildings)==static_cast<size_t>(BuildingType::Count));
constexpr bool isTower(BuildingType type) {
    return type==BuildingType::Turret || type==BuildingType::MachineGunTower ||
           type==BuildingType::CannonTower || type==BuildingType::FlameTower ||
           type==BuildingType::PiercingTower;
}
enum class BuildingState { Alive, PendingRemoval };

const BuildingTemplate& buildingTemplate(BuildingType type);

class Footprint {
public:
    Footprint(Cell anchor, int size);
    Cell anchor() const { return origin; }
    int size() const { return side; }
    Vec2 center() const;
    template<class Visit> void forEachCell(Visit visit) const {
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x)
                visit(Cell{origin.x + x, origin.y + y});
    }
private:
    Cell origin;
    int side;
};

class Building {
public:
    Building(BuildingId id, BuildingType type, Cell anchor,Team faction=Team::Blue);
    virtual ~Building() = default;
    virtual void update(double) {}
    Building(const Building&) = delete;
    Building& operator=(const Building&) = delete;
    BuildingId id() const { return identifier; }
    BuildingType type() const { return kind; }
    const Footprint& footprint() const { return area; }
    double maxHP() const { return buildingTemplate(kind).maxHP; }
    double hp() const { return life.current; }
    bool blocksMovement() const { return blocking; }
    BuildingState state() const { return life.current > 0 ? BuildingState::Alive : BuildingState::PendingRemoval; }

    bool setBlocking(bool value);
    bool applyDamage(double amount);
    void requestRemoval() { life.current = 0; }
    Team team;
    Vitality life;
    int paidPrice=0; // Map setup, Sandbox and unlimited builds pay zero.
    double cooldown=0;
    TargetId enemy;
    Vec2 facing{1,0};
private:
    BuildingId identifier;
    BuildingType kind;
    Footprint area;
    bool blocking;
};
