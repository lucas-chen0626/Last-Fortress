#pragma once
#include "Building.hpp"
#include <limits>

// One Blue player account. Sandbox builds and unlimited purchases never spend funds.
class Economy {
public:
    using Amount=std::int64_t;
    void reset(bool sandbox) {
        freeBuild=sandbox;
        unlimited=false;
        funds=sandbox ? 0 : balance::startingMoney;
    }
    void halve() { funds/=2; }
    Amount balance() const { return funds; }
    bool sandbox() const { return freeBuild; }
    bool infinite() const { return unlimited; }
    void setInfinite(bool enabled) { unlimited=enabled; }
    static int price(BuildingType type) { return buildingTemplate(type).buildPrice; }
    bool canAfford(Amount cost) const {
        return cost>=0 && (freeBuild || unlimited || funds>=cost);
    }
    bool spend(Amount cost) {
        if(!canAfford(cost)) return false;
        if(!freeBuild && !unlimited) funds-=cost;
        return true;
    }
    bool add(Amount income) {
        if(income<0 || income>std::numeric_limits<Amount>::max()-funds) return false;
        funds+=income;
        return true;
    }
private:
    Amount funds=0;
    bool freeBuild=true, unlimited=false;
};
