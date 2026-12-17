#include "BuildingManager.hpp"

void BuildingManager::setGodMode(bool enabled) {
    if(blueImmune==enabled) return;
    blueImmune=enabled;
    for(auto& entry:objects) {
        auto& b=*entry.second;
        if(b.team!=Team::Blue || b.state()!=BuildingState::Alive) continue;
        b.life.invincible=enabled;
        // Siege paths cannot pass through indestructible blockers.
        if(b.blocksMovement()) map_.recordWalkChange(b.footprint().anchor(),b.footprint().size());
    }
}

bool BuildingManager::wallAt(Cell c,Team team) const {
    auto b=find(map_.buildingAt(c));
    return b && isWall(b->type()) && b->team==team;
}
bool BuildingManager::hasGateSupports(Cell c,Team team) const {
    if(!map_.isInside(c)) return false;
    return (wallAt({c.x-1,c.y},team) && wallAt({c.x+1,c.y},team)) ||
           (wallAt({c.x,c.y-1},team) && wallAt({c.x,c.y+1},team));
}
bool BuildingManager::canPlace(BuildingType type, Cell a) const {
    if (type < BuildingType::Size1 || type >= BuildingType::Count || !map_.isInside(a)) return false;
    int side = buildingTemplate(type).size;
    if (side > map_.width()-a.x || side > map_.height()-a.y) return false;
    bool valid = true;
    Footprint(a,side).forEachCell([&](Cell c) { if (!map_.canBuild(c)) valid = false; });
    return valid;
}
BuildingId BuildingManager::place(BuildingType type, Cell a,Team team) {
    if (!nextId || !canPlace(type,a)) return 0;
    auto building = std::make_unique<Building>(nextId,type,a,team);
    auto& b = *building;
    if(team==Team::Blue && blueImmune) b.life.invincible=true;
    objects.emplace(nextId,std::move(building));
    // All remaining writes are bounded and allocation-free.
    b.footprint().forEachCell([&](Cell c) {
        map_.occupancy[c.y*map_.width()+c.x] = {b.id(),b.blocksMovement()};
    });
    if (b.blocksMovement()) map_.recordWalkChange(b.footprint().anchor(),b.footprint().size());
    return nextId++; // Unsigned wrap leaves zero as a permanent exhausted sentinel.
}
const Building* BuildingManager::find(BuildingId id) const {
    auto it = objects.find(id);
    if (it == objects.end() || it->second->state()!=BuildingState::Alive) return nullptr;
    return it->second.get();
}
Building* BuildingManager::find(BuildingId id) {
    return const_cast<Building*>(static_cast<const BuildingManager&>(*this).find(id));
}
bool BuildingManager::toggleGate(BuildingId id) {
    auto it = objects.find(id);
    if (it == objects.end()) return false;
    auto& b = *it->second;
    if (!b.setBlocking(!b.blocksMovement())) return false;
    b.footprint().forEachCell([&](Cell c) {
        map_.occupancy[c.y*map_.width()+c.x].blocks = b.blocksMovement();
    });
    map_.recordWalkChange(b.footprint().anchor(),b.footprint().size());
    return true;
}
bool BuildingManager::remove(BuildingId id) {
    auto it = objects.find(id);
    if (it == objects.end() || it->second->state()!=BuildingState::Alive) return false;
    it->second->requestRemoval();
    return true;
}
void BuildingManager::release(const Building& b) {
    b.footprint().forEachCell([&](Cell c) {
        auto& occupant = map_.occupancy[c.y*map_.width()+c.x];
        if (occupant.id == b.id()) occupant = {};
    });
    if (b.blocksMovement()) map_.recordWalkChange(b.footprint().anchor(),b.footprint().size());
}
void BuildingManager::update(double seconds) {
    for (auto& entry : objects)
        if (entry.second->state()==BuildingState::Alive) entry.second->update(seconds);
}
void BuildingManager::cleanup() {
    for (auto it=objects.begin(); it!=objects.end();) {
        if (it->second->state()==BuildingState::PendingRemoval) {
            release(*it->second);
            it = objects.erase(it);
        } else ++it;
    }
}
BuildingManager::~BuildingManager() {
    for (const auto& entry : objects) release(*entry.second);
}
