#pragma once
#include "Balance.hpp"
#include <array>
#include <cstddef>

enum class ShopItem : std::size_t {
    TowerHP, TowerArmor, TowerDamage, HeroHP, HeroArmor,
    WallHP, WallArmor, BaseHP, BaseArmor, Pulse, Mortar, Lightning, TowerRange, HeroRange, Count
};
namespace shopConfig {
enum class Category { Towers, Hero, Walls, Base, Skills };
struct Item {
    Category category;
    const char* name;
    const char* description;
    int basePrice, maxLevel;
};
inline constexpr std::array<Item,static_cast<std::size_t>(ShopItem::Count)> items={{
    {Category::Towers,"Tower durability","+25% base max HP / level",140,3},
    {Category::Towers,"Tower armor","+1 armor / level",160,3},
    {Category::Towers,"Tower attack","+20% base damage / level",180,3},
    {Category::Hero,"Hero vitality","+25% base max HP / level",100,3},
    {Category::Hero,"Hero armor","+1 armor / level",120,3},
    {Category::Walls,"Wall durability","+30% base max HP / level",120,3},
    {Category::Walls,"Wall armor","+1 armor / level",160,3},
    {Category::Base,"Base vitality","+25% base max HP / level",180,3},
    {Category::Base,"Base armor","+1 armor / level",180,3},
    {Category::Skills,"Electric pulse","35 damage / radius 4 / 5 sec",450,1},
    {Category::Skills,"Mortar support","70 damage / radius 2.5 / 6 sec",600,1},
    {Category::Skills,"Chain lightning","45 damage / 4 targets / 5 sec",500,1},
    {Category::Towers,"Tower range","+20% base reach and area / level",200,3},
    {Category::Hero,"Hero range","+20% base reach and area / level",180,3}
}};
constexpr double towerHP=.25,heroHP=.25,wallHP=.30,baseHP=.25,towerDamage=.20,armor=1.;
constexpr double towerRange=.20,heroRange=.20;
// Scale linear distances, without changing damage, angle, fire rate or cooldown.
inline Weapon scaleRange(Weapon w,double factor) {
    w.range*=factor;
    w.area.radius*=factor;
    w.area.length*=factor;
    w.area.width*=factor;
    return w;
}
constexpr double pulseDamage=35,pulseRadius=4,pulseCooldown=5;
constexpr double mortarDamage=70,mortarRadius=2.5,mortarRange=12,mortarCooldown=6;
constexpr double lightningDamage=45,lightningRange=9,lightningJump=4,lightningCooldown=5;
constexpr int lightningTargets=4;
}
class ShopSystem {
public:
    void reset() { levels.fill(0); }
    int level(ShopItem item) const { return levels[index(item)]; }
    bool maxed(ShopItem item) const { return level(item)>=shopConfig::items[index(item)].maxLevel; }
    int price(ShopItem item) const { return shopConfig::items[index(item)].basePrice*(level(item)+1); }
    bool unlocked(ShopItem item) const { return level(item)>0; }
    // Called only by Units::buyShopItem after checking and spending the price.
    void apply(ShopItem item) { if(!maxed(item)) ++levels[index(item)]; }
private:
    static std::size_t index(ShopItem item) { return static_cast<std::size_t>(item); }
    std::array<int,static_cast<std::size_t>(ShopItem::Count)> levels{};
};
