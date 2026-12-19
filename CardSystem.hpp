#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <random>
#include <vector>

enum class Card : std::size_t { Beam, MultiShot, Pierce, Explosive, Ricochet, Ring, Wave, Burn, Count };

namespace cardConfig {
constexpr double drawInterval=40;
constexpr int choices=3, rays=5, bounces=3, ringRays=8, waveRays=3;
constexpr double pierceRangeMultiplier=1.5;
constexpr double multiDamage=.60, secondaryDamage=.70, explosionRadius=1.5, bounceRange=4;
// Card-only damage bonus: 1.5 = all card damage +50%. Normal weapons and shop skills are unchanged.
constexpr double damageMultiplier=1.5;
constexpr double burnRate=.20, burnDuration=3, skillDamage=30*damageMultiplier;
constexpr double beamCooldown=4, ringCooldown=3, waveCooldown=5;
constexpr double beamDamage=2.5, beamRange=20, beamWidth=1.0;
constexpr double ringRange=9, waveRange=11.5, waveWidth=1.6, bulletWidth=.18;
// Three consecutive expanding arc fronts, not three fan-shaped rays.
constexpr double waveTravelSeconds=.72,waveSpacingSeconds=.18,waveAngleDegrees=60.;
struct Info { const char* name; const char* line1; const char* line2; const char* line3; bool independent; };
inline constexpr std::array<Info,8> info={{
    {"Beam Attack","112.5 damage per hit","Wide piercing beam","Cooldown: 4 sec",true},
    {"Multi Shot","5 fan-shaped shots","90% weapon dmg per shot","Weapon upgrade",false},
    {"Piercing Shot","150% weapon damage","Passes through enemies","Weapon upgrade",false},
    {"Explosive Shell","150% direct / 105% splash","Radius 1.5","Weapon upgrade",false},
    {"Ricochet","150% hit / 105% bounce","Bounce up to 3 times","Weapon upgrade",false},
    {"Ring Shot","Fire in 8 directions","45 damage per bullet","Cooldown: 3 sec",true},
    {"Wave Attack","3 expanding arc waves","45 damage each wave","Cooldown: 5 sec",true},
    {"Burning Shot","150% hit / 3 sec burn","30% weapon dmg per sec","Weapon upgrade",false}
}};
}
class CardSystem {
public:
    explicit CardSystem(unsigned seed=std::random_device{}()) : rng(seed) { reset(); }
    void reset() { owners.fill(unowned); offered.clear(); nextDraw=cardConfig::drawInterval; }
    bool update(double elapsed) {
        if(pending() || elapsed+1e-8<nextDraw) return false;
        if(!forceDraw()) return false;
        nextDraw+=cardConfig::drawInterval;
        return true;
    }
    // Cheat draft does not advance the normal 40-second schedule.
    bool forceDraw() {
        if(pending()) return false;
        for(std::size_t i=0;i<owners.size();++i)
            if(owners[i]==unowned) offered.push_back(static_cast<Card>(i));
        if(offered.empty()) return false;
        std::shuffle(offered.begin(),offered.end(),rng);
        if(offered.size()>cardConfig::choices) offered.resize(cardConfig::choices);
        return true;
    }
    bool choose(std::size_t index,std::size_t weaponSlot) {
        if(index>=offered.size() || weaponSlot>=3) return false;
        const auto i=static_cast<std::size_t>(offered[index]);
        owners.fill(unowned); // Only one card active at a time.
        owners[i]=cardConfig::info[i].independent ? skill : static_cast<int>(weaponSlot);
        offered.clear();
        return true;
    }
    bool pending() const { return !offered.empty(); }
    const std::vector<Card>& options() const { return offered; }
    bool onWeapon(Card c,std::size_t slot) const { return slot<3 && owners[static_cast<std::size_t>(c)]==static_cast<int>(slot); }
    bool hasSkill(Card c) const { return owners[static_cast<std::size_t>(c)]==skill; }
    bool owned(Card c) const { return owners[static_cast<std::size_t>(c)]!=unowned; }
private:
    static constexpr int unowned=-2,skill=-1;
    std::array<int,static_cast<std::size_t>(Card::Count)> owners;
    std::vector<Card> offered;
    std::mt19937 rng;
    double nextDraw=0;
};
