#include "Units.hpp"
#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>

namespace {
using T=UnitType;
constexpr double tick=1./60;
bool near(double a,double b) { return std::abs(a-b)<1e-5; }
struct Scene {
    Map map;
    BuildingManager buildings{map};
    Units units{map,buildings};
};

void wandering() {
    for(auto t:{T::baseunit1,T::baseunit2,T::baseunit3}) {
        Scene s;
        const auto& stats=unitStats(t);
        const Vec2 home{32-stats.radius,40.5};
        auto base=s.buildings.place(BuildingType::Base,{32,39},Team::Blue);
        auto id=s.units.spawn(t,home,Team::Red,Behavior::Wander);
        assert(base && id && !s.units.command({id},Order::Siege));
        assert(!s.units.appendMove({id},{42,40}));
        bool moved=false,rested=false,turned=false;
        Vec2 previous{};
        for(int i=0;i<1800;++i) {
            s.units.update(tick);
            const auto& u=s.units.all().front();
            assert(u.wander && !u.route && !u.enemy.id && u.queuedOrders.empty());
            assert(!s.units.observedRoute(t,Team::Red));
            assert(u.life.reward==stats.reward*balance::wanderRewardMultiplier);
            assert(s.units.clearPath(u.position,u.position,stats.radius));
            double d=std::hypot(u.position.x-home.x,u.position.y-home.y);
            assert(d<=config::wanderRadius+1e-7);
            moved|=d>.4;
            rested|=u.wander->moveLeft<=0 && u.wander->turnLeft>0 && near(std::hypot(u.velocity.x,u.velocity.y),0);
            if(i && !near(u.facing.x,previous.x)) turned=true;
            previous=u.facing;
        }
        assert(moved && turned && rested);
        assert(s.buildings.find(base)->hp()==s.buildings.find(base)->maxHP());
        auto h=s.units.spawn(t,{22,40},Team::Red);
        assert(h && s.units.command({id,h},Order::Siege));
        assert(s.units.appendMove({id,h},{23,40}));
        assert(!s.units.all()[0].route && s.units.all()[0].queuedOrders.empty());
        assert(s.units.all()[1].route && s.units.all()[1].life.reward==stats.reward);
    }
}
void wanderPush() {
    Scene s;
    auto a=s.units.spawn(T::baseunit2,{30,40},Team::Red,Behavior::Wander);
    auto b=s.units.spawn(T::baseunit2,{31.75,40},Team::Red);
    assert(a && b);
    s.units.update(tick);
    const auto& w=s.units.all()[0];
    assert(w.position.x<30 && s.units.all()[1].position.x>31.75);
    assert(!w.enemy.id && !s.units.all()[1].enemy.id && !w.route);
    assert(w.wander->home.x==30);
}
void trappedWanderer() {
    Scene s;
    for(int x=29;x<=31;++x) for(int y=39;y<=41;++y)
        if(x!=30 || y!=40) s.map.setTerrain({x,y},Terrain::Blocked);
    assert(s.units.spawn(T::baseunit1,{30.5,40.5},Team::Red,Behavior::Wander));
    s.units.update(tick);
    const auto& u=s.units.all().front();
    auto initial=u.facing;
    bool redirected=false;
    for(int i=0;i<60;++i) {
        s.units.update(tick);
        redirected|=!near(initial.x,u.facing.x);
        assert(s.units.clearPath(u.position,u.position,unitStats(u.type).radius));
    }
    assert(redirected);
    s.map.setTerrain({31,40},Terrain::Walkable);
    bool exited=false;
    for(int i=0;i<1800 && !exited;++i) {
        s.units.update(tick);
        exited=u.position.x>31;
    }
    assert(exited);
}
void movement() {
    Scene s;
    auto& u=s.units;
    assert(!u.spawn(T::baseunit3,{1,1}) && !u.spawn(T::baseunit1,{5.5,4.5}));
    auto id=u.spawn(T::baseunit3,{30,12});
    assert(id && !u.spawn(T::baseunit3,{32.2,12})); // Separation permits this, real radii do not.
    assert(u.all()[0].hp()==400);
    u.move(id,{30,13});
    u.update(tick);
    assert(near(u.all()[0].position.y,12+1.875*tick) && near(u.all()[0].facing.y,1));
    u.stop(id);
    u.update(tick);
    assert(near(u.all()[0].velocity.y,0));
    u.move(id,{30,12.1});
    u.update(1);
    assert(near(u.all()[0].position.y,12.1) && !u.all()[0].target);
    u.remove(id);
    u.cleanup();
    assert(u.all().empty() && u.spawn(T::baseunit1,{15,12})>id);
    auto& smallUnit=u.all().front();
    u.move(smallUnit.id,{25,12});
    u.update(10);
    assert(u.clearPath({15,12},smallUnit.position,.375) && smallUnit.target);
    u.move(smallUnit.id,{25,16});
    u.update(0.5);
    assert(u.clearPath(smallUnit.position,smallUnit.position,.375));
    assert(!u.clearPath({4,3.72},{5.72,3.72},.375)); // rounded upper-left wall corner
    for (int width=1;width<=3;++width) {
        Scene lane;
        for (int y=32;y<45;++y) {
            lane.map.setTerrain({4,y},Terrain::Blocked);
            lane.map.setTerrain({5+width,y},Terrain::Blocked);
        }
        double x=5+width/2.;
        for (auto t:{T::baseunit1,T::baseunit2,T::baseunit3}) {
            double r=unitStats(t).radius;
            assert(lane.units.clearPath({x,34},{x,42},r)==(2*r<=width));
        }
    }
}
void changes() {
    Scene s;
    auto& u=s.units;
    auto id=u.spawn(T::baseunit1,{20.5,22.5});
    assert(id && !u.place(BuildingType::Trap,{20,22}));
    assert(u.canPlace(BuildingType::Size3,{20,22}));
    Vec2 original=u.all()[0].position;
    assert(near(original.x,20.5) && near(original.y,22.5));
    assert(u.place(BuildingType::Size3,{20,22}));
    auto pos=u.all()[0].position;
    assert(u.clearPath(pos,pos,.375) && !s.map.isWalkable({20,22}));
    Cell cell=Map::worldToCell(pos);
    assert(u.paint(cell,Terrain::Blocked));
    pos=u.all()[0].position;
    assert(u.clearPath(pos,pos,.375));

    Scene gate;
    assert(gate.units.place(BuildingType::Wall,{24,20}));
    assert(gate.units.place(BuildingType::Wall,{26,20}));
    assert(gate.units.place(BuildingType::Gate,{25,20}));
    auto gateId=gate.map.buildingAt({25,20});
    assert(gate.units.toggleGate(gateId));
    auto walker=gate.units.spawn(T::baseunit1,{25.5,20.5});
    assert(walker && gate.units.toggleGate(gateId));
    pos=gate.units.all()[0].position;
    assert(!gate.map.isWalkable({25,20}) && gate.units.clearPath(pos,pos,.375));
    assert(gate.units.toggleGate(gateId));
    gate.units.move(walker,{25.5,20.5});
    for(int i=0;i<120;++i) gate.units.update(tick);
    assert(near(gate.units.all()[0].position.x,25.5) && near(gate.units.all()[0].position.y,20.5));

    Scene pocket;
    // A 4x4 pocket has one exit only one cell wide. The first proposed
    // displacement succeeds, but the baseunit3 cannot exit through the same gap.
    for(int i=29;i<=34;++i) {
        pocket.map.setTerrain({i,34},Terrain::Blocked);
        pocket.map.setTerrain({i,29},Terrain::Blocked);
        pocket.map.setTerrain({29,i},Terrain::Blocked);
        if(i!=32) pocket.map.setTerrain({34,i},Terrain::Blocked);
    }
    auto& group=pocket.units;
    assert(group.spawn(T::baseunit1,{33.6,32.5}) && group.spawn(T::baseunit3,{31.5,31.6}));
    auto prior=pocket.map.walkRevision();
    assert(!group.canPlace(BuildingType::Size4,{30,30}));
    assert(!group.place(BuildingType::Size4,{30,30}));
    assert(near(group.all()[0].position.x,33.6) && near(group.all()[0].position.y,32.5));
    assert(near(group.all()[1].position.x,31.5) && near(group.all()[1].position.y,31.6));
    assert(pocket.map.walkRevision()==prior && pocket.map.canBuild({30,30}));

    Scene trapped;
    for(int x=20;x<=22;++x) for(int y=20;y<=22;++y)
        if(y==21 && x!=21) { assert(trapped.units.place(BuildingType::Wall,{x,y})); }
        else if(y!=21) trapped.map.setTerrain({x,y},Terrain::Blocked);
    assert(trapped.units.spawn(T::baseunit1,{21.5,21.5}));
    auto revision=trapped.map.walkRevision();
    assert(!trapped.units.paint({21,21},Terrain::Blocked));
    assert(!trapped.units.place(BuildingType::Gate,{21,21}));
    assert(trapped.map.walkRevision()==revision && trapped.map.canBuild({21,21}));
    assert(near(trapped.units.all()[0].position.x,21.5));
}
void gateSupports() {
    using B=BuildingType;
    Scene s;
    auto& u=s.units;
    Cell c{35,35};
    auto reject=[&]{
        auto rev=s.map.walkRevision();
        assert(!u.canPlace(B::Gate,c) && !u.place(B::Gate,c));
        assert(s.map.walkRevision()==rev && !s.map.buildingAt(c));
    };
    reject();
    assert(u.place(B::Wall,{34,35})); reject();
    assert(u.place(B::Wall,{35,34})); reject();
    assert(u.place(B::Wall,{36,35},Team::Red)); reject();
    assert(u.place(B::Wall,{35,36}));
    assert(u.canPlace(B::Gate,c) && u.place(B::Gate,c));
    c={42,35};
    assert(u.place(B::Wall,{41,35},Team::Red) && u.place(B::Wall,{43,35},Team::Red));
    reject();
    assert(u.canPlace(B::Gate,c,Team::Red) && u.place(B::Gate,c,Team::Red));
    assert(!u.canPlace(B::Gate,{0,0}));
    assert(&buildingTemplate(B::WoodWall)!=&buildingTemplate(B::StoneWall));
    assert(&buildingTemplate(B::WoodGate)!=&buildingTemplate(B::StoneGate));
    assert(u.spawn(T::Player,{60.5,60.5}));
    for(int x:{62,64}) {
        Cell door{x,60};
        auto gate=x==62?B::WoodGate:B::StoneGate;
        assert(u.place(B::WoodWall,{x,59}));
        assert(!u.canPlace(gate,door) && !u.place(gate,door));
        assert(u.place(B::StoneWall,{x,61}));
        assert(u.canPlace(gate,door) && u.place(gate,door));
        assert(s.buildings.find(s.map.buildingAt(door))->type()==gate);
        assert(!s.map.isWalkable(door));
    }
    assert(u.setPlayerGates(Team::Blue,true)==Units::GateResult::Done);
    assert(s.map.isWalkable({62,60}) && s.map.isWalkable({64,60}));
    assert(u.setPlayerGates(Team::Blue,false)==Units::GateResult::Done);
    assert(!s.map.isWalkable({62,60}) && !s.map.isWalkable({64,60}));
}
// Seed isolated gates directly for sector and safe-closure fixtures.
void playerGates() {
    using Result=Units::GateResult;
    Scene s;
    auto& u=s.units;
    auto set=[&](bool open){return u.setPlayerGates(Team::Blue,open);};
    auto gate=[&](Cell c){assert(s.buildings.place(BuildingType::Gate,c));};
    gate({72,70}); gate({72,69}); gate({74,70}); // Last gate touches radius 4.
    gate({71,72}); // Corner touches +45 degrees.
    gate({71,73}); gate({75,70}); gate({68,70}); gate({83,70});
    assert(s.buildings.place(BuildingType::Gate,{73,70},Team::Red));
    assert(u.place(BuildingType::Wall,{72,71}));
    auto rev=s.map.walkRevision();
    assert(u.spawn(T::Player,{50,67},Team::Red));
    assert(set(true)==Result::NoPlayer && s.map.walkRevision()==rev);
    auto player=u.spawn(T::Player,{70,70});
    assert(player && u.spawn(T::Player,{81,70}));
    auto walker=u.spawn(T::baseunit1,{69,74});
    assert(walker && u.moveGroup({walker},{80,74}));
    auto route=u.all().back().route;
    auto generation=route->generation;
    assert(set(false)==Result::Done && s.map.walkRevision()==rev);
    assert(set(true)==Result::Done && s.map.walkRevision()==rev+4);
    assert(s.map.isWalkable({72,70}) && s.map.isWalkable({72,69}));
    assert(s.map.isWalkable({74,70}) && s.map.isWalkable({71,72}));
    for(Cell c:{Cell{71,73},{75,70},{68,70},{83,70},{73,70},{72,71}})
        assert(!s.map.isWalkable(c));
    assert(set(true)==Result::Done && s.map.walkRevision()==rev+4);
    assert(route->generation==generation);
    u.update(tick);
    assert(route->generation==generation+1);
    assert(set(true)==Result::Done);
    u.update(tick);
    assert(route->generation==generation+1);
    assert(set(false)==Result::Done && s.map.walkRevision()==rev+8);
    u.update(tick);
    assert(route->generation==generation+2);
    assert(u.moveGroup({player},{69.5,70}));
    u.update(tick);
    assert(set(true)==Result::Done && s.map.isWalkable({68,70}) && !s.map.isWalkable({72,70}));
    u.remove(player);
    assert(set(true)==Result::Done && s.map.isWalkable({83,70}));
}
void safeGateBatch() {
    using Result=Units::GateResult;
    Scene s;
    auto& u=s.units;
    assert(u.spawn(T::Player,{70,70.5}));
    assert(s.buildings.place(BuildingType::Gate,{73,70}) && s.buildings.place(BuildingType::Gate,{71,70}));
    for(int y=69;y<=71;y++) for(int x=72;x<=74;x++)
        if(x!=73 || y!=70) assert(s.map.setTerrain({x,y},Terrain::Blocked));
    assert(u.setPlayerGates(Team::Blue,true)==Result::Done);
    auto trapped=u.spawn(T::baseunit1,{73.5,70.5});
    auto other=u.spawn(T::baseunit1,{71.5,70.5});
    assert(trapped && other);
    auto rev=s.map.walkRevision();
    assert(u.setPlayerGates(Team::Blue,false)==Result::Blocked);
    assert(s.map.isWalkable({73,70}) && !s.map.isWalkable({71,70}));
    assert(s.map.walkRevision()==rev+1 && near(u.all()[1].position.x,73.5));
    auto p=u.all()[2].position;
    assert(u.clearPath(p,p,unitStats(T::baseunit1).radius));
    assert(u.setPlayerGates(Team::Blue,false)==Result::Blocked && s.map.walkRevision()==rev+1);
    u.remove(trapped);
    assert(u.setPlayerGates(Team::Blue,false)==Result::Done && !s.map.isWalkable({73,70}));
}
void separation() {
    Scene s;
    auto a=s.units.spawn(T::baseunit1,{30,15});
    auto b=s.units.spawn(T::baseunit3,{32,15});
    s.units.move(a,{31,15});
    s.units.move(b,{31,15});
    s.units.update(1); // Active moves land at exactly the same center.
    auto small=s.units.all()[0],large=s.units.all()[1];
    assert(std::isfinite(small.position.x) && small.position.x<31 && large.position.x>31);
    assert(near(small.facing.x,1) && near(large.facing.x,-1));
    // Start just outside soft contact, then advance the small unit a little.
    Scene weighted;
    a=weighted.units.spawn(T::baseunit1,{30,15});
    assert(weighted.units.spawn(T::baseunit3,{32,15}));
    weighted.units.move(a,{30.65,15});
    weighted.units.update(1);
    assert(30.65-weighted.units.all()[0].position.x > weighted.units.all()[1].position.x-32);
    assert(weighted.units.all()[1].position.x>32);
}
void localPush() {
    // A pair across a diagonal cell boundary. Both units have room to separate.
    Scene s;
    auto a=s.units.spawn(T::HeavyZombie,{29.35,35.35});
    auto b=s.units.spawn(T::HeavyZombie,{30.65,36.65});
    assert(a && b);
    s.units.update(tick);
    const auto& units=s.units.all();
    assert(units[0].position.x<29.35 && units[1].position.y>36.65);
    s.units.remove(a);
    s.units.cleanup();
    auto pos=units.front().position;
    s.units.update(tick);
    assert(near(units.front().position.x,pos.x) && near(units.front().position.y,pos.y));
    s.units.remove(b);
    s.units.cleanup();
    s.units.update(tick);
    // Corners exercise the first and last rows and columns after index reuse.
    for(double x:{1.,s.map.width()-1.}) for(double y:{1.,s.map.height()-1.}) {
        assert(s.units.spawn(T::HeavyZombie,{x,y}));
        assert(s.units.spawn(T::HeavyZombie,{x+(x==1?1.8:-1.8),y}));
    }
    s.units.update(tick);
    for(const auto& u:units) {
        assert(std::abs(u.velocity.x)>0);
        assert(s.units.clearPath(u.position,u.position,unitStats(u.type).radius));
    }

    // The first pair starts outside soft contact. A later push brings it
    // into contact for pass two. Keep the old index order across cells.
    Scene chain;
    for(double x:{32.,34.04,30.25}) assert(chain.units.spawn(T::HeavyZombie,{x,40}));
    chain.units.update(tick);
    assert(chain.units.all()[1].position.x>34.04);

    // Two bosses advancing across a cell edge must both be pushed back.
    Scene large;
    auto left=large.units.spawn(T::BossZombie,{28.5,40});
    auto right=large.units.spawn(T::BossZombie,{31.5,40});
    assert(left && right);
    large.units.move(left,{29,40});
    large.units.move(right,{31,40});
    large.units.update(1.);
    assert(near(large.units.all()[0].position.x,29-config::maxPushStep));
    assert(near(large.units.all()[1].position.x,31+config::maxPushStep));
}
void wallPressure() {
    Scene s;
    for (int y=33;y<45;++y) s.map.setTerrain({29,y},Terrain::Blocked);
    auto light=s.units.spawn(T::baseunit1,{30.38,38.5});
    auto heavy=s.units.spawn(T::baseunit3,{32.5,38.5});
    assert(light && heavy);
    s.units.move(heavy,{31.38,38.5}); // Closest legal destination near the wall.
    for (int i=0;i<90;++i) {
        s.units.update(tick);
        for (const auto& u:s.units.all()) assert(s.units.clearPath(u.position,u.position,unitStats(u.type).radius));
    }
    assert(s.units.all().front().position.x>=30.375 && near(s.units.all().front().facing.x,1));
}
void crowd() {
    for (int n:{20,100,200}) {
        Scene s;
        for (int i=0;i<n;++i) {
            auto id=s.units.spawn(T::baseunit1,{22.+i%20,6.+i/20});
            assert(id);
            s.units.move(id,{31,12});
        }
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<120;++i) s.units.update(tick);
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/120;
        for(const auto& u:s.units.all()) assert(s.units.clearPath(u.position,u.position,.375));
        std::cout<<n<<" units: "<<ms<<" ms/update\n";
    }
}
}
void testUnits() { wandering(); wanderPush(); trappedWanderer(); movement(); changes(); gateSupports(); playerGates(); safeGateBatch(); separation(); localPush(); wallPressure(); crowd(); }
