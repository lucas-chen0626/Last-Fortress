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
void shopPurchases() {
    World s;
    auto& u=s.units;
    auto& cash=u.economy;
    assert(!u.buyShopItem(ShopItem::HeroHP)); // Sandbox is not the survival shop.
    u.beginSurvival();
    cash.add(10000);
    assert(u.place(B::CannonTower,{20,20}));
    assert(u.place(B::Base,{40,40}));
    assert(u.place(B::Wall,{28,28}));
    assert(u.place(B::CannonTower,{25,25},Team::Red));
    auto heroId=u.spawn(U::Player,{32,30.5});
    assert(heroId);
    auto* tower=s.buildings.find(s.map.buildingAt({20,20}));
    auto towerHP=tower->maxHP();
    tower->life.damage(10);
    auto oldHP=tower->hp();
    auto before=cash.balance();
    assert(u.buyShopItem(ShopItem::TowerHP));
    assert(cash.balance()==before-140);
    assert(tower->maxHP()==towerHP*1.25 && tower->hp()==oldHP+towerHP*.25);
    assert(u.buyShopItem(ShopItem::TowerArmor));
    assert(u.place(B::CannonTower,{20,25}));
    auto* newTower=s.buildings.find(s.map.buildingAt({20,25}));
    auto* redTower=s.buildings.find(s.map.buildingAt({25,25}));
    assert(newTower->maxHP()==towerHP*1.25 && newTower->life.armor==tower->life.armor);
    assert(redTower->maxHP()==towerHP);
    for(auto item:{ShopItem::HeroHP,ShopItem::HeroArmor,ShopItem::WallHP,ShopItem::WallArmor,
                  ShopItem::BaseHP,ShopItem::BaseArmor,ShopItem::TowerDamage})
        assert(u.buyShopItem(item));
    auto* hero=u.player(Team::Blue);
    assert(hero->life.maximum==unitStats(U::Player).maxHP*1.25);
    assert(hero->life.armor==unitStats(U::Player).armor+1);
    assert(u.place(B::Wall,{29,28}));
    auto* wall=s.buildings.find(s.map.buildingAt({29,28}));
    assert(wall->maxHP()==buildingTemplate(B::Wall).maxHP*1.30);
    assert(wall->life.armor==buildingTemplate(B::Wall).armor+1);
    auto* base=s.buildings.find(s.map.buildingAt({40,40}));
    assert(base->maxHP()==buildingTemplate(B::Base).maxHP*1.25);
    assert(base->life.armor==buildingTemplate(B::Base).armor+1);
    assert(u.buyShopItem(ShopItem::TowerHP) && u.buyShopItem(ShopItem::TowerHP));
    before=cash.balance();
    assert(!u.buyShopItem(ShopItem::TowerHP) && cash.balance()==before);
    assert(cash.spend(before));
    assert(!u.buyShopItem(ShopItem::Pulse) && !u.shop.unlocked(ShopItem::Pulse));
    cash.add(5000);
    for(auto item:{ShopItem::Pulse,ShopItem::Mortar,ShopItem::Lightning}) {
        assert(u.buyShopItem(item));
        before=cash.balance();
        assert(!u.buyShopItem(item) && cash.balance()==before);
    }
    assert(u.cards.forceDraw() && u.chooseCard(0));
    assert(u.cards.forceDraw() && u.chooseCard(0));
    assert(u.shop.unlocked(ShopItem::Pulse) && u.shop.unlocked(ShopItem::Mortar) && u.shop.unlocked(ShopItem::Lightning));
    u.beginSurvival();
    assert(!u.shop.unlocked(ShopItem::Pulse) && tower->maxHP()==towerHP);
}
void shopSkillDamage() {
    for(auto item:{ShopItem::Pulse,ShopItem::Mortar,ShopItem::Lightning}) {
        World s;
        auto& u=s.units;
        u.beginSurvival();
        assert(u.buyShopItem(item));
        auto h=u.spawn(U::Player,{30.5,30.5});
        auto enemy=u.spawn(U::BossZombie,{33.5,30.5},Team::Red);
        assert(h && enemy);
        assert(u.command({h},Order::Move,{30.5,35.5}));
        auto old=u.all().back().life.current;
        u.update(1./60);
        assert(u.all().back().life.current<old);
        bool visual=false;
        for(const auto& fx:u.effects()) visual|=fx.shopSkill;
        assert(visual);
        assert(u.cards.forceDraw() && u.chooseCard(0));
        visual=false;
        for(const auto& fx:u.effects()) visual|=fx.shopSkill;
        assert(visual);
    }
}

