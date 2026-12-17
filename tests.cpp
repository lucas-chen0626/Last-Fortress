#include "Camera.hpp"
#include "RenderItem.hpp"
#include "FieldVisualConfig.hpp"
#include "BuildingManager.hpp"
#include <limits>
#include <set>
#include <stdexcept>
#include <cassert>
#include <cmath>
#include <iostream>
#include <sstream>

bool close(double a, double b) { return std::abs(a-b) < 1e-8; }
template<class F> bool rejects(F f) {
    try { f(); } catch (const std::invalid_argument&) { return true; }
    return false;
}

void testBuildings() {
    using T = BuildingType;
    for (T type : {T::Size1,T::Size2,T::Size3,T::Size4,T::Gate,T::Trap}) {
        const int side = type <= T::Size4 ? static_cast<int>(type)+1 : 1;
        Building b(1,type,{10,-2});
        assert(b.type()==type && b.footprint().size()==side);
        assert(b.maxHP()==100*side && b.hp()==b.maxHP());
        assert(b.blocksMovement()==(type!=T::Trap));
        assert(b.setBlocking(false)==(type==T::Gate));
        assert(b.blocksMovement()==(type!=T::Gate && type!=T::Trap));
        std::set<std::pair<int,int>> cells;
        b.footprint().forEachCell([&](Cell c) {
            assert(c.x>=10 && c.x<10+side && c.y>=-2 && c.y<-2+side);
            assert(cells.emplace(c.x,c.y).second);
        });
        assert(static_cast<int>(cells.size())==side*side);
        assert(b.footprint().anchor().x==10 && b.footprint().anchor().y==-2);
        assert(b.footprint().center().x==10+side/2.0 && b.footprint().center().y==-2+side/2.0);
    }
    assert(buildingTemplate(T::Base).size==4);
    Building gate(1,T::Gate,{0,0}), other(2,T::Gate,{3,0});
    assert(gate.id()!=other.id() && gate.setBlocking(false) && gate.applyDamage(25));
    assert(gate.hp()==75 && other.hp()==100 && other.blocksMovement());
    assert(gate.applyDamage(100) && gate.state()==BuildingState::PendingRemoval);
    assert(gate.hp()==0 && !gate.blocksMovement() && !gate.applyDamage(1) && !gate.setBlocking(true));
    assert(buildingTemplate(T::Gate).blocksMovement && buildingTemplate(T::Gate).maxHP==100);
    assert(rejects([] { Building b(0,T::Gate,{0,0}); }));
    assert(rejects([] { buildingTemplate(static_cast<T>(99)); }));
    for (int size : {0,5}) assert(rejects([&] { Footprint f({0,0},size); }));
    assert(rejects([] { Footprint f({std::numeric_limits<int>::max(),0},2); }));
    for (double hp : {0.,-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}) {
        assert(rejects([&] { BuildingTemplate{1,hp,true,false}.validate(); }));
        assert(!other.applyDamage(hp));
    }
    other.requestRemoval();
    assert(other.state()==BuildingState::PendingRemoval && other.blocksMovement());
}

