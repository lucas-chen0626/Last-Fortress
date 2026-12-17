#include "Survival.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>

namespace {
using U=UnitType;
using B=BuildingType;
struct Session {
    Map map;
    BuildingManager buildings{map};
    Units units{map,buildings};
    Spawner source{map,units,19};
    Survival game{source,units,11};
    Session() {
        assert(units.place(B::Base,survivalConfig::base));
        assert(units.spawn(U::Player,survivalConfig::player));
        game.start();
    }
};

void timeline() {
    Session s;
    auto& game=s.game;
    int triggers=0,settlements=0;
    for(int step=1;step<=16200;++step) {
        auto next=game.nextWaveTime();
        auto dirs=game.nextDirections();
        int previous=game.currentWave();
        if(step==1830) {
            game.pause(true);
            auto remaining=game.wavePending();
            for(int i=0;i<120;++i) assert(!game.tick());
            assert(game.elapsed()==(step-1)/60. && game.wavePending()==remaining);
            game.pause(false);
        }
        if(game.tick()) ++settlements;
        if(previous!=game.currentWave()) {
            assert(next && *next==30+60*triggers && step==*next*60);
            ++triggers;
            assert(int(dirs.size())==triggers && std::set<int>(dirs.begin(),dirs.end()).size()==dirs.size());
            for(int d:dirs) assert(d>=0 && d<8);
            assert(game.wavePending()==triggers*200-8);
        }
        if(step<1800) assert(!game.alive() && game.regularRate()==0);
        if(step==1800 || step==5400 || step==9000 || step==12600)
            assert(game.regularRate()==1+.5*(triggers-1));
        if(step==1860) assert(game.regularSpawned()==1 && game.waveSpawned()>8 && game.wavePending()>0);
        if(step==14400) assert(game.waveSpawned()==2000 && !game.wavePending() && game.regularSpawned()==393);
        // Isolate the schedule from kill speed and congestion.
        for(const auto& u:s.units.all()) if(u.team==Team::Red) s.units.remove(u.id);
        s.units.cleanup();
    }
    assert(game.settled() && !game.nextWaveTime() && game.nextDirections().empty());
    assert(settlements==1 && triggers==4 && game.remaining()==0 && game.elapsed()==270);
    assert(game.regularSpawned()==480 && game.waveSpawned()==2000 && !game.tick());
    game.start();
    assert(!game.paused() && !game.settled() && !game.elapsed() && !game.wavePending());
    assert(!game.regularSpawned() && !game.waveSpawned() && game.nextWaveTime()==30);
}

void capAndCutoff() {
    Session s;
    auto& game=s.game;
    assert(s.source.spawn(*parseSpawn("spawn normal 1198 all",{})).spawned==1198);
    for(int i=0;i<1800;++i) game.tick();
    assert(game.alive()==1200 && game.wavePending()==198);
    for(int i=0;i<300;++i) game.tick();
    assert(game.wavePending()==198 && !game.regularSpawned());
    s.units.remove(s.units.all().back().id);
    for(int i=0;i<6;++i) game.tick();
    assert(game.alive()==1200 && game.wavePending()==197);
    while(game.elapsed()<239.98) game.tick();
    assert(game.wavePending()==1997 && game.currentWave()==4);
    game.tick();
    assert(game.elapsed()==240 && game.wavePending()==0 && game.alive()==1200);
    for(int i=0;i<10;++i) s.units.remove(s.units.all()[1+i].id);
    while(game.elapsed()<270) game.tick();
    assert(game.waveSpawned()==3 && game.regularSpawned()==10 && game.alive()==1200);
}

void limitedBatches() {
    Session s;
    SpawnScheduler jobs(s.source);
    auto req=*parseSpawn("spawn mixed 17 N batch 8 interval .1",{});
    req.mix={0,0,17,0};
    jobs.start(req,0);
    for(int i=0;i<600;++i) jobs.update(1./60,0);
    assert(jobs.pending()==17 && jobs.spawned()==0);
    jobs.update(1./60,8);
    assert(jobs.spawned()==8);
    for(int i=0;i<5;++i) jobs.update(1./60,9);
    assert(jobs.spawned()==8);
    jobs.update(1./60,9);
    assert(jobs.spawned()==16);
    for(auto& u:s.units.all()) if(u.team==Team::Red) assert(u.type==U::FastZombie);
}

void warmRoutes() {
    Session s;
    // A prep-phase map change must be reflected by the warm routes even
    // before any unit takes a reference. A freshly rebuilt route would be 1.
    assert(s.units.place(B::Wall,{38,39}));
    for(int i=0;i<90;++i) s.units.update(1./60);
    for(auto type:{U::NormalZombie,U::FastZombie,U::HeavyZombie,U::BossZombie}) {
        assert(s.source.spawn(type,1,{{15,80},16,16})==1);
        assert(s.units.all().back().route->generation==2);
    }
    const auto& units=s.units.all();
    assert(units[1].route==units[2].route && units[1].route!=units[3].route && units[3].route!=units[4].route);
    auto gate=s.buildings.place(B::Gate,{48,40});
    assert(gate && s.units.place(B::Wall,{47,40}));
    s.units.update(1./60);
    for(size_t i=1;i<units.size();++i) assert(units[i].route->generation==3);
    assert(s.units.toggleGate(gate));
    s.units.update(1./60);
    for(size_t i=1;i<units.size();++i) assert(units[i].route->generation==4);
    assert(s.units.toggleGate(gate));
    s.units.update(1./60);
    for(size_t i=1;i<units.size();++i) assert(units[i].route->generation==5);
    for(int i=0;i<1800;++i) s.game.tick();
    assert(s.game.wavePending()>0);
    s.game.pause(true);
    s.game.start();
    assert(!s.game.paused() && !s.game.wavePending() && s.game.elapsed()==0);
}
}
void testSurvival() {
    timeline();
    capAndCutoff();
    limitedBatches();
    warmRoutes();
    std::cout<<"Survival timeline, cap, settlement, pause, restart, gates and waves passed\n";
}
