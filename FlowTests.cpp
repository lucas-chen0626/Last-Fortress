#include "Units.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

namespace {
constexpr UnitType types[]={UnitType::baseunit1,UnitType::baseunit2,UnitType::baseunit3};
constexpr auto medium=UnitType::baseunit2;
constexpr double tick=1./60;
struct Scene {
    Map map;
    BuildingManager buildings{map};
    Units units{map,buildings};
};
void barrier(Scene& s,int width,bool rotated=false) {
    for(int k=0;k<(rotated?s.map.width():s.map.height());++k) if(k<39 || k>=39+width)
        s.map.setTerrain(rotated ? Cell{k,45} : Cell{45,k},Terrain::Blocked);
}
void finish(Scene& s,Vec2 goal,int maxTicks=1600) {
    for(int i=0;i<maxTicks && s.units.all()[0].target;++i) {
        s.units.update(tick);
        auto p=s.units.all()[0].position;
        assert(s.units.clearPath(p,p,unitStats(s.units.all()[0].type).radius));
    }
    auto& u=s.units.all()[0];
    assert(!u.target && std::hypot(u.position.x-goal.x,u.position.y-goal.y)<1e-6);
}
void expandedMap() {
    for(auto type:{UnitType::Player,UnitType::NormalZombie,UnitType::FastZombie,
                   UnitType::HeavyZombie,UnitType::BossZombie}) {
        Scene s;
        auto id=s.units.spawn(type,{68,80});
        assert(id && !s.units.spawn(type,{95.9,80}));
        assert(s.units.place(BuildingType::Wall,{75,80}));
        assert(s.units.moveGroup({id},{84,80}));
        assert(s.units.appendMove({id},{92,88},Order::Advance));
        finish(s,{92,88},2100); // Boss travels over 27 tiles at one tile per second.
    }
}
void corridors() {
    for(bool rotated:{false,true}) for(int width:{1,2,3}) for(auto type:types) {
        Scene s;
        barrier(s,width,rotated);
        Vec2 a{40.15,36.75},b{50.15,36.75};
        if(rotated) { std::swap(a.x,a.y); std::swap(b.x,b.y); }
        auto id=s.units.spawn(type,a);
        assert(id);
        bool accepted=s.units.moveGroup({id},b);
        assert(accepted==(width>=2*unitStats(type).radius));
        if(accepted) finish(s,b);
    }
}
void fieldCosts() {
    Scene s;
    const double r=unitStats(medium).radius;
    NavigationGrid grid(s.map.width(),s.map.height(),r,[&](Vec2 a,Vec2 b,double radius) {
        return s.units.clearPath(a,b,radius);
    });
    assert(grid.refresh(s.map.walkRevision()) && !grid.refresh(s.map.walkRevision()));
    FlowField f;
    f.build(grid,{40,40});
    assert(grid.columns==s.map.width()/config::navSpacing+1 && grid.rows==s.map.height()/config::navSpacing+1 && f.distance[f.root]==0 && f.next[f.root]==-1);
    assert(std::abs(f.distance[grid.index(82,81)]-.5*(1+std::sqrt(2.)))<1e-8);
    for(int i=0;i<int(f.next.size());++i) if(f.next[i]>=0) {
        int j=f.next[i];
        bool matched=false;
        for(int d=0;d<8;++d) if((grid.edges[i] & (1<<d)) && grid.neighbor(i,d)==j) {
            matched=std::abs(f.distance[j]+grid.cost(d)-f.distance[i])<1e-8;
        }
        assert(matched && f.distance[j]<f.distance[i] && grid.clear(grid.point(i),grid.point(j)));
    }
    std::cout<<"Flow: "<<f.next.size()<<" nodes, grid "<<grid.buildMs<<" ms, Dijkstra "<<f.buildMs<<" ms\n";
}
void dynamicRoute(UnitType type) {
    Scene s;
    barrier(s,1+static_cast<int>(type));
    Vec2 goal{50.1,40};
    auto id=s.units.spawn(type,{41.3,40});
    assert(id && s.units.moveGroup({id},goal));
    assert(!s.units.moveGroup({id},{45.5,37.5}) && s.units.all()[0].target);
    assert(s.buildings.place(BuildingType::Gate,{45,39}));
    auto gate=s.map.buildingAt({45,39});
    for(int i=0;i<60;++i) s.units.update(tick);
    assert(s.units.all()[0].waitSeconds>0.99 && s.units.all()[0].target);
    double time=s.units.activeFlow(type).buildMs;
    s.units.update(tick);
    assert(s.units.activeFlow(type).buildMs==time);
    assert(s.units.toggleGate(gate));
    finish(s,goal);
    Vec2 back{41.3,40};
    s.units.move(id,back);
    assert(s.units.toggleGate(gate));
    for(int i=0;i<119;++i) {
        if(i==50) assert(s.units.paint({1,1},Terrain::Blocked));
        s.units.update(tick);
    }
    assert(s.units.all()[0].target);
    s.units.update(tick);
    assert(!s.units.all()[0].target);
    assert(s.units.toggleGate(gate));
    s.units.update(tick);
    assert(!s.units.all()[0].target);
    s.units.move(id,back);
    assert(s.units.toggleGate(gate));
    // Another opening becomes available; take the alternate route.
    for(int y=47;y<50;++y) s.units.paint({45,y},Terrain::Walkable);
    finish(s,back);
    for(int y=47;y<50;++y) assert(s.units.paint({45,y},Terrain::Blocked));
    assert(s.units.toggleGate(gate)); // Open, issue a route, close again.
    s.units.move(id,goal);
    assert(s.units.toggleGate(gate));
    s.units.update(tick);
    assert(s.units.all()[0].waitSeconds>0 && s.buildings.remove(gate));
    s.buildings.cleanup();
    finish(s,goal);
}
void cornersAndDisplacement(UnitType type) {
    int width=1+static_cast<int>(type);
    Scene s;
    // Carve an L-shaped two-cell passage in a solid block.
    for (int y=31;y<=45;++y) for (int x=30;x<=44;++x) {
        bool vertical=x>=32 && x<32+width && y>=33 && y<41+width;
        bool horizontal=y>=41 && y<41+width && x>=32 && x<=42;
        s.map.setTerrain({x,y}, vertical || horizontal ? Terrain::Walkable : Terrain::Blocked);
    }
    Vec2 goal{41.55,41+width*0.5-.04};
    auto id=s.units.spawn(type,{32+width*0.5+.04,34.51});
    assert(id && s.units.moveGroup({id},goal));
    finish(s,goal);

    Scene pushed;
    auto follower=pushed.units.spawn(type,{40.2,36.2});
    Vec2 end{50.3,35.7};
    barrier(pushed,width);
    assert(pushed.units.moveGroup({follower},end));
    assert(pushed.units.paint({40,36},Terrain::Blocked));
    finish(pushed,end);

    Scene free;
    auto closeId=free.units.spawn(type,{37.01,38.07});
    assert(free.units.moveGroup({closeId},{37.012,38.071}));
    free.units.update(tick);
    assert(!free.units.all()[0].target && std::abs(free.units.all()[0].position.x-37.012)<1e-8);
}
void mixedRoutes() {
    Scene s;
    barrier(s,1); // One-cell opening at y=39. A wider detour opens later.
    std::set<UnitId> group;
    for(int i=0;i<3;++i) group.insert(s.units.spawn(types[i],{40.,39.5+i*3}));
    assert(!group.count(0));
    Vec2 goal{52,39.5};
    assert(!s.units.moveGroup(group,goal)); // Only the small unit can accept.
    for(int i=0;i<3;++i) assert(s.units.all()[i].target.has_value()==(i==0));
    for(int y=48;y<51;++y) assert(s.units.paint({45,y},Terrain::Walkable));
    assert(s.units.moveGroup(group,goal));
    bool crossed[3]={};
    for(int t=0;t<1500;++t) {
        s.units.update(tick);
        for(int i=0;i<3;++i) {
            const auto& u=s.units.all()[i];
            auto r=unitStats(u.type).radius;
            assert(s.units.clearPath(u.position,u.position,r));
            assert(std::hypot(u.velocity.x,u.velocity.y)<=unitStats(u.type).speed+config::pushSpeed+1e-5);
            if(u.position.x>=45 && u.position.x<=46) {
                if(i==0) assert(u.position.y>=39+r && u.position.y<=40-r);
                else assert(u.position.y>=48+r && u.position.y<=51-r);
                crossed[i]=true;
            }
        }
    }
    assert(crossed[0] && crossed[1] && crossed[2]);
    // Completed orders release their fields while the shared graphs stay cached.
}
void localEquivalence() {
    Scene s;
    const Vec2 goal{33,42};
    for(auto type:types) {
        auto sweep=[&](Vec2 a,Vec2 b,double r){return s.units.clearPath(a,b,r);};
        double radius=unitStats(type).radius;
        NavigationGrid local(s.map.width(),s.map.height(),radius,sweep), full(s.map.width(),s.map.height(),radius,sweep);
        auto check=[&] {
            assert(local.refresh(s.map) && full.refresh(s.map.walkRevision()));
            assert(local.walkable==full.walkable && local.edges==full.edges);
            FlowField a,b;
            a.build(local,goal); b.build(full,goal);
            // Identical graph traversal and tie ordering allow an exact comparison.
            assert(a.root==b.root && a.distance==b.distance && a.next==b.next);
            assert(!local.refresh(s.map));
        };
        check();
        for(auto kind:{BuildingType::Size1,BuildingType::Size2,BuildingType::Size3,BuildingType::Size4}) {
            auto left=s.buildings.place(kind,{0,0});
            auto adjacent=s.buildings.place(kind,{buildingTemplate(kind).size,0});
            assert(left && adjacent);
            assert(s.units.paint({s.map.width()-1,s.map.height()-1},Terrain::Blocked));
            check();
            assert(s.buildings.remove(left));
            assert(!local.refresh(s.map));
            s.buildings.cleanup(); check();
            assert(s.buildings.remove(adjacent));
            s.buildings.cleanup();
            assert(s.units.paint({s.map.width()-1,s.map.height()-1},Terrain::Walkable));
            check();
        }
        auto gate=s.buildings.place(BuildingType::Gate,{41,41});
        assert(gate); check();
        assert(s.buildings.toggleGate(gate)); check();
        assert(s.buildings.toggleGate(gate)); check();
        assert(s.buildings.remove(gate)); s.buildings.cleanup(); check();
        for(auto terrain:{Terrain::Blocked,Terrain::Walkable}) {
            for(int y=0;y<s.map.height();y+=3) for(int x=0;x<s.map.width();x+=3) s.map.setTerrain({x,y},terrain);
            check();
        }
    }
}
void queuedOrders() {
    Scene s;
    auto a=s.units.spawn(medium,{32,40});
    auto b=s.units.spawn(medium,{32,45});
    assert(a && b && s.units.appendMove({a},{33,40}));
    const auto& first=s.units.all()[0];
    const auto& second=s.units.all()[1];
    std::weak_ptr<Route> initial=first.route;
    assert(s.units.appendMove({a,b},{36,45}));
    assert(first.target->x==33 && first.queuedOrders.size()==1);
    assert(second.target->x==36 && second.queuedOrders.empty());
    assert(s.units.appendMove({a},{39,47}));
    assert(!s.units.appendMove({a},{-1,40}) && first.queuedOrders.size()==2);
    assert(!s.units.moveGroup({a},{-1,40}) && first.queuedOrders.size()==2);
    for(int i=0;i<30;++i) s.units.update(tick);
    assert(initial.expired() && first.route==second.route && first.queuedOrders.size()==1);
    s.units.stop(b);
    assert(!second.route && first.route);
    s.units.remove(b);
    s.units.cleanup();
    finish(s,{39,47});

    assert(s.units.moveGroup({a},{41,47}));
    assert(s.units.appendMove({a},{44,47}));
    assert(s.units.moveGroup({a},{40,43}) && first.queuedOrders.empty());
    assert(s.units.appendMove({a},{44,47}));
    assert(s.units.command({a},Order::Advance,{42,42}) && first.queuedOrders.empty());
    assert(s.units.appendMove({a},{44,47}));
    s.units.stop(a);
    s.units.update(tick);
    assert(first.queuedOrders.empty() && !first.route && !first.target);
    assert(s.units.appendMove({a},{43,47}) && s.units.appendMove({a},{44,47}));
    s.units.remove(a);
    assert(!first.route && first.queuedOrders.empty());
    s.units.cleanup();
    s.units.update(tick);
    assert(s.units.all().empty() && !s.units.observedRoute(medium,Team::Blue));
}

void queueLimit() {
    Scene s;
    auto a=s.units.spawn(medium,{40,40}),b=s.units.spawn(medium,{40,45});
    assert(a && b && s.units.appendMove({a},{41,40},Order::Advance));
    const auto& u=s.units.all()[0];
    assert(u.route->order==Order::Advance && u.queuedOrders.empty());
    for(int i=0;i<config::maxQueuedOrders;++i)
        assert(s.units.appendMove({a},{42,40},i%2 ? Order::Advance : Order::Move));
    assert(!s.units.appendMove({a,b},{44,42},Order::Advance));
    assert(u.target->x==41 && u.queuedOrders.size()==config::maxQueuedOrders);
    assert(u.queuedOrders.back().destination.x==42);
    assert(s.units.all()[1].route->order==Order::Advance);
    assert(!s.units.appendMove({b},{44,44},Order::Attack));
    assert(s.units.all()[1].queuedOrders.empty());
    s.units.stop(a);
    assert(!u.route && u.queuedOrders.empty());
}
void queuedBarrier(bool reopen,Order order) {
    Scene s;
    auto id=s.units.spawn(medium,{40,40});
    assert(id && s.units.moveGroup({id},{41,40}));
    assert(s.units.appendMove({id},{49,40},order));
    assert(s.units.appendMove({id},{41,44}));
    barrier(s,0);
    auto& u=s.units.all().front();
    for(int i=0;i<40 && u.target && u.target->x==41;++i) s.units.update(tick);
    assert(u.target && u.target->x==49 && u.queuedOrders.size()==1);
    for(int i=0;i<119;++i) s.units.update(tick);
    assert(u.waitSeconds>1.9 && u.target->x==49);
    if(reopen) {
        for(int y=38;y<=42;++y) s.map.setTerrain({45,y},Terrain::Walkable);
        s.units.update(tick);
        assert(u.waitSeconds<0 && u.target->x==49);
        for(int i=0;i<300 && u.target && u.target->x==49;++i) s.units.update(tick);
        assert(u.position.x>48.9);
    } else s.units.update(tick);
    assert(u.target && u.target->y==44 && u.queuedOrders.empty());
    finish(s,{41,44});
}
void orders() {
    Scene s;
    auto a=s.units.spawn(medium,{41,40}),b=s.units.spawn(medium,{43,40});
    auto small=s.units.spawn(UnitType::baseunit1,{45,40});
    assert(a && b && small && s.units.moveGroup({a,b,small},{50,44}));
    assert(s.units.moveGroup({b},{50,46}));
    assert(s.units.all()[0].target->y==44 && s.units.all()[1].target->y==46 && s.units.all()[2].target->y==44);
    s.units.stop(b);
    s.units.remove(small);
    s.units.cleanup();
    s.units.update(tick);
    assert(!s.units.all()[1].target && s.units.all().size()==2);
}
}
void testFlow() { expandedMap(); localEquivalence(); fieldCosts(); corridors(); for(auto type:types) { dynamicRoute(type); cornersAndDisplacement(type); } mixedRoutes(); orders(); queuedOrders(); queueLimit(); for(auto order:{Order::Move,Order::Advance}) { queuedBarrier(true,order); queuedBarrier(false,order); } }
