#pragma once
#include "Map.hpp"
#include <cstdint>

enum class BuildingType { Size1, Size2, Size3, Size4, Gate, Trap };
enum class BuildingState { Alive, PendingRemoval };

struct BuildingTemplate {
    int size;
    double maxHP;
    bool blocksMovement;
    bool canToggle;
    void validate() const;
};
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
    Building(BuildingId id, BuildingType type, Cell anchor);
    virtual ~Building() = default;
    virtual void update(double) {}
    Building(const Building&) = delete;
    Building& operator=(const Building&) = delete;
    BuildingId id() const { return identifier; }
    BuildingType type() const { return kind; }
    const Footprint& footprint() const { return area; }
    double maxHP() const { return buildingTemplate(kind).maxHP; }
    double hp() const { return health; }
    bool blocksMovement() const { return blocking; }
    BuildingState state() const { return health > 0 ? BuildingState::Alive : BuildingState::PendingRemoval; }

    bool setBlocking(bool value);
    bool applyDamage(double amount);
    void requestRemoval() { health = 0; }
private:
    BuildingId identifier;
    BuildingType kind;
    Footprint area;
    double health;
    bool blocking;
};
