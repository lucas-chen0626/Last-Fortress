#include "Units.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <iostream>
#include <numeric>

using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
void report(const char* name,std::vector<double> samples) {
    std::sort(samples.begin(),samples.end());
    std::cout<<name<<" n="<<samples.size()<<" mean/p95/max ms: "
             <<std::accumulate(samples.begin(),samples.end(),0.)/samples.size()<<" / "
             <<samples[size_t(std::ceil(.95*samples.size()))-1]<<" / "<<samples.back()<<"\n";
}
int main() {
    Map map;
    BuildingManager buildings(map);
    Units units(map,buildings);
    for(int y=0;y<64;++y) for(int x=0;x<64;++x) map.setTerrain({x,y},Terrain::Walkable);
    for(int i=0;i<150;++i) assert(units.place(BuildingType::Size1,{i%50,60+i/50}));
    std::set<UnitId> sides[2];
    for(int side=0;side<2;++side) for(int i=0;i<125;++i) {
        int t=i%3,k=i/3;
        constexpr int columns[]={10,9,8};
        constexpr double pitch[]={1,1.9,2.9}, top[]={8,18,33};
        sides[side].insert(units.spawn(static_cast<UnitType>(t),
            {2.+34*side+(k%columns[t])*pitch[t],top[t]+(k/columns[t])*pitch[t]},static_cast<Team>(side)));
    }
    assert(!sides[0].count(0) && !sides[1].count(0));
    auto start=Clock::now();
    assert(units.command(sides[0],Order::Advance,{60,30}));
    assert(units.command(sides[1],Order::Advance,{4,30}));
    std::cout<<"Cold start, two orders / six fields ms: "<<elapsed(start)<<"\n";
    std::vector<double> clean,dirty;
    for(int t=0;t<150;++t) {
        bool edit=t%5==0;
        if(edit) units.paint({31,32},t%10==0 ? Terrain::Blocked : Terrain::Walkable);
        start=Clock::now();
        buildings.update(1./60); units.update(1./60); units.cleanup(); buildings.cleanup();
        (edit?dirty:clean).push_back(elapsed(start));
    }
    report("Steady",clean); report("Terrain changed",dirty);
}