void testManager() {
    using T = BuildingType;
    Map map;
    {
        BuildingManager manager(map);
        auto rev = map.walkRevision();
        assert(!manager.place(T::Size2,{4,3})); // Only the final cell hits the red wall.
        assert(!manager.place(T::Size2,{map.width()-1,map.height()-1}) && !manager.place(T::Trap,{-1,0}));
        assert(!manager.place(static_cast<T>(99),{0,0}) && map.canBuild({4,3}));
        assert(map.walkRevision()==rev);
        for (auto type : {T::StoneWall,T::WoodWall,T::Size2,T::Size3,T::Size4,T::StoneGate,T::WoodGate,T::ElectricTrap,T::Base,
                          T::Turret,T::MachineGunTower,T::CannonTower,T::FlameTower,T::PiercingTower}) {
            assert(buildingTemplate(type).buildPrice>0);
            int side=buildingTemplate(type).size;
            Cell a{map.width()-side,map.height()-side};
            auto id=manager.place(type,a);
            assert(id && manager.find(id));
            Footprint(a,side).forEachCell([&](Cell c) {
                assert(map.buildingAt(c)==id && !map.canBuild(c));
                assert(map.isWalkable(c)==(type==T::Trap));
            });
            assert(!manager.place(T::Size1,{map.width()-1,map.height()-1}) && !map.setTerrain(a,Terrain::Blocked));
            assert(manager.toggleGate(id)==isGate(type));
            assert(manager.remove(id) && !manager.remove(id) && !manager.toggleGate(id));
            manager.update(1.0/60);
            assert(!manager.find(id) && !map.canBuild(a));
            assert(map.isWalkable(a)==(type==T::Trap || isGate(type)));
            manager.cleanup();
            manager.cleanup();
            assert(map.canBuild(a) && !map.buildingAt(a));
        }
        rev = map.walkRevision();
        auto trap=manager.place(T::Trap,{0,0});
        auto gate=manager.place(T::Gate,{1,0});
        assert(trap && gate && map.walkRevision()==rev+1);
        assert(manager.toggleGate(gate) && map.walkRevision()==rev+2);
        std::ostringstream out;
        map.write(out);
        assert(out.str().substr(0,2)=="00");
        assert(manager.remove(trap));
        manager.cleanup();
        auto newId=manager.place(T::Trap,{0,0});
        assert(newId>gate && !manager.remove(trap) && map.buildingAt({1,0})==gate);
    }
    assert(map.canBuild({0,0}) && map.canBuild({1,0}));
    for (int total : {150,300,500}) {
        BuildingManager manager(map);
        BuildingId previous=0;
        for (int round=0;round<2;++round) {
            int count=0;
            for (int y=0;y<map.height() && count<total;++y)
                for (int x=0;x<map.width() && count<total;++x)
                    if (auto id=manager.place(T::Size1,{x,y})) {
                        assert(id>previous);
                        previous=id;
                        ++count;
                    }
            assert(count==total);
            manager.update(1.0/60);
            manager.forEachAlive([&](const Building& b) { assert(manager.remove(b.id())); --count; });
            assert(count==0);
            manager.cleanup();
            for (int y=0;y<map.height();++y) for (int x=0;x<map.width();++x)
                assert(!map.buildingAt({x,y}));
        }
    }
}

