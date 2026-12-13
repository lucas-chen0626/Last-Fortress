#include "Building.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
void validateSize(int size) {
    if (size < 1 || size > 4) throw std::invalid_argument("Building size must be 1 to 4");
}
}

void BuildingTemplate::validate() const {
    validateSize(size);
    if (!std::isfinite(maxHP) || maxHP <= 0)
        throw std::invalid_argument("Building max HP must be positive and finite");
}

const BuildingTemplate& buildingTemplate(BuildingType type) {
    const int index = static_cast<int>(type);
    if (index < 0 || index >= static_cast<int>(sizeof(balance::buildings)/sizeof(balance::buildings[0])))
        throw std::invalid_argument("Unknown building type");
    return balance::buildings[index];
}

Footprint::Footprint(Cell anchor, int size) : origin(anchor), side(size) {
    validateSize(side);
    // The largest cell offset is side - 1; never add it before checking.
    const int limit = std::numeric_limits<int>::max() - (side - 1);
    if (origin.x > limit || origin.y > limit)
        throw std::invalid_argument("Footprint cell coordinate overflow");
}
Vec2 Footprint::center() const {
    return {origin.x + side * 0.5, origin.y + side * 0.5};
}

Building::Building(BuildingId id, BuildingType type, Cell anchor,Team faction)
    : team(faction), life{buildingTemplate(type).maxHP,buildingTemplate(type).armor,false,buildingTemplate(type).reward},
      identifier(id), kind(type), area(anchor, buildingTemplate(type).size),
      blocking(buildingTemplate(type).blocksMovement) {
    if (id == 0) throw std::invalid_argument("Building ID zero is reserved");
    buildingTemplate(type).validate();
}

bool Building::setBlocking(bool value) {
    if (state() != BuildingState::Alive || !buildingTemplate(kind).canToggle) return false;
    blocking = value;
    return true;
}
bool Building::applyDamage(double amount) {
    return life.damage(amount);
}
