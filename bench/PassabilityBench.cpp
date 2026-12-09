#include "Game.hpp"
#include <allegro5/allegro_primitives.h>
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

double benchNavMs=0;
using Clock=std::chrono::steady_clock;
void measure(int count,int scenario) {
    Game g;
    for(int y=0;y<64;++y) for(int x=0;x<64;++x)
        g.map.setTerrain({x,y},Terrain::Walkable);
    for(int i=0;i<150;++i) assert(g.units.place(BuildingType::Size1,{i%50,60+i/50}));
    std::set<UnitId> ids;
    for(int i=0;i<count;++i) {
        int t=i%3,k=i/3;
        constexpr int cols[]={36,22,16};
        constexpr double pitch[]={.9,1.85,2.85},top[]={2,9,26};
        auto id=g.units.spawn(static_cast<UnitType>(t),
            {2+(k%cols[t])*pitch[t],top[t]+(k/cols[t])*pitch[t]});
        assert(id); ids.insert(id);
    }
    assert(g.units.moveGroup(ids,{59,24}));
    std::vector<Cell> stroke;
    if(scenario==2) g.map.visitLine({33,57},{56,57},[&](Cell c){stroke.push_back(c);});
    if(scenario==3) {
        for(int y=0;y<60;y+=2) for(int x=0;x<64;x+=2) {
            if(std::hypot(x-59.,y-24.)<6) continue;
            bool vacant=true;
            for(const auto& u:g.units.all())
                if(std::hypot(x+.5-u.position.x,y+.5-u.position.y)<unitStats(u.type).radius+5) vacant=false;
            if(vacant) stroke.push_back({x,y});
        }
    }
    for(int i=0;i<48;++i) {
        bool add=i%2==0;
        if(scenario<2) {
            for(int k=0;k<(scenario==0?1:8);++k) {
                Cell c{47+(k%4)*3,32+(k/4)*3};
                if(add) assert(g.units.place(BuildingType::Size2,c));
                else assert(g.buildings.remove(g.map.buildingAt(c)));
            }
            if(!add) g.tick(); // Cleanup publishes removals at the end of this tick.
        } else for(auto c:stroke) assert(g.units.paint(c,add?Terrain::Blocked:Terrain::Walkable));
        assert(g.units.navigation().revision!=g.map.walkRevision());
        auto start=Clock::now();
        g.tick();
        double elapsed=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        double grid=0,field=0;
        for(int t=0;t<3;++t) {
            auto type=static_cast<UnitType>(t);
            assert(g.units.navigation(type).revision==g.map.walkRevision() && g.units.activeFlow(type).root>=0);
            grid+=g.units.navigation(type).buildMs; field+=g.units.activeFlow(type).buildMs;
        }
        for(const auto& u:g.units.all()) assert(u.target);
        std::cout<<count<<','<<scenario<<','<<(add?"add":"remove")<<','<<i<<','<<grid<<','<<field<<','<<benchNavMs<<','<<elapsed<<'\n';
    }
    g.showFlow=true; g.render();
}
int main() {
    assert(al_init() && al_init_primitives_addon() && al_init_font_addon());
    assert(al_install_keyboard() && al_install_mouse());
    std::cout<<"units,scenario,action,sample,grid,dijkstra,navigation,tick\n"<<std::fixed<<std::setprecision(6);
    for(int count:{250,500}) for(int scenario=0;scenario<4;++scenario) measure(count,scenario);
    al_uninstall_system();
}
