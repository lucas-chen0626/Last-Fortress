#include "FlowField.hpp"
#include "DoubleRadixHeap.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <utility>

namespace {
using Clock=std::chrono::steady_clock;
constexpr int dx[]={1,1,0,-1,-1,-1,0,1};
constexpr int dy[]={0,1,1,1,0,-1,-1,-1};
constexpr double infinity=std::numeric_limits<double>::infinity();
double gap(Vec2 a,Vec2 b) { return std::hypot(a.x-b.x,a.y-b.y); }
template<class Visit>
void nearby(const NavigationGrid& grid,Vec2 p,Visit visit) {
    int cx=int(std::round(p.x/config::navSpacing)),cy=int(std::round(p.y/config::navSpacing));
    for (int y=std::max(0,cy-2);y<=std::min(grid.rows-1,cy+2);++y)
        for (int x=std::max(0,cx-2);x<=std::min(grid.columns-1,cx+2);++x)
            visit(grid.index(x,y));
}
}
NavigationGrid::NavigationGrid(int width,int height,double r,Sweep test)
    : columns(int(width/config::navSpacing)+1),rows(int(height/config::navSpacing)+1),
      radius(r),sweep(std::move(test)) {}
Vec2 NavigationGrid::point(int i) const {
    return {(i%columns)*config::navSpacing,(i/columns)*config::navSpacing};
}
int NavigationGrid::neighbor(int i,int d) const { return i+dx[d]+dy[d]*columns; }
double NavigationGrid::cost(int d) const { return config::navSpacing*((d%2) ? std::sqrt(2.) : 1.); }
bool NavigationGrid::refresh(std::uint64_t version) {
    if (revision==version) return false;
    auto start=Clock::now();
    int n=columns*rows;
    walkable.resize(n);
    edges.assign(n,0);
    for(int i=0;i<n;++i) walkable[i]=clear(point(i),point(i));
    for(int i=0;i<n;++i) if(walkable[i]) {
        // Test each undirected edge once. The reverse direction is d+4.
        for(int d=0;d<4;++d) {
            int x=i%columns+dx[d],y=i/columns+dy[d];
            if(x<0 || x>=columns || y>=rows) continue;
            int j=neighbor(i,d);
            if(walkable[j] && clear(point(i),point(j))) {
                edges[i] |= static_cast<unsigned char>(1<<d);
                edges[j] |= static_cast<unsigned char>(1<<(d+4));
            }
        }
    }
    revision=version;
    buildMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    return true;
}
bool NavigationGrid::refresh(const Map& map) {
    const auto version=map.walkRevision();
    if(revision==version) return false;
    if(!revision || *revision>version) return refresh(version);
    auto start=Clock::now();
    std::vector<unsigned char> marked(edges.size(),0);
    std::vector<int> dirty;
    // Merge horizontal runs before dilation. Keep distant edits separate.
    // The radius covers node tests; one extra lattice step along BOTH axes
    // covers the origins of diagonal and cross-boundary edge sweeps.
    const double pad=radius+config::navSpacing;
    for(int y=0;y<map.height();++y) {
        for(int x=0;x<map.width();) {
            if(map.cellWalkRevision(x,y)<=*revision) { ++x; continue; }
            int begin=x++;
            while(x<map.width() && map.cellWalkRevision(x,y)>*revision) ++x;
            int x0=std::max(0,int(std::floor((begin-pad)/config::navSpacing)));
            int x1=std::min(columns-1,int(std::ceil((x+pad)/config::navSpacing)));
            int y0=std::max(0,int(std::floor((y-pad)/config::navSpacing)));
            int y1=std::min(rows-1,int(std::ceil((y+1+pad)/config::navSpacing)));
            for(int row=y0;row<=y1;++row) for(int col=x0;col<=x1;++col) {
                int i=index(col,row);
                if(!marked[i]) { dirty.push_back(i); marked[i]=1; }
            }
            if(dirty.size()>edges.size()/2) {
                refresh(version);
                buildMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                return true;
            }
        }
    }
    for(int i:dirty) walkable[i]=clear(point(i),point(i));
    for(int i:dirty) {
        for(int d=0;d<4;++d) {
            int x=i%columns+dx[d],y=i/columns+dy[d];
            if(x<0 || x>=columns || y>=rows) continue;
            int j=neighbor(i,d);
            auto forward=static_cast<unsigned char>(1<<d);
            auto backward=static_cast<unsigned char>(1<<(d+4));
            if(walkable[i] && walkable[j] && clear(point(i),point(j))) {
                edges[i]|=forward; edges[j]|=backward;
            } else {
                edges[i]&=static_cast<unsigned char>(~forward);
                edges[j]&=static_cast<unsigned char>(~backward);
            }
        }
    }
    revision=version;
    buildMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    return true;
}
void FlowField::build(const NavigationGrid& grid,Vec2 destination) {
    auto start=Clock::now();
    goal=destination;
    root=-1;
    double nearest=infinity;
    if(grid.clear(destination,destination)) nearby(grid,destination,[&](int i) {
        double d=gap(grid.point(i),destination);
        if(grid.walkable[i] && d<nearest && grid.clear(grid.point(i),destination)) {
            root=i; nearest=d;
        }
    });
    std::vector<FlowSeed> seeds;
    if(root>=0) seeds.push_back({root,0,destination});
    build(grid,seeds,grid,1);
    goal=destination;
    buildMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
void FlowField::build(const NavigationGrid& grid,const std::vector<FlowSeed>& seeds,
                      const NavigationGrid& physical,double multiplier,bool stopAtPhysical) {
    auto start=Clock::now();
    distance.assign(grid.walkable.size(),infinity);
    next.assign(distance.size(),-1);
    endpoints.resize(distance.size());
    root=seeds.empty() ? -1 : seeds.front().node;
    goal=seeds.empty() ? std::optional<Vec2>{} : seeds.front().endpoint;
    DoubleRadixHeap queue;
    for(const auto& seed:seeds) if(seed.cost<distance[seed.node]) {
        distance[seed.node]=seed.cost;
        endpoints[seed.node]=seed.endpoint;
        queue.push(seed.cost,seed.node);
    }
    while(!queue.empty()) {
        auto [length,i]=queue.popMin();
        if(length!=distance[i] || (stopAtPhysical && physical.walkable[i])) continue;
        for(int d=0;d<8;++d) if(grid.edges[i] & (1<<d)) {
            int j=grid.neighbor(i,d);
            double candidate=length+grid.cost(d)*((physical.edges[i] & (1<<d)) ? 1. : multiplier);
            if(candidate<distance[j]) {
                distance[j]=candidate;
                next[j]=i;
                queue.push(candidate,j);
            }
        }
    }
    buildMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
std::optional<Guidance> FlowField::guide(const NavigationGrid& grid,Vec2 p) const {
    if(root<0) return std::nullopt;
    if(grid.clear(p,*goal)) return Guidance{*goal,gap(p,*goal)};
    int best=-1;
    double score=infinity;
    nearby(grid,p,[&](int i) {
        if(!std::isfinite(distance[i])) return;
        double candidate=gap(p,grid.point(i))+distance[i];
        if(candidate>score+1e-8) return;
        if(best>=0 && std::abs(candidate-score)<=1e-8 && distance[i]>=distance[best]) return;
        if(grid.clear(p,grid.point(i))) { best=i; score=candidate; }
    });
    if(best<0) return std::nullopt;
    int hop=next[best];
    Vec2 waypoint=grid.point(best);
    if(hop>=0 && grid.clear(p,grid.point(hop))) waypoint=grid.point(hop);
    return Guidance{waypoint,score+gap(grid.point(root),*goal)};
}

std::optional<Guidance> FlowField::attackGuide(const NavigationGrid& grid,const NavigationGrid& physical,
                                               Vec2 p,double multiplier) const {
    if(root<0) return std::nullopt;
    int best=-1;
    double score=infinity;
    nearby(grid,p,[&](int i) {
        if(!std::isfinite(distance[i])) return;
        Vec2 q=grid.point(i);
        if(!grid.clear(p,q)) return;
        double candidate=distance[i]+gap(p,q)*(physical.clear(p,q)?1.:multiplier);
        if(candidate<score-1e-8 || (std::abs(candidate-score)<=1e-8 && best>=0 && distance[i]<distance[best])) {
            best=i; score=candidate;
        }
    });
    if(best<0) return std::nullopt;
    Vec2 q=grid.point(best);
    Vec2 hop=next[best]<0 ? endpoints[best] : grid.point(next[best]);
    // A crowd can pin a unit between a breach node and the wall. Aim through
    // the planned obstruction so the normal sweep identifies it from here.
    if(gap(p,q)<1e-7 || physical.clear(p,hop)) {
        q=hop;
    } else if(physical.walkable[best]) {
        if(!physical.clear(q,hop)) {
            if(grid.clear(p,hop)) q=hop;
        } else if(next[best]>=0 && next[next[best]]<0) {
            // At a terminal corner a rear unit can pin us short of q. Advance
            // partway along the clear final edge if the direct shortcut clips it.
            Vec2 mid{(q.x+hop.x)*.5,(q.y+hop.y)*.5};
            if(physical.clear(p,mid)) q=mid;
        }
    }
    return Guidance{q,score};
}
