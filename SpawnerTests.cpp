#include "Spawner.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

void testSpawner() {
    using B=BuildingType;
    using U=UnitType;
    auto basic=parseSpawn("spawn normal 200",{});
    auto north=parseSpawn("spawn heavy 100 N",{});
    auto mixed=parseSpawn("spawn mixed 800 all",{});
    auto cursor=parseSpawn("spawn normal 500 mouse 30 30",Vec2{18,31});
    auto boss=parseSpawn("spawn boss 10 20 40 15 15",{});
    assert(basic && basic->areas.size()==8 && basic->count==200);
    assert(north && north->type==U::HeavyZombie && north->areas[0].center.y==9);
    assert(mixed && !mixed->type && mixed->areas.size()==8);
    assert(cursor && cursor->areas[0].center.x==18 && cursor->areas[0].height==30);
    assert(boss && boss->areas[0].center.y==40 && boss->areas[0].width==15);
    for(auto bad:{"","spawn player 1","spawn fast -3","spawn normal 5000000","spawn normal 1x",
                  "spawn normal 0","spawn mixed 3 all 1","spawn boss 1 3","spawn normal 1 mouse",
                  "spawn heavy 1 NE -1 3","spawn normal 5 nan 2","spawn fast 5 W 3 3 foo"})
        assert(!parseSpawn(bad,{}));
    {
        Map world;
        BuildingManager structures(world);
        Units army(world,structures);
        Spawner generator(world,army,19);
        SpawnRequest oneSlot{U::NormalZombie,200,{{{25.5,25.5},1,1}}};
        auto partial=generator.spawn(oneSlot);
        assert(partial.spawned==1 && !partial.siege && !army.all().front().route);
        assert(generator.spawn(oneSlot).spawned==0);
        assert(structures.place(B::Base,{46,46}));
        assert(generator.spawn(*north).spawned==81); // 9 by 9 heavy slots.
        assert(generator.spawn(*boss).spawned==10);
        assert(generator.spawn(*cursor).spawned==500);
    }
    {
        auto plan=parseSpawn("spawn mixed 400 N batch 8 interval 0.1",{});
        auto mouse=parseSpawn("spawn boss 20 mouse 16 16 interval 0.5 batch 1",Vec2{20,30});
        assert(plan && plan->batch==8 && plan->interval==.1 && plan->areas.front().width==16);
        assert(mouse && mouse->batch==1 && mouse->interval==.5 && mouse->areas[0].center.y==30);
        assert(parseSpawn("spawn normal 20 interval .2",{})->batch==1);
        assert(parseSpawn("spawn normal 20 batch 5",{})->interval==spawnConfig::defaultInterval);
        for(auto bad:{"batch","interval 0","interval nan","batch 0","batch 2 batch 3",
                      "batch -1","interval .1 interval .2","batch 2.5","batch 4 foo 1"})
            assert(!parseSpawn(std::string("spawn normal 20 ")+bad,{}));

        Map m;
        BuildingManager b(m);
        Units army(m,b);
        Spawner s(m,army,19);
        SpawnScheduler jobs(s);
        assert(b.place(B::Base,{46,46}));
        auto first=jobs.start(*parseSpawn("spawn normal 17 all batch 3 interval .1",{}));
        assert(first.remaining==14 && army.all().size()==3 && jobs.active()==1);
        auto route=army.all().front().route;
        auto gen=route->generation;
        jobs.update(0);
        assert(jobs.pending()==14);
        for(int tick=1;tick<=30;++tick) {
            auto done=jobs.update(1./60);
            if(tick<30) assert(done.empty() && jobs.pending()==14-3*(tick/6));
            else assert(done.size()==1 && !done.front().remaining && !jobs.active());
        }
        int counts[8]{};
        for(const auto& u:army.all()) {
            assert(u.route==route && route->generation==gen);
            for(int i=0;i<8;++i) {
                auto p=spawnConfig::zones[i].area.center;
                if(std::abs(p.x-u.position.x)<=8 && std::abs(p.y-u.position.y)<=8) ++counts[i];
            }
        }
        for(int i=0;i<8;++i) assert(counts[i]==(i==0?3:2));
        jobs.start(*parseSpawn("spawn normal 11 N batch 4 interval .1",{}));
        jobs.start(*parseSpawn("spawn fast 7 N batch 3 interval .25",{}));
        assert(jobs.active()==2 && jobs.pending()==11);
        for(int i=0;i<12;++i) jobs.update(1./60);
        assert(jobs.active()==1 && jobs.pending()==4);
        for(int i=0;i<18;++i) jobs.update(1./60);
        assert(!jobs.active() && army.all().size()==35);

        auto blocked=*parseSpawn("spawn normal 5 25 25 1 1 batch 3 interval .1",{});
        assert(jobs.start(blocked).remaining==4);
        for(int i=1;i<spawnConfig::maxEmptyBatches;++i) assert(jobs.update(.1).empty());
        auto done=jobs.update(.1);
        assert(done.size()==1 && done.front().stopped && done.front().remaining==4 && !jobs.active());
        // A partial batch consumes only the successful slots. A later
        // success resets the empty streak before the next blocked interval.
        auto retry=*parseSpawn("spawn normal 3 30 30 1 1 batch 2 interval .1",{});
        assert(jobs.start(retry).remaining==2);
        for(int i=1;i<spawnConfig::maxEmptyBatches;++i) jobs.update(.1);
        army.remove(army.all().back().id);
        army.cleanup();
        assert(jobs.update(.1).empty() && jobs.pending()==1);
        assert(jobs.update(.1).empty() && jobs.active()==1);
        army.remove(army.all().back().id);
        army.cleanup();
        auto complete=jobs.update(.1);
        assert(complete.size()==1 && !complete[0].remaining && !complete[0].stopped);
        assert(jobs.start(*basic).remaining==0 && !jobs.active());
        jobs.start(*plan);
        jobs.clear();
        auto n=army.all().size();
        jobs.update(1);
        assert(!jobs.active() && army.all().size()==n);
    }
    Map map;
    BuildingManager buildings(map);
    Units units(map,buildings);
    Spawner spawner(map,units,19);
    assert(spawner.spawn(U::BossZombie,50,{{30,20},2,2})==0);
    assert(spawner.spawn(U::FastZombie,10,{{-20,-20},3,3})==0);
    assert(spawner.spawn(U::NormalZombie,50,{{7,5},2,2})==0);
    assert(units.place(B::ElectricTrap,{30,30}));
    assert(!spawner.spawn(U::NormalZombie,5,{{30.5,30.5},1,1}));
    auto gate=buildings.place(B::WoodGate,{31,30});
    assert(gate && units.toggleGate(gate));
    assert(!spawner.spawn(U::NormalZombie,5,{{31.5,30.5},1,1}));
    assert(units.place(B::Base,{46,46}));
    auto distributed=spawner.spawn({U::NormalZombie,17,basic->areas});
    assert(distributed.spawned==17 && distributed.siege);
    for(int i=0;i<8;i++) assert(distributed.perArea[i]==(i==0?3:2));
    assert(spawner.spawn(U::FastZombie,40,{{0,0},12,12})>0);
    assert(spawner.spawn(U::HeavyZombie,30,north->areas.front())>0);
    assert(spawner.spawn(*boss).spawned>0);
    auto combo=spawner.spawn(*mixed);
    assert(combo.siege && combo.spawned>0);
    for(const auto& u:units.all()) {
        assert(!u.wander && u.team==Team::Red && u.route && u.route->order==Order::Siege);
        double r=unitStats(u.type).radius;
        assert(units.clearPath(u.position,u.position,r));
        for(const auto& v:units.all()) if(v.id<u.id)
            assert(std::hypot(v.position.x-u.position.x,v.position.y-u.position.y)>=r+unitStats(v.type).radius);
    }
    for(auto k:spawnConfig::kinds) {
        Map m;
        BuildingManager b(m);
        Units army(m,b);
        Spawner generator(m,army,7);
        auto target=b.place(B::Base,{40,40});
        assert(target && generator.spawn(k.type,1,{{35,42},4,4})==1);
        for(int i=0;i<540 && b.find(target)->hp()==b.find(target)->maxHP();++i) army.update(1./60);
        assert(b.find(target)->hp()<b.find(target)->maxHP());
    }
    std::cout<<"Spawner, placement, parsing and automatic siege passed\n";
}