void testUnits();
void testRadixHeap();
void testFlow();
void testCombat();
void testFieldArt() {
    using namespace fieldArt;
    using B=BuildingType;
    using U=UnitType;
    assert(playerDirection({0,-1})==0 && playerDirection({1,.4})==1);
    assert(playerDirection({-.2,1})==2 && playerDirection({-1,0})==3);
    bool seen[2]={};
    for(int id=1;id<=64;++id) {
        int a=skin(U::NormalZombie,id,123);
        assert((a==0 || a==1) && a==skin(U::FastZombie,id,123));
        seen[a]=true;
        assert(skin(U::HeavyZombie,id,123)==2 && skin(U::BossZombie,id,123)==bossSkin && skin(U::Player,id,123)==-1);
    }
    assert(seen[0] && seen[1]);
    double interval=weapon(U::BossZombie).interval;
    for(int d=0;d<8;++d) {
        assert(bossAttackFrame(interval,interval,false,d)==16+d);
        assert(bossAttackFrame(bossWindup,interval,true,d)==25+d);
        assert(bossAttackFrame(bossWindup,interval,false,d)==-1);
        assert(bossAttackFrame(0,interval,true,d)==-1);
        assert(bossAttackFrame(interval/2,interval,true,d)==-1);
    }
    Map map;
    BuildingManager b(map);
    auto outside=[&](int x,int y){return gateDirection(map,b,{x,y},Team::Blue);};
    assert(outside(28,20)==North); // With no friendly base, use the map center.
    assert(b.place(B::Base,{19,19}));
    assert(outside(20,12)==North && outside(20,28)==South);
    assert(outside(28,20)==East && outside(12,20)==West);
    assert(b.place(B::Wall,{28,19},Team::Red));
    assert(!b.wallAt({28,19},Team::Blue));
    assert(b.place(B::Wall,{29,20}));
    assert(outside(28,20)==North);
    assert(!b.wallAt({-1,0},Team::Blue));
}
void testEconomy();
void testSurvival();
void testSpawner();
int main() {
    testEconomy();
    testSurvival();
    testSpawner();
    testFieldArt();
    testRadixHeap();
    testCombat();
    testFlow();
    testUnits();
    testManager();
    testBuildings();
    Map map;
    assert(map.width()==config::columns && map.height()==config::rows);
    assert(!map.isWalkable({5,4}) && map.isWalkable({4,4}));
    assert(Map::worldToCell({-.01,1.0}).x==-1);
    assert(Map::worldToCell({0,1.0}).y==1);
    std::ostringstream before, after;
    map.write(before);
    for (Cell c : {Cell{-1,0},{map.width(),0},{0,map.height()}}) {
        assert(!map.isWalkable(c) && !map.setTerrain(c,Terrain::Blocked));
    }
    map.write(after);
    assert(before.str()==after.str());
    for(Cell end:{Cell{13,10},{7,10},{10,15},{10,5},{16,16},{16,7},{8,17},{7,7},{10,10}}) {
        Cell start{10,10},prev=start;
        std::set<std::pair<int,int>> cells;
        map.visitWallLine(start,end,[&](Cell c){
            if(!cells.empty()) assert(std::abs(c.x-prev.x)+std::abs(c.y-prev.y)==1);
            assert(cells.emplace(c.x,c.y).second);
            prev=c;
        });
        assert(prev.x==end.x && prev.y==end.y);
        map.visitWallLine(end,start,[&](Cell c){assert(cells.erase({c.x,c.y})==1);});
        assert(cells.empty());
    }
    map.paintLine({0,0},{20,0},Terrain::Blocked);
    map.setTerrain({10,0},Terrain::Walkable);
    for (int x=0;x<=20;++x) assert(map.isWalkable({x,0})==(x==10));
    assert(map.isWalkable({0,1}));
    std::stringstream data;
    map.write(data);
    std::string row;
    for (int y=0; y<map.height(); ++y) {
        assert(std::getline(data,row) && row.size()==static_cast<size_t>(map.width()));
        for (int x=0;x<map.width();++x) assert(row[x]==(map.isWalkable({x,y})?'0':'1'));
    }
    assert(!std::getline(data,row));

    Vec2 bounds{double(map.width()),double(map.height())};
    for(double ratio:{1.,.9,.8,.7}) {
        Camera view({1280,720},bounds,ratio);
        auto delta=view.projectDelta({1,1});
        assert(close(delta.x,config::initialScale) && close(delta.y,config::initialScale*ratio));
        SpritePlacement sprite(view,{10,20},{128,209},2,136);
        auto foot=sprite.screen({128,209}),tip=sprite.screen({196,141});
        assert(close(foot.x,10*delta.x) && close(foot.y,20*delta.y));
        assert(close(tip.x-foot.x,delta.x) && close(foot.y-tip.y,delta.x));
        view.drag({300,240});
        Vec2 cursor{615,343};
        auto ground=view.toWorld(cursor);
        view.zoom(cursor,1.5);
        assert(close(view.toScreen(ground).x,cursor.x) && close(view.toScreen(ground).y,cursor.y));
        view.drag({35,23});
        assert(close(view.toScreen(ground).x,cursor.x-35) && close(view.toScreen(ground).y,cursor.y-23));
        auto center=view.toWorld({640,360});
        view.resize({1920,1080});
        assert(close(view.toScreen(center).x,960) && close(view.toScreen(center).y,540));
        view.drag({100000,100000});
        auto edge=view.toWorld({1920,1080});
        assert(close(edge.x,bounds.x) && close(edge.y,bounds.y));
        view.zoom(cursor,.001);
        assert(close(view.toScreen({48,48}).y,540));
    }
    assert(buildingDepth(Footprint({5,7},1))==7.5);
    assert(buildingDepth(Footprint({5,7},2))==8.5);
    assert(buildingDepth(Footprint({5,7},3),-.25)==9.25);
    std::vector<RenderItem> items={{8.5,RenderItem::Actor,2},{7,RenderItem::Actor,4},
        {8.5,RenderItem::Structure,3},{8.5,RenderItem::Actor,1},{50,RenderItem::Ground,5}};
    std::sort(items.begin(),items.end());
    assert(items[0].id==5 && items[1].id==4 && items[2].id==3 && items[3].id==1 && items[4].id==2);

    Camera dragCamera({320,240},bounds);
    for (double zoomFactor : {1., 2.}) {
        dragCamera.zoom({0,0},zoomFactor);
        Vec2 target{24,20};
        Vec2 beforeDrag = dragCamera.toScreen(target);
        dragCamera.drag({17,9});
        dragCamera.drag({0,0});
        Vec2 afterDrag = dragCamera.toScreen(target);
        assert(close(beforeDrag.x-afterDrag.x,17*config::dragSensitivity));
        assert(close(beforeDrag.y-afterDrag.y,9*config::dragSensitivity));
        dragCamera.drag({-17,-9});
        assert(close(dragCamera.toScreen(target).x,beforeDrag.x));
        assert(close(dragCamera.toScreen(target).y,beforeDrag.y));
    }
    dragCamera.drag({-100000,-100000});
    assert(close(dragCamera.toWorld({0,0}).x,0) && close(dragCamera.toWorld({0,0}).y,0));

    Camera resized({1280,720},bounds);
    resized.drag({800,700});
    resized.zoom({640,360},1.25);
    auto middle=resized.toWorld({640,360});
    for(Vec2 size:{Vec2{1920,1080},Vec2{1600,1200},Vec2{1280,720}}) {
        resized.resize(size);
        auto p=resized.toScreen(middle);
        assert(close(p.x,size.x/2) && close(p.y,size.y/2));
        assert(close(resized.toScreen({middle.x+1,middle.y}).x-p.x,config::initialScale*1.25));
        auto corner=resized.toScreen(resized.toWorld({size.x-1,size.y-1}));
        assert(close(corner.x,size.x-1) && close(corner.y,size.y-1));
    }
    resized.zoom({640,360},.001);
    resized.resize({1920,1080});
    auto mapCenter=resized.toScreen({bounds.x/2,bounds.y/2});
    assert(close(mapCenter.x,960) && close(mapCenter.y,540));
    resized.resize({0,0});
    assert(resized.viewportSize().x==1920 && resized.viewportSize().y==1080);

    Camera camera({1280,720},bounds);
    camera.move({1,1},0.5);
    Vec2 anchor{311,217}, world=camera.toWorld(anchor);
    camera.zoom(anchor,1.25);
    assert(close(camera.toWorld(anchor).x,world.x) && close(camera.toWorld(anchor).y,world.y));
    for (double factor : {2.,.7,100.,.001}) {
        camera.zoom(anchor,factor);
        Vec2 p=camera.toWorld(camera.toScreen(Map::cellCenter({14,31})));
        assert(close(p.x,14.5) && close(p.y,31.5));
        Cell c=Map::worldToCell(p);
        assert(c.x==14 && c.y==31);
    }
    camera.move({1,1},100);
    // Center the map on axes that fit. Otherwise clamp to the far edge.
    Vec2 center=camera.toScreen({bounds.x/2,bounds.y/2});
    assert(close(center.x,640) && close(center.y,std::min(360.,720-bounds.y*config::minScale*config::groundYScale/2)));
    camera.zoom(anchor,100);
    for (int x : {-1,1}) for (int y : {-1,1}) {
        camera.move({double(x),double(y)},100);
        Vec2 corner=camera.toWorld({x<0?0.:1280.,y<0?0.:720.});
        assert(close(corner.x,x<0?0.:bounds.x) && close(corner.y,y<0?0.:bounds.y));
    }
    std::cout << "Building, map, export, brush and camera checks passed\n";
}
