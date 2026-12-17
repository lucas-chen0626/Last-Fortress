#include "Survival.hpp"
#include <algorithm>
#include <numeric>

using namespace survivalConfig;

void Survival::start() {
    waveJobs.clear();
    ticks=wave=regularCount=waveCount=0;
    nextZone=0;
    credit=0;
    paused_=false;
    started=true;
    chooseDirections();
    army.beginSurvival();
    army.prepareSiege(Team::Red);
}

int Survival::alive() const {
    return int(std::count_if(army.all().begin(),army.all().end(),[](const Unit& u){
        return !u.removed && u.team==Team::Red && u.type>=UnitType::NormalZombie && u.type<UnitType::Count;
    }));
}

std::optional<int> Survival::nextWaveTime() const {
    if(!started || wave>=int(std::size(waves)) || ticks>=waveStop*config::hz) return {};
    return waves[wave].at;
}

void Survival::chooseDirections() {
    directions.clear();
    if(!nextWaveTime()) return;
    directions.resize(std::size(spawnConfig::zones));
    std::iota(directions.begin(),directions.end(),0);
    std::shuffle(directions.begin(),directions.end(),rng);
    directions.resize(std::clamp(waves[wave].directions,1,int(directions.size())));
}

double Survival::regularRate() const {
    if(!started || elapsed()<regularStart || settled()) return 0;
    return initialRate+(elapsed()-regularStart)*ratePerMinute/60;
}

bool Survival::tick() {
    if(!started || paused_ || settled()) return false;
    ++ticks;
    if(settled()) {
        waveJobs.clear();
        directions.clear();
        return true;
    }
    if(ticks==waveStop*config::hz) {
        waveJobs.clear();
        directions.clear();
    }
    int slots=std::max(0,maxAlive-alive());
    constexpr double dt=1./config::hz;
    // Integrate the linear rate over [t,t+dt). Freeze credits while full.
    if(slots && elapsed()>=regularStart) {
        credit+=(regularRate()+.5*dt*ratePerMinute/60)*dt;
        while(credit+1e-10>=1 && slots>0) {
            SpawnRequest one;
            one.count=1;
            one.mix=regularMix;
            one.areas.push_back(spawnConfig::zones[nextZone].area);
            nextZone=(nextZone+1)%std::size(spawnConfig::zones);
            int n=source.spawn(one).spawned;
            regularCount+=n;
            slots-=n;
            credit-=1;
        }
    }
    if(ticks>=waveStop*config::hz) return false;

    // Advance existing jobs first. New waves get an immediate batch, not
    // a second timer increment on the tick they are created.
    int before=waveJobs.spawned();
    if(waveJobs.active()) waveJobs.update(dt,slots);
    slots-=waveJobs.spawned()-before;
    if(auto at=nextWaveTime(); at && ticks>=*at*config::hz) {
        const auto& spec=waves[wave++];
        SpawnRequest request;
        request.count=spec.count;
        request.batch=spec.batch;
        request.interval=spec.interval;
        request.mix=spec.mix;
        for(int index:directions) request.areas.push_back(spawnConfig::zones[index].area);
        waveJobs.start(std::move(request),slots);
        chooseDirections();
    }
    waveCount+=waveJobs.spawned()-before;
    return false;
}
