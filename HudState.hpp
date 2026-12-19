#pragma once
#include "Survival.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

// HUD state is read-only to the game. It never changes HP, waves or rewards.
namespace hudConfig {
constexpr double warningLeadSeconds=5;
constexpr double warningAfterSeconds=3;
constexpr double frameSeconds=.12;
constexpr int frameCount=8;
constexpr double lowHpRatio=.20;
constexpr double healthSpeed=2.5,damageTrailSpeed=.65;
}
struct WaveWarning {
    enum class Phase { Hidden, Incoming, Arrived };
    Phase phase=Phase::Hidden;
    int wave=0;
    double seconds=0,animationTime=0;
};
inline WaveWarning hudWaveWarning(const Survival& match) {
    using namespace hudConfig;
    if(match.settled()) return {};
    const double now=match.elapsed();
    if(auto at=match.nextWaveTime()) {
        const double left=*at-now;
        if(left>0 && left<=warningLeadSeconds)
            return {WaveWarning::Phase::Incoming,match.currentWave()+1,left,warningLeadSeconds-left};
    }
    const int wave=match.currentWave();
    if(wave>0 && wave<=int(std::size(survivalConfig::waves))) {
        const double since=now-survivalConfig::waves[wave-1].at;
        if(since>=0 && since<warningAfterSeconds)
            return {WaveWarning::Phase::Arrived,wave,0,warningLeadSeconds+since};
    }
    return {};
}
inline std::size_t hudFrame(double seconds) {
    const double cycle=hudConfig::frameCount*hudConfig::frameSeconds;
    const double elapsed=std::fmod(std::max(0.,seconds),cycle);
    return static_cast<std::size_t>(std::min(hudConfig::frameCount-1,int(elapsed/hudConfig::frameSeconds)));
}
class HudHealth {
public:
    void update(std::uint64_t id,double hp,double maximum,double dt) {
        const double target=id && maximum>0 ? std::clamp(hp/maximum,0.,1.) : 0.;
        if(maximum>0) maxHp=maximum;
        if(id!=heroId || !initialized) {
            // New hero (respawn) must not inherit the old hero's trail.
            fill=trail=target;
            heroId=id;
            initialized=true;
        } else {
            dt=std::clamp(dt,0.,.15);
            fill=approach(fill,target,hudConfig::healthSpeed*dt);
            trail=std::max(fill,approach(trail,target,hudConfig::damageTrailSpeed*dt));
        }
        current=id ? std::max(0.,hp) : 0.;
        actual=target;
    }
    double ratio() const { return fill; }
    double trailRatio() const { return trail; }
    double hp() const { return current; }
    double maximum() const { return maxHp; }
    bool alive() const { return heroId!=0 && current>0; }
    bool low() const { return alive() && actual<hudConfig::lowHpRatio; }
private:
    static double approach(double from,double to,double step) {
        return from<to ? std::min(to,from+step) : std::max(to,from-step);
    }
    std::uint64_t heroId=0;
    double fill=0,trail=0,current=0,maxHp=0,actual=0;
    bool initialized=false;
};
