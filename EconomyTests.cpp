#include "Survival.hpp"
#include <cassert>
#include <iostream>

namespace {
using U=UnitType;
using B=BuildingType;
struct World {
    Map map;
    BuildingManager buildings{map};
    Units units{map,buildings};
    void advance(int n) {
        for(int i=0;i<n;++i) {
            units.update(1./60);
            units.cleanup();
            buildings.cleanup();
        }
    }
};
void accountAndRemoval() {
    World s;
    auto& u=s.units;
    auto& cash=u.economy;
    assert(cash.sandbox() && cash.balance()==0);
    assert(u.place(B::CannonTower,{20,20}));
    assert(u.place(B::Base,{40,40}));
    auto freeTower=s.map.buildingAt({21,21});
    auto base=s.map.buildingAt({40,40});
    assert(!cash.balance() && !u.demolish(base,Team::Blue));
    cash.setInfinite(true);
    assert(cash.add(500));
    Spawner source(s.map,u,19);
    Survival game(source,u,19);
    game.start();
    assert(!cash.sandbox() && !cash.infinite() && cash.balance()==balance::startingMoney);
    assert(!cash.add(-1) && !cash.spend(-1) && !cash.canAfford(-1));
    assert(!u.demolish(base,Team::Blue) && !u.demolish(freeTower,Team::Red));
    assert(u.demolish(freeTower,Team::Blue) && !u.demolish(freeTower,Team::Blue));
    assert(cash.balance()==balance::startingMoney);
    s.advance(1);
    assert(!s.map.buildingAt({20,20}) && s.buildings.find(base));
    assert(!u.place(B::CannonTower,{40,40}) && !u.place(B::Gate,{10,10}));
    assert(!u.place(B::StoneWall,{6,5}) && cash.balance()==balance::startingMoney);
    for(auto type:{B::StoneWall,B::WoodWall,B::ElectricTrap,B::MachineGunTower,
                   B::CannonTower,B::FlameTower,B::PiercingTower}) {
        auto before=cash.balance();
        assert(u.place(type,{20,20}));
        auto id=s.map.buildingAt({20,20});
        int paid=Economy::price(type);
        assert(cash.balance()==before-paid && s.buildings.find(id)->paidPrice==paid);
        assert(!u.place(type,{20,20}) && cash.balance()==before-paid);
        assert(u.demolish(id,Team::Blue) && !u.demolish(id,Team::Blue));
        assert(cash.balance()==before-paid+paid*balance::refundPercent/100);
        s.advance(1);
    }
    assert(u.place(B::Wall,{19,20}) && u.place(B::Wall,{21,20}));
    for(auto type:{B::StoneGate,B::WoodGate}) {
        auto before=cash.balance();
        assert(u.place(type,{20,20}) && cash.balance()==before-Economy::price(type));
        auto id=s.map.buildingAt({20,20});
        assert(u.toggleGate(id) && u.demolish(id,Team::Blue));
        s.advance(1);
        assert(cash.balance()==before-Economy::price(type)/2);
    }
    // Reuse the same cell traversal as the wall brush.
    const int price=Economy::price(B::StoneWall);
    assert(cash.spend(cash.balance()-3*price));
    assert(s.map.setTerrain({26,25},Terrain::Blocked));
    s.map.visitWallLine({24,25},{31,25},[&](Cell c){u.place(B::StoneWall,c);});
    assert(!cash.balance() && s.map.buildingAt({24,25}) && s.map.buildingAt({25,25}));
    assert(!s.map.buildingAt({26,25}) && s.map.buildingAt({27,25}) && !s.map.buildingAt({28,25}));
    assert(!cash.canAfford(1) && !cash.spend(1) && !u.place(B::WoodWall,{30,30}));
    assert(!u.canPlace(B::WoodWall,{30,30}) && !s.map.buildingAt({30,30}));
    cash.setInfinite(true);
    assert(cash.spend(10000) && u.place(B::FlameTower,{30,30}) && !cash.balance());
    cash.setInfinite(false);
    assert(u.demolish(s.map.buildingAt({30,30}),Team::Blue) && !cash.balance());
    assert(cash.add(10000) && cash.balance()==10000);
    game.start();
    assert(cash.balance()==balance::startingMoney);
}
void rewards() {
    for(int source=0;source<3;++source) {
        World s;
        auto& u=s.units;
        u.beginSurvival();
        if(source==0) assert(u.spawn(U::Player,{32,30.5}));
        if(source==1) {
            assert(u.place(B::CannonTower,{31,30}));
            assert(u.place(B::CannonTower,{31,32}));
        }
        if(source==2) assert(u.place(B::ElectricTrap,{30,30}));
        auto id=u.spawn(U::NormalZombie,{30.5,30.5},Team::Red);
        assert(id && !u.setKillReward(id,-1));
        if(source==1) assert(u.setKillReward(id,37));
        auto before=u.economy.balance();
        s.advance(300);
        assert(u.all().size()==(source==0?1:0));
        assert(u.economy.balance()==before+(source==1?37:unitStats(U::NormalZombie).reward));
        assert(!u.takeKillRewards(Team::Blue));
    }
    World s;
    s.units.beginSurvival();
    assert(s.units.place(B::Wall,{20,20}));
    auto wall=s.map.buildingAt({20,20});
    auto before=s.units.economy.balance();
    auto enemy=s.units.spawn(U::BossZombie,{23,20.5},Team::Red);
    assert(enemy && s.units.command({enemy},Order::Attack,{},TargetId{true,wall}));
    s.advance(200);
    assert(!s.buildings.find(wall) && !s.units.demolish(wall,Team::Blue));
    assert(s.units.economy.balance()==before);
}
}
void testEconomy() {
    accountAndRemoval();
    rewards();
    std::cout<<"Economy, purchases, refunds and combat income passed\n";
}
