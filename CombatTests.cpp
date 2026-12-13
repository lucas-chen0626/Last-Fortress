#include "Units.hpp"
#include <cassert>
#include <chrono>
#include <iostream>

namespace {
using U=UnitType;
using B=BuildingType;
constexpr double dt=1./60;
struct World {
    Map map;
    BuildingManager buildings{map};
    Units units{map,buildings};
    void tick(int n=1) {
        while(n--) { buildings.update(dt); units.update(dt); units.cleanup(); buildings.cleanup(); }
    }
};
void shapeBoundaries() {
    auto disk=[](double x,double y,double r=.5) {
        return CombatBody{{false,1},Team::Red,{x,y},r,true,-1};
    };
    auto box=[&](double x,double y,double side=1.) {
        auto b=disk(x,y,side/2);
        b.key.building=true;
        return b;
    };
    AttackArea area{{},{0,0},{1,0},{false,1}};
    assert(area.intersects(disk(1,0)) && !area.intersects(box(1,0)));
    area.shape=DamageShape::circle(1.7);
    assert(area.intersects(disk(2.2,0)) && !area.intersects(disk(2.2001,0)));
    assert(area.intersects(box(3.2,0,3)) && !area.intersects(box(3.2001,0,3)));

    area.shape=DamageShape::sector(5,60);
    const double c=std::sqrt(3.)/2;
    for(double sign:{-1.,1.}) {
        // Center outside the wedge, circle tangent to a radial edge.
        assert(area.intersects(disk(3*c-.25,sign*(1.5+.5*c))));
        assert(!area.intersects(disk(3*c-.25,sign*(1.501+.5*c))));
    }
    assert(area.intersects(disk(5.5,0)) && !area.intersects(disk(5.5001,0)));
    assert(area.intersects(box(5.5,0)) && !area.intersects(box(5.5001,0)));
    assert(area.intersects(box(3,2.5)) && !area.intersects(box(3,2.53)));
    assert(!area.intersects(disk(-1,0)) && !area.intersects(box(-1,0)));
    area.shape=DamageShape::line(9,.75);
    assert(area.intersects(disk(3,.875)) && !area.intersects(disk(3,.876)));
    assert(area.intersects(disk(9.5,0)) && !area.intersects(disk(9.501,0)));
    assert(!area.intersects(disk(9.4,.775))); // Beyond a flat end corner.
    assert(area.intersects(box(3,.875)) && !area.intersects(box(3,.876)));
    assert(area.intersects(box(10.5,0,3)) && !area.intersects(box(10.501,0,3)));
    assert(!area.intersects(disk(-.6,0)));
    double k=std::sqrt(.5);
    area.facing={k,k};
    assert(area.intersects(box(4,5+.75*k)) && !area.intersects(box(4,5.001+.75*k)));
    assert(area.intersects(disk(9.5*k,9.5*k)) && !area.intersects(disk(9.51*k,9.51*k)));
}
void directionalReach() {
    // Sweep the rounded outer edge of acquisition for disks and square targets.
    for(auto t:{B::FlameTower,B::PiercingTower}) {
        const auto& tower=buildingTemplate(t);
        const auto& gun=tower.weapon;
        for(bool building:{false,true}) for(double size:{.375,.5,.875,1.,1.375,1.5,2.}) {
            for(int angle=0;angle<=90;++angle) {
                double rad=angle*3.141592653589793/180;
                double edge=tower.size*.5+(building ? size : 0);
                double range=gun.range+(building ? 0 : size);
                Vec2 p{edge+range*std::cos(rad),edge+range*std::sin(rad)};
                double d=std::hypot(p.x,p.y);
                CombatBody b{{building,1},Team::Red,p,size,true,-1};
                AttackArea area{gun.area,{0,0},{p.x/d,p.y/d},b.key};
                assert(area.intersects(b));
            }
        }
    }
}
void towerPatterns() {
    assert(!isTower(B::ElectricTrap) && !isTower(B::Base) && isTower(B::Turret));
    for(auto t:{B::MachineGunTower,B::CannonTower,B::FlameTower,B::PiercingTower}) {
        World s;
        auto tower=s.buildings.place(t,{70,70});
        auto& gun=buildingTemplate(t).weapon;
        assert(tower && s.units.spawn(U::HeavyZombie,{71,74},Team::Red,Behavior::Wander));
        assert(s.units.spawn(U::HeavyZombie,{71,76.5},Team::Red,Behavior::Wander));
        assert(s.units.spawn(U::NormalZombie,{71,75.25},Team::Blue,Behavior::Wander)); // Friendly in all three areas.
        assert(s.units.spawn(U::HeavyZombie,{74,74},Team::Red,Behavior::Wander));
        s.tick();
        const auto& u=s.units.all();
        assert(u.size()==4);
        const auto* b=s.buildings.find(tower);
        assert(b->facing.x==0 && b->facing.y==1);
        double damage=gun.damage-u[0].life.armor;
        assert(u[0].hp()==u[0].life.maximum-damage);
        assert(u[1].hp()==u[1].life.maximum-(t==B::MachineGunTower ? 0 : damage));
        assert(u[2].hp()==u[2].life.maximum && u[3].hp()==u[3].life.maximum);
        int areas=0;
        for(auto& effect:s.units.effects()) if(effect.kind==CombatEffect::Blast) {
            ++areas;
            assert(effect.area.shape.kind==gun.area.kind && effect.area.facing.y==1);
            assert(effect.area.origin.y==(t==B::CannonTower ? 74 : 71));
        }
        assert(areas==(t==B::MachineGunTower ? 0 : 1));

        // Edge range measured from a square corner, not the tower center.
        for(double extra:{0.,.001}) {
            World edge;
            assert(edge.buildings.place(t,{70,70}));
            double p=72+(gun.range+unitStats(U::HeavyZombie).radius+extra)/std::sqrt(2.);
            assert(edge.units.spawn(U::HeavyZombie,{p,p},Team::Red));
            edge.tick();
            auto& target=edge.units.all().front();
            assert(target.hp()==target.life.maximum-(extra==0 ? damage : 0));
        }
    }
}
void areaCombat() {
    World s;
    auto id=s.buildings.place(B::PiercingTower,{70,70});
    auto wall=s.buildings.place(B::Wall,{74,71},Team::Red);
    assert(id && wall && s.units.spawn(U::NormalZombie,{73,71},Team::Red));
    for(int i=0;i<6;++i) assert(s.units.spawn(U::NormalZombie,{75.5+i*.85,71},Team::Red));
    s.tick();
    auto b=s.buildings.find(wall);
    assert(b->hp()==b->maxHP()-25);
    for(auto& u:s.units.all()) assert(u.hp()==u.life.maximum-25);
    // Both sides fire on the lethal tick. The victim still deals its hit.
    World duel;
    auto tower=duel.buildings.place(B::CannonTower,{70,70});
    assert(tower && duel.units.spawn(U::FastZombie,{71,72.5},Team::Red));
    auto cannon=duel.buildings.find(tower);
    duel.tick();
    assert(duel.units.all().empty() && cannon->hp()==cannon->maxHP()-8);
    assert(duel.units.takeKillRewards(Team::Blue)==unitStats(U::FastZombie).reward);

    World facing;
    assert(facing.units.spawn(U::HeavyZombie,{70,70}));
    assert(facing.units.spawn(U::HeavyZombie,{70,72},Team::Red));
    facing.tick();
    assert(facing.units.all()[0].facing.y==1 && facing.units.all()[1].facing.y==-1);
}
void productionTemplates() {
    for(auto t:{U::NormalZombie,U::FastZombie,U::HeavyZombie,U::BossZombie}) {
        World s;
        auto base=s.buildings.place(B::Base,{87,80});
        auto h=s.units.spawn(t,{78,81.5},Team::Red);
        auto w=s.units.spawn(t,{70,70},Team::Red,Behavior::Wander);
        assert(base && h && w && s.units.command({h,w},Order::Siege));
        const auto& stats=unitStats(t);
        const auto& zombie=s.units.all()[0];
        const auto& wander=s.units.all()[1];
        assert(!wander.route && wander.wander && wander.life.reward==stats.reward*balance::wanderRewardMultiplier);
        assert(std::abs(weapon(t).range-flowRange(t)-combat::meleeRangeTolerance)<1e-8);
        auto target=s.buildings.find(base);
        for(int i=0;i<600 && target->hp()==target->maxHP();++i) {
            s.tick();
            assert(s.units.clearPath(zombie.position,zombie.position,stats.radius));
            assert(!wander.route && !wander.enemy.id);
        }
        assert(zombie.enemy.id==base && zombie.enemy.building);
        assert(target->hp()==target->maxHP()-(weapon(t).damage-target->life.armor));
        double gap=87-zombie.position.x-stats.radius;
        assert(gap<=weapon(t).range+1e-8 && gap>=flowRange(t)-1e-8);
    }
    assert(flowRange(U::BossZombie)>flowRange(U::HeavyZombie));
    for(auto t:{B::MachineGunTower,B::CannonTower,B::FlameTower,B::PiercingTower}) {
        World s;
        auto tower=s.buildings.place(t,{78,78});
        auto id=s.units.spawn(U::HeavyZombie,{83,79},Team::Red);
        assert(tower && id && s.units.command({id},Order::Siege));
        const auto& unit=s.units.all().front();
        assert(unit.route->goals.size()==1 && unit.route->goals[0].key.id==tower);
        s.tick();
        auto& gun=buildingTemplate(t).weapon;
        assert(gun.damage>0 && unit.hp()==unit.life.maximum-(gun.damage-unit.life.armor));
        assert(s.buildings.find(tower)->cooldown==gun.interval);
    }
}
void mutual() {
    World s;
    auto a=s.units.spawn(U::baseunit1,{31,20});
    auto b=s.units.spawn(U::baseunit1,{32,20},Team::Red);
    assert(a && b);
    s.tick(125);
    assert(s.units.all().empty());
    int deaths=0;
    for(const auto& e:s.units.effects()) deaths+=e.kind==CombatEffect::Death;
    assert(deaths==2);
    for(auto team:{Team::Blue,Team::Red})
        assert(s.units.takeKillRewards(team)==unitStats(U::baseunit1).reward);
    Vitality hp{10,99};
    assert(!hp.damage(0) && hp.damage(3) && hp.current==9);
    hp.heal(10); assert(hp.current==10);
    hp.invincible=true; assert(!hp.damage(100));
}
void piercingAndRewards() {
    for(auto type:{B::Wall,B::Gate,B::ElectricTrap,B::Base,B::MachineGunTower,
                   B::CannonTower,B::FlameTower,B::PiercingTower})
        assert(buildingTemplate(type).reward==0);

    World s;
    auto tower=s.buildings.place(B::PiercingTower,{30,40});
    assert(tower && s.buildings.find(tower)->footprint().size()==2);
    assert(s.units.spawn(U::NormalZombie,{34,41},Team::Red));
    assert(s.units.spawn(U::NormalZombie,{35,41},Team::Red));
    s.tick();
    const auto& units=s.units.all();
    assert(units[0].hp()==units[0].life.maximum-buildingTemplate(B::PiercingTower).weapon.damage);
    assert(units[1].hp()==units[0].hp());
    s.tick(60);
    assert(units.empty() && s.units.takeKillRewards(Team::Blue)==2*unitStats(U::NormalZombie).reward);

    World duel;
    auto player=duel.units.spawn(U::Player,{30,40});
    auto boss=duel.units.spawn(U::BossZombie,{32,40},Team::Red);
    assert(player && boss && duel.units.all().front().life.reward==0);
    duel.tick(180);
    assert(duel.units.all().size()==1 && duel.units.all().front().id==boss);
    assert(duel.units.takeKillRewards(Team::Red)==0);
}
void rewards() {
    World s;
    // Two simultaneous splash hits kill both targets, a third must not pay twice.
    for(int y=39;y<=41;++y) assert(s.units.spawn(U::Player,{30,double(y)}));
    auto a=s.units.spawn(U::baseunit1,{34,40},Team::Red,Behavior::Wander);
    auto b=s.units.spawn(U::baseunit1,{35,40},Team::Red);
    auto c=s.units.spawn(U::baseunit3,{45,45},Team::Red,Behavior::Wander);
    assert(a && b && c);
    s.units.remove(c);
    s.tick();
    assert(s.units.all().size()==3);
    assert(s.units.takeKillRewards(Team::Blue)==unitStats(U::baseunit1).reward*(1+balance::wanderRewardMultiplier));
    assert(!s.units.takeKillRewards(Team::Blue) && !s.units.takeKillRewards(Team::Red));
    auto wall=s.buildings.place(B::Size1,{34,40},Team::Red);
    assert(wall);
    s.tick(180);
    assert(!s.buildings.find(wall));
    assert(s.units.takeKillRewards(Team::Blue)==0);
}
void splash() {
    World s;
    auto hero=s.units.spawn(U::Player,{35,40});
    assert(s.units.place(B::Base,{39,39},Team::Red));
    auto base=s.map.buildingAt({39,39});
    auto rim=s.units.spawn(U::baseunit1,{42.5,40.5},Team::Red);
    auto friendly=s.units.spawn(U::baseunit1,{40.5,42.45});
    auto outside=s.units.spawn(U::baseunit1,{38.1,40.5},Team::Red);
    assert(hero && rim && friendly && outside);
    assert(s.units.moveGroup({friendly},{40,47}));
    assert(s.units.command({hero},Order::Attack,{}, {true,base}));
    s.tick();
    assert(s.buildings.find(base)->hp()==450-(combat::player.damage-3));
    assert(s.units.all()[1].hp()==45-combat::player.damage && s.units.all()[2].hp()==45 && s.units.all()[3].hp()==45);
    bool ring=false;
    for(const auto& e:s.units.effects()) if(e.kind==CombatEffect::Blast)
        ring=e.to.x==40.5 && e.to.y==40.5 && e.radius==combat::player.area.radius;
    assert(ring);
}
void barrier(World& s,bool opening) {
    for(int y=0;y<s.map.height();++y) if(y!=40 && !(opening && y==42))
        s.map.setTerrain({40,y},Terrain::Blocked);
    assert(s.units.place(B::Size1,{40,40},Team::Red));
}
void breach(bool opening) {
    World s;
    barrier(s,opening);
    auto wall=s.map.buildingAt({40,40});
    auto id=s.units.spawn(U::baseunit1,{36,40.5});
    assert(s.units.command({id},Order::Advance,{45,40.5}));
    const auto& field=s.units.all()[0].route->field;
    const auto& grid=s.units.navigation(U::baseunit1);
    bool plansBreach=false;
    for(int i=grid.index(72,81);field.next[i]>=0;i=field.next[i])
        if(!grid.clear(grid.point(i),grid.point(field.next[i]))) plansBreach=true;
    if(!opening) assert(plansBreach);
    for(int i=0;i<1000 && s.units.all()[0].route;++i) {
        s.tick();
        Vec2 p=s.units.all()[0].position;
        assert(s.units.clearPath(p,p,.375));
    }
    assert(s.units.all()[0].position.x>44.9);
    if(plansBreach) assert(!s.buildings.find(wall) && s.map.isWalkable({40,40}));
    else assert(s.buildings.find(wall) && s.buildings.find(wall)->hp()==100);
}
void blocked() {
    World s;
    for(int y=0;y<s.map.height();++y) s.map.setTerrain({40,y},Terrain::Blocked);
    auto id=s.units.spawn(U::baseunit1,{37,40.5});
    assert(s.units.command({id},Order::Advance,{44,40.5}));
    s.tick(119); assert(s.units.all()[0].route);
    s.tick(); assert(!s.units.all()[0].route);
    assert(s.units.command({id},Order::Advance,{44,40.5}));
    s.tick(40); s.map.setTerrain({40,40},Terrain::Walkable); s.tick(300);
    assert(s.units.all()[0].position.x>43.9);
}
void sixFields() {
    World s;
    std::set<UnitId> blue,red;
    for(int i=0;i<3;++i) {
        blue.insert(s.units.spawn(static_cast<U>(i),{32.,35.+4*i}));
        red.insert(s.units.spawn(static_cast<U>(i),{43.,35.+4*i},Team::Red));
    }
    assert(!blue.count(0) && !red.count(0));
    assert(s.units.command(blue,Order::Advance,{46,40}));
    assert(s.units.command(red,Order::Advance,{30,40}));
    for(const auto& u:s.units.all()) assert(u.route && u.route->field.root>=0);
    auto start=std::chrono::steady_clock::now();
    s.tick(100);
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/100;
    std::cout<<"Six active attack fields, six units: "<<ms<<" ms/tick (100 ticks)\n";
    s.tick(260);
    bool hit=false;
    for(const auto& u:s.units.all()) hit|=u.hp()<unitStats(u.type).maxHP;
    assert(hit || s.units.all().size()<6);
}
void weightedOracle() {
    World s;
    barrier(s,true);
    auto id=s.units.spawn(U::baseunit1,{36,40.5});
    Vec2 end{45,40.5};
    assert(s.units.command({id},Order::Advance,end));
    const Route& route=*s.units.all()[0].route;
    auto verify=[&] {
        const auto& planning=s.units.navigation(route);
        const auto& real=s.units.navigation(U::baseunit1);
        auto full=[&](const NavigationGrid& source){
            NavigationGrid g(s.map.width(),s.map.height(),.375,[&source](Vec2 a,Vec2 b,double){return source.clear(a,b);});
            g.refresh(s.map.walkRevision());
            assert(g.edges==source.edges && g.walkable==source.walkable);
            return g;
        };
        auto graph=full(planning), physical=full(real);
        std::vector<FlowSeed> seeds;
        for(int y=79;y<=83;++y) for(int x=88;x<=92;++x) {
            int i=graph.index(x,y); auto p=graph.point(i);
            if(physical.walkable[i] && physical.clear(p,end))
                seeds.push_back({i,std::hypot(end.x-p.x,end.y-p.y),end});
        }
        FlowField field; field.build(graph,seeds,physical,combat::wallMultiplier);
        assert(field.distance==route.field.distance && field.next==route.field.next);
        return graph;
    };
    auto graph=verify();
    const auto& physical=s.units.navigation(U::baseunit1);
    int start=graph.index(72,81), goal=graph.index(90,81);
    auto crosses=[&](double weight){
        FlowField f; f.build(graph,{{goal,0,end}},physical,weight);
        for(int i=start;f.next[i]>=0;i=f.next[i])
            if(!physical.clear(graph.point(i),graph.point(f.next[i]))) return true;
        return false;
    };
    assert(crosses(1) && !crosses(7) && !crosses(20));
    int other=graph.index(70,81);
    for(double cost:{0.,30.}) {
        FlowField f; f.build(graph,{{other,cost,graph.point(other)},{goal,0,end}},physical,7);
        int i=start;
        while(f.next[i]>=0) i=f.next[i];
        assert(i==(cost==0 ? other : goal));
    }
    assert(s.buildings.remove(s.map.buildingAt({40,40}))); s.buildings.cleanup(); s.tick(); verify();
    assert(s.units.place(B::Gate,{40,40},Team::Blue)); s.tick(); verify();
    assert(s.units.toggleGate(s.map.buildingAt({40,40}))); s.tick(); verify();
}
void passBesideWall() {
    World s;
    auto wall=s.buildings.place(B::Size1,{33,31},Team::Red);
    auto walker=s.units.spawn(U::baseunit1,{34.375,31.5});
    assert(wall && walker && s.units.command({walker},Order::Advance,{34.5,37}));
    s.tick(180);
    assert(s.units.all().front().position.y>36.9);
    assert(s.buildings.find(wall)->hp()==buildingTemplate(B::Size1).maxHP);
}
void breachFromWallContact(U frontType,U rearType) {
    World s;
    auto base=s.buildings.place(B::Base,{30,30},Team::Red);
    for(int y=30;y<=32;++y) assert(s.buildings.place(B::Size1,{33,y},Team::Red));
    auto wall=s.map.buildingAt({33,31});
    double radius=unitStats(frontType).radius;
    double frontX=34+radius;
    auto front=s.units.spawn(frontType,{frontX,31.5});
    auto rear=s.units.spawn(rearType,{frontX+radius+unitStats(rearType).radius,31.5});
    assert(base && front && rear && s.units.command({front,rear},Order::Siege));

    // The attack sweep runs after combat. The next tick must engage the wall.
    s.tick();
    assert(s.units.all()[0].position.x<=frontX+1e-7);
    assert(s.units.all()[0].obstacle==wall);
    s.tick();
    assert(s.units.all()[0].enemy.id==wall && s.units.all()[0].cooldown>0);
    if(frontType==U::baseunit1)
        assert(s.units.all()[1].enemy.id==wall && s.units.all()[1].cooldown>0);
    for(int tick=0;tick<900 && s.buildings.find(base)->hp()==buildingTemplate(B::Base).maxHP;++tick) {
        s.tick();
        for(const auto& u:s.units.all())
            assert(s.units.clearPath(u.position,u.position,unitStats(u.type).radius));
    }
    assert(!s.buildings.find(wall));
    assert(s.buildings.find(base)->hp()<buildingTemplate(B::Base).maxHP);
}
void siegePairAtBaseCorner() {
    World s;
    for(int x=30;x<=35;++x) s.map.setTerrain({x,28},Terrain::Walkable);
    auto base=s.buildings.place(B::Base,{30,30},Team::Blue);
    assert(base && s.buildings.place(B::Size1,{32,29},Team::Blue));
    assert(s.buildings.place(B::Size1,{33,30},Team::Blue));

    // Settled seed-19 positions of #8 and #16 after removing the crowd.
    // Round outwards by a millionth of a tile to keep the spawn circles disjoint.
    auto first=s.units.spawn(U::baseunit1,{33.412974,29.037792},Team::Red);
    auto second=s.units.spawn(U::baseunit1,{33.943305,29.568123},Team::Red);
    assert(first && second && s.units.command({first,second},Order::Siege));
    const auto& route=*s.units.all().front().route;
    const auto& grid=s.units.navigation(route);
    // The attack tolerance must not shift the flow endpoints outwards.
    for(int node:{grid.index(67,58),grid.index(68,59)}) {
        assert(route.field.next[node]<0);
        auto end=route.field.endpoints[node];
        double gap=route.goals.front().distanceTo(end)-unitStats(U::baseunit1).radius;
        assert(std::abs(gap-combat::meleeFlowRange)<1e-8);
    }
    std::set<UnitId> attackers;
    for(int tick=0;tick<120;++tick) {
        const auto before=s.units.all();
        s.tick();
        for(size_t i=0;i<before.size();++i) {
            const auto& u=s.units.all()[i];
            if(u.enemy==TargetId{true,base} && u.cooldown>before[i].cooldown)
                attackers.insert(u.id);
        }
    }
    assert(attackers.count(first) && attackers.count(second));
}
void enclosedBase() {
    World s;
    assert(s.units.place(B::Base,{40,39},Team::Red));
    auto base=s.map.buildingAt({40,39});
    for(int y=38;y<=42;++y) for(int x=39;x<=43;++x)
        if(x==39 || x==43 || y==38 || y==42) assert(s.units.place(B::Size1,{x,y},Team::Red));
    auto id=s.units.spawn(U::baseunit1,{36,40.5});
    assert(s.units.command({id},Order::Attack,{}, {true,base}));
    for(int i=0;i<3000 && s.buildings.find(base);++i) {
        s.tick();
        auto p=s.units.all()[0].position;
        assert(s.units.clearPath(p,p,.375));
    }
    assert(!s.buildings.find(base) && !s.units.all()[0].route);
}
void isolatedEdit() {
    World s;
    for(int y=0;y<s.map.height();++y) s.map.setTerrain({40,y},Terrain::Blocked);
    auto id=s.units.spawn(U::baseunit1,{32,40});
    assert(s.units.command({id},Order::Advance,{36,40}));
    auto r=s.units.all()[0].route;
    auto generation=r->generation;
    s.units.paint({55,40},Terrain::Blocked); s.tick();
    assert(r->generation==generation);
    s.units.paint({40,42},Terrain::Walkable); s.tick();
    assert(r->generation>generation);
}
void mixedOrders() {
    World s;
    auto a=s.units.spawn(U::baseunit2,{32,40});
    auto b=s.units.spawn(U::baseunit1,{38,40},Team::Red);
    assert(a && b && s.units.moveGroup({a},{33,40}));
    assert(s.units.appendMove({a},{42,40},Order::Advance));
    assert(s.units.appendMove({a},{42,43}));
    int fighting=0;
    bool resumed=false,turned=false;
    for(int i=0;i<600;++i) {
        s.tick();
        const auto& u=s.units.all().front();
        assert(u.id==a);
        if(u.enemy.id==b) {
            ++fighting;
            assert(u.route && u.route->order==Order::Advance && u.target->x==42 && u.target->y==40);
            assert(u.queuedOrders.size()==1 && u.queuedOrders.front().order==Order::Move);
        }
        if(s.units.all().size()==1 && u.route) {
            if(u.route->order==Order::Advance && u.position.x>39) resumed=true;
            if(u.route->order==Order::Move && !turned) {
                assert(resumed && std::hypot(u.position.x-42,u.position.y-40)<1e-6);
                turned=true;
            }
        }
    }
    const auto& u=s.units.all().front();
    assert(fighting>40 && turned && !u.route && u.queuedOrders.empty());
    assert(std::hypot(u.position.x-42,u.position.y-43)<1e-6);
}
void moveAfterAttack() {
    World s;
    auto attacker=s.units.spawn(U::baseunit2,{32,40});
    auto victim=s.units.spawn(U::baseunit1,{33.5,40},Team::Red);
    assert(attacker && victim);
    assert(s.units.command({attacker},Order::Attack,{}, {false,victim}));
    assert(s.units.appendMove({attacker},{34,42}));
    assert(s.units.command({victim},Order::Attack,{}, {false,attacker}));
    assert(s.units.appendMove({victim},{36,40}));
    s.tick();
    assert(s.units.all()[0].enemy.id==victim && s.units.all()[0].queuedOrders.size()==1);
    s.tick(240);
    assert(s.units.all().size()==1 && s.units.all()[0].id==attacker);
    const auto& survivor=s.units.all()[0];
    assert(!survivor.route && survivor.queuedOrders.empty());
    assert(std::hypot(survivor.position.x-34,survivor.position.y-42)<1e-6);
}
void stopAndDebugRemove() {
    World s;
    auto a=s.units.spawn(U::Player,{35,40});
    auto b=s.units.spawn(U::baseunit1,{39,40},Team::Red);
    assert(s.units.moveGroup({a},{30,40}));
    s.tick(); assert(s.units.all()[1].hp()==45);
    s.units.stop(a); s.tick(); assert(s.units.all()[1].hp()==21);
    s.units.remove(b); s.tick();
    for(auto& e:s.units.effects()) assert(e.kind!=CombatEffect::Death);
}
void resumeAfterCrowd(Order order) {
    World s;
    for(int x=26;x<=43;++x) for(int y:{39,41})
        s.map.setTerrain({x,y},Terrain::Blocked);
    auto walker=s.units.spawn(U::baseunit1,{32.,40.5});
    auto opposing=s.units.spawn(U::baseunit1,{36.,40.5});
    auto base=s.buildings.place(B::Base,{44,39},Team::Red);
    assert(walker && opposing && base);
    TargetId target=order==Order::Attack ? TargetId{true,base} : TargetId{};
    assert(s.units.command({walker},order,{42,40.5},target));
    assert(s.units.moveGroup({opposing},{28,40.5}));
    auto route=s.units.all()[0].route.get();
    s.tick(300); // Two friendly units walking into one another in a one-cell lane.
    assert(s.units.all()[0].route.get()==route && s.units.all()[1].route);
    assert(s.units.all()[0].position.x<36 && s.units.all()[0].waitSeconds<0);
    s.units.remove(opposing);
    s.tick(480);
    if(order==Order::Attack || order==Order::Siege)
        assert(s.buildings.find(base) && s.buildings.find(base)->hp()<buildingTemplate(B::Base).maxHP);
    else assert(std::abs(s.units.all()[0].position.x-42)<1e-6 && !s.units.all()[0].route);
}
void queueBehindFighter() {
    World s;
    for(int x=28;x<44;++x) for(int y:{39,41}) s.map.setTerrain({x,y},Terrain::Blocked);
    auto base=s.buildings.place(B::Base,{44,39},Team::Red);
    auto front=s.units.spawn(U::baseunit1,{43.2,40.5});
    auto rear=s.units.spawn(U::baseunit1,{39.,40.5});
    assert(base && front && rear && s.units.command({front,rear},Order::Siege));
    s.tick(300);
    assert(s.units.all()[0].enemy.id==base && s.units.all()[1].route);
    auto hp=s.buildings.find(base)->hp();
    s.units.remove(front);
    s.tick(120);
    assert(s.buildings.find(base)->hp()<hp);
}
void pushedWhileUnreachable() {
    World s;
    for(int y=0;y<s.map.height();++y) s.map.setTerrain({40,y},Terrain::Blocked);
    auto waiting=s.units.spawn(U::baseunit1,{33.,40.5});
    auto pusher=s.units.spawn(U::baseunit1,{32.,40.5});
    assert(s.units.command({waiting},Order::Advance,{43,40.5}));
    assert(s.units.moveGroup({pusher},{38,40.5}));
    s.tick(119);
    assert(s.units.all()[0].position.x>33.1 && s.units.all()[0].waitSeconds>1.9);
    s.tick();
    assert(!s.units.all()[0].route);
}
void strategy() {
    World s;
    auto id=s.units.spawn(U::baseunit1,{35,40});
    assert(!s.units.command({},Order::Siege));
    assert(s.units.moveGroup({id},{38,40}));
    auto original=s.units.all()[0].route;
    assert(!s.units.command({id},Order::Siege));
    s.tick();
    assert(s.units.all()[0].route==original && s.units.all()[0].position.x>35);
    assert(s.units.place(B::Base,{44,39},Team::Red));
    assert(s.units.place(B::Turret,{33,44},Team::Red));
    assert(s.units.command({id},Order::Siege));
    auto r=s.units.all()[0].route;
    assert(r->goals.size()==2);
    const auto& g=s.units.navigation(U::baseunit1);
    int i=g.index(70,80);
    while(r->field.next[i]>=0) i=r->field.next[i];
    assert(g.point(i).x>=42);
    assert(s.buildings.remove(s.map.buildingAt({44,39}))); s.buildings.cleanup();
    s.tick(); assert(r->goals.size()==1 && r->goals[0].key.id==s.map.buildingAt({33,44}));
    assert(s.units.all()[0].hp()<45); // Tower is in range across the diagonal.
}
void pursuit() {
    World s;
    auto a=s.units.spawn(U::Player,{31,40});
    auto b=s.units.spawn(U::baseunit1,{40,40},Team::Red);
    assert(s.units.command({a},Order::Attack,{}, {false,b}));
    assert(s.units.moveGroup({b},{47,41}));
    auto route=s.units.all()[0].route;
    auto initial=route->generation;
    s.tick(10); assert(route->generation==initial);
    s.tick(40); assert(route->generation>initial);
    s.tick(600);
    assert(s.units.all().size()==1 && !s.units.all()[0].route);
}
}
void testCombat() {
    shapeBoundaries(); directionalReach(); towerPatterns(); areaCombat(); productionTemplates();
    for(auto order:{Order::Move,Order::Advance,Order::Attack,Order::Siege}) resumeAfterCrowd(order);
    for(auto front:{U::baseunit1,U::baseunit2,U::baseunit3})
        for(auto rear:{U::baseunit1,U::baseunit2,U::baseunit3})
            breachFromWallContact(front,rear);
    mixedOrders(); moveAfterAttack(); passBesideWall(); siegePairAtBaseCorner(); queueBehindFighter(); pushedWhileUnreachable();
    mutual(); piercingAndRewards(); rewards(); splash(); weightedOracle(); isolatedEdit(); enclosedBase(); stopAndDebugRemove(); breach(true); breach(false); blocked(); sixFields(); strategy(); pursuit();
}
