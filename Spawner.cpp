#include "Spawner.hpp"
#include "Config.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <numeric>
#include <sstream>

namespace {
using namespace spawnConfig;
bool valid(SpawnArea a) {
    return std::isfinite(a.center.x) && std::isfinite(a.center.y) &&
           std::isfinite(a.width) && std::isfinite(a.height) && a.width>0 && a.height>0;
}
template<class T> bool number(const std::string& s,T& value) {
    auto end=s.data()+s.size();
    auto r=std::from_chars(s.data(),end,value);
    return r.ec==std::errc{} && r.ptr==end && std::isfinite(value);
}
// Units::spawn checks solid terrain, blocking buildings and all live units.
// Also keep new bodies clear of open gates and passable traps.
bool overlapsBuilding(const Map& map,Vec2 p,double r) {
    for(int y=int(p.y-r);y<=int(p.y+r);++y)
        for(int x=int(p.x-r);x<=int(p.x+r);++x) if(map.buildingAt({x,y})) {
            double dx=p.x-std::clamp(p.x,double(x),x+1.);
            double dy=p.y-std::clamp(p.y,double(y),y+1.);
            if(dx*dx+dy*dy<r*r) return true;
        }
    return false;
}
}

std::optional<SpawnRequest> parseSpawn(std::string text,std::optional<Vec2> mouse) {
    for(char& c:text) if(c>='A' && c<='Z') c=char(c-'A'+'a');
    std::istringstream in(text);
    std::vector<std::string> t;
    for(std::string token;in>>token;) t.push_back(token);
    SpawnRequest req;
    if(t.size()<3 || t[0]!="spawn" || !number(t[2],req.count) ||
       req.count<1 || req.count>maxCheatCount) return {};
    for(auto k:kinds) if(t[1]==k.name) req.type=k.type;
    if(!req.type && t[1]!="mixed") return {};
    auto options=std::find_if(t.begin()+3,t.end(),[](const auto& s){
        return s=="batch" || s=="interval";
    });
    bool hasInterval=false;
    for(auto it=options;it!=t.end();it+=2) {
        if(t.end()-it<2) return {};
        if(*it=="batch" && !req.batch) {
            if(!number(it[1],req.batch) || req.batch<=0) return {};
        } else if(*it=="interval" && !hasInterval) {
            if(!number(it[1],req.interval) || req.interval<=0) return {};
            hasInterval=true;
        } else return {};
    }
    if(hasInterval && !req.batch) req.batch=1;
    t.erase(options,t.end());
    if(t.size()==3) t.push_back("all");
    size_t next=4;
    if(t[3]=="all") {
        for(auto z:zones) req.areas.push_back(z.area);
    } else if(t[3]=="mouse") {
        if(!mouse) return {};
        req.areas.push_back({*mouse,width,height});
    } else {
        for(auto z:zones) if(t[3]==z.name) req.areas.push_back(z.area);
        if(req.areas.empty()) {
            Vec2 p{};
            if(t.size()<5 || !number(t[3],p.x) || !number(t[4],p.y)) return {};
            req.areas.push_back({p,width,height});
            next=5;
        }
    }
    if(t.size()!=next && t.size()!=next+2) return {};
    for(auto& a:req.areas) {
        if(t.size()>next && (!number(t[next],a.width) || !number(t[next+1],a.height))) return {};
        if(!valid(a)) return {};
    }
    return req;
}

void Spawner::place(UnitType type,int count,SpawnArea a,std::set<UnitId>& ids) {
    if(count<=0 || !valid(a)) return;
    const double r=unitStats(type).radius;
    double x=std::max(0.,a.center.x-a.width/2), y=std::max(0.,a.center.y-a.height/2);
    double w=std::min(double(world.width()),a.center.x+a.width/2)-x;
    double h=std::min(double(world.height()),a.center.y+a.height/2)-y;
    if(w<2*r || h<2*r) return;

    // Shuffle disjoint slots and jitter inside each. Never retry the same slot
    // in this pass, even when a region is completely blocked.
    int nx=int(w/(2*r)),ny=int(h/(2*r));
    double dx=w/nx,dy=h/ny;
    std::vector<int> slots(nx*ny);
    std::iota(slots.begin(),slots.end(),0);
    std::shuffle(slots.begin(),slots.end(),rng);
    std::uniform_real_distribution<double> offsetX(r,dx-r),offsetY(r,dy-r);
    auto budget=std::min<long long>(nx*ny,1LL*count*attemptsPerUnit);
    for(int i=0;i<budget && count>0;++i) {
        int slot=slots[i];
        Vec2 p{x+slot%nx*dx+offsetX(rng),y+slot/nx*dy+offsetY(rng)};
        if(overlapsBuilding(world,p,r)) continue;
        if(auto id=army.spawn(type,p,Team::Red,Behavior::Horde)) {
            ids.insert(id);
            --count;
        }
    }
}

