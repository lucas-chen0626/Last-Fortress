#pragma once
#include "Building.hpp"
#include <map>
#include <memory>

class BuildingManager {
public:
    explicit BuildingManager(Map& map) : map_(map) {}
    ~BuildingManager();
    BuildingManager(const BuildingManager&) = delete;
    BuildingManager& operator=(const BuildingManager&) = delete;
    bool godMode() const { return blueImmune; }
    void setGodMode(bool enabled);
    bool wallAt(Cell cell,Team team) const;
    bool hasGateSupports(Cell cell,Team team) const;
    bool canPlace(BuildingType type, Cell anchor) const;
    BuildingId place(BuildingType type, Cell anchor,Team team=Team::Blue);
    Building* find(BuildingId id);
    const Building* find(BuildingId id) const;
    bool toggleGate(BuildingId id);
    bool remove(BuildingId id);
    void update(double seconds);
    void cleanup();
    template<class Visit> void forEachAlive(Visit visit) const {
        for (const auto& entry : objects)
            if (entry.second->state() == BuildingState::Alive)
                visit(static_cast<const Building&>(*entry.second));
    }
private:
    void release(const Building& building);
    bool blueImmune=false;
    Map& map_;
    std::map<BuildingId,std::unique_ptr<Building>> objects;
    BuildingId nextId = 1;
};