void rangeUpgrades() {
    {
        World s;
        auto& u=s.units;
        u.beginSurvival();
        assert(u.place(B::CannonTower,{20,20}));
        auto* tower=s.buildings.find(s.map.buildingAt({20,20}));
        const auto base=u.buildingWeapon(*tower);
        auto enemy=u.spawn(U::HeavyZombie,{31.4,21},Team::Red,Behavior::Wander);
        assert(enemy);
        u.update(1./60);
        assert(u.all().back().hp()==unitStats(U::HeavyZombie).maxHP);
        const auto cash=u.economy.balance();
        assert(u.buyShopItem(ShopItem::TowerRange));
        assert(u.economy.balance()==cash-200);
        const auto upgraded=u.buildingWeapon(*tower);
        assert(upgraded.range==base.range*1.2 && upgraded.area.radius==base.area.radius*1.2);
        assert(upgraded.damage==base.damage && upgraded.interval==base.interval);
        u.update(1./60);
        assert(u.all().back().hp()<unitStats(U::HeavyZombie).maxHP);
        assert(u.place(B::CannonTower,{20,30}) && u.place(B::CannonTower,{35,35},Team::Red));
        auto* fresh=s.buildings.find(s.map.buildingAt({20,30}));
        auto* red=s.buildings.find(s.map.buildingAt({35,35}));
        assert(u.buildingWeapon(*fresh).range==upgraded.range && u.buildingWeapon(*red).range==base.range);
    }
    {
        World s;
        auto& u=s.units;
        assert(u.place(B::Base,{45,45}));
        u.beginSurvival();
        auto h=u.spawn(U::Player,{30.5,30.5});
        auto enemy=u.spawn(U::HeavyZombie,{37.3,30.5},Team::Red,Behavior::Wander);
        assert(h && enemy);
        u.update(1./60);
        assert(u.all().back().hp()==unitStats(U::HeavyZombie).maxHP);
        assert(u.command({h},Order::Attack,{},TargetId{false,enemy}));
        double base=u.player(Team::Blue)->currentWeapon().range;
        auto cash=u.economy.balance();
        assert(u.buyShopItem(ShopItem::HeroRange) && u.economy.balance()==cash-180);
        auto hero=u.player(Team::Blue);
        assert(hero->currentWeapon().range==base*1.2);
        assert(hero->route && hero->route->goalRange==base*1.2);
        u.update(1./60);
        assert(u.all().back().hp()<unitStats(U::HeavyZombie).maxHP);
        assert(u.switchWeapon(Team::Blue,2));
        assert(u.player(Team::Blue)->currentWeapon().area.radius==balance::playerWeapons[2].stats.area.radius*1.2);
        assert(u.buyShopItem(ShopItem::HeroRange));
        u.remove(h);
        u.cleanup();
        assert(u.buyShopItem(ShopItem::HeroRange));
        assert(u.respawnPlayer(5));
        assert(u.player(Team::Blue)->currentWeapon().range==balance::playerWeapons[2].stats.range*1.6);
        assert(!u.buyShopItem(ShopItem::HeroRange));
        u.beginSurvival();
        assert(u.player(Team::Blue)->currentWeapon().range==balance::playerWeapons[2].stats.range);
    }
}

}
void testEconomy() {
    accountAndRemoval();
    rewards();
    shopPurchases();
    shopSkillDamage();
    rangeUpgrades();
    std::cout<<"Economy, purchases, refunds and combat income passed\n";
}