SpawnResult Spawner::spawn(const SpawnRequest& req) {
    SpawnResult result;
    if(req.count<=0 || req.areas.empty()) return result;
    std::set<UnitId> ids;
    int n=int(req.areas.size());
    const auto& weights=req.mix;
    std::discrete_distribution<int> choose;
    if(!req.type) {
        if(std::any_of(weights.begin(),weights.end(),[](int n){return n<0;}) ||
           std::none_of(weights.begin(),weights.end(),[](int n){return n>0;})) return result;
        choose=std::discrete_distribution<int>(weights.begin(),weights.end());
    }
    for(int i=0;i<n;++i) {
        int count=req.count/n+(i<req.count%n);
        auto before=ids.size();
        if(req.type) {
            for(auto k:kinds) if(k.type==*req.type) place(k.type,count,req.areas[i],ids);
        } else {
            std::array<int,std::size(kinds)> counts{};
            for(int j=0;j<count;++j) ++counts[choose(rng)];
            for(size_t j=0;j<counts.size();++j) place(kinds[j].type,counts[j],req.areas[i],ids);
        }
        result.perArea.push_back(int(ids.size()-before));
    }
    result.spawned=int(ids.size());
    result.siege=!ids.empty() && army.command(ids,Order::Siege);
    return result;
}

void SpawnScheduler::generate(Job& job,int& slots) {
    auto& req=job.request;
    auto& p=job.progress;
    req.count=req.batch ? std::min(p.remaining,req.batch) : p.remaining;
    req.count=std::min(req.count,slots);
    auto result=spawner.spawn(req);
    generated+=result.spawned;
    slots-=result.spawned;
    p.remaining-=result.spawned;
    if(result.spawned && !result.siege) p.missingTarget=true;
    job.emptyBatches=result.spawned ? 0 : job.emptyBatches+1;
    p.stopped=job.emptyBatches>=spawnConfig::maxEmptyBatches;
    // Rotate the first area for the next remainder, even if this one was full.
    auto offset=req.count%req.areas.size();
    std::rotate(req.areas.begin(),req.areas.begin()+offset,req.areas.end());
}

SpawnProgress SpawnScheduler::start(SpawnRequest request,int slots) {
    int total=request.count;
    if(total<=0 || request.areas.empty() || request.batch<0 ||
       !std::isfinite(request.interval) || request.interval<=0)
        return {total,total,false,true};
    Job job{std::move(request),{total,total}};
    if(slots>0) generate(job,slots);
    else job.firstDue=true; // Full at launch. Do not charge a failed attempt.
    auto progress=job.progress;
    if(job.request.batch && progress.remaining) jobs.push_back(std::move(job));
    return progress;
}

std::vector<SpawnProgress> SpawnScheduler::update(double seconds,int slots) {
    std::vector<SpawnProgress> finished;
    if(seconds<=0 || !std::isfinite(seconds)) return finished;
    for(auto& job:jobs) {
        if(slots<=0) break;
        // Resolve sub-tick intervals at the simulation frequency.
        double interval=std::max(job.request.interval,1.0/config::hz);
        job.elapsed+=job.firstDue ? interval : seconds;
        job.firstDue=false;
        while(slots>0 && job.elapsed+1e-10>=interval) {
            job.elapsed-=interval;
            generate(job,slots);
            if(job.progress.stopped || !job.progress.remaining) {
                finished.push_back(job.progress);
                break;
            }
        }
    }
    jobs.erase(std::remove_if(jobs.begin(),jobs.end(),[](const Job& job){
        return job.progress.stopped || !job.progress.remaining;
    }),jobs.end());
    return finished;
}

int SpawnScheduler::pending() const {
    int count=0;
    for(const auto& job:jobs) count+=job.progress.remaining;
    return count;
}
