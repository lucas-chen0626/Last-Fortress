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
        if(x!=21 || y!=21) trapped.map.setTerrain({x,y},Terrain::Blocked);
    assert(trapped.units.spawn(T::baseunit1,{21.5,21.5}));
    auto revision=trapped.map.walkRevision();
    assert(!trapped.units.paint({21,21},Terrain::Blocked));
    assert(!trapped.units.place(BuildingType::Gate,{21,21}));
    assert(trapped.map.walkRevision()==revision && trapped.map.canBuild({21,21}));
    assert(near(trapped.units.all()[0].position.x,21.5));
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
void testUnits() { movement(); changes(); separation(); wallPressure(); crowd(); }
