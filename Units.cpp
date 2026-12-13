#include "Units.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
constexpr UnitStats templates[] = {
    // Name       radius  separation  speed  weight  maxHP (armor and weapons in Combat.hpp)
    {"baseunit1",  .375,     .375,    2.25,    1,     45},
    {"baseunit2",  .875,    1,        2.25,    4,    150},
    {"baseunit3", 1.375,    1,        1.875,   9,    400},
    {"Player",     .375,     .375,    2.25,    1,    100}
};
Vec2 add(Vec2 p, Vec2 d) { return {p.x+d.x,p.y+d.y}; }
Vec2 sub(Vec2 a, Vec2 b) { return {a.x-b.x,a.y-b.y}; }
Vec2 mul(Vec2 d,double k) { return {d.x*k,d.y*k}; }
double dot(Vec2 a,Vec2 b) { return a.x*b.x+a.y*b.y; }
double length(Vec2 d) { return std::hypot(d.x,d.y); }
bool intersects(Vec2 p,double radius,Cell a,int side) {
    Vec2 nearest{std::clamp(p.x,double(a.x),double(a.x+side)),
                 std::clamp(p.y,double(a.y),double(a.y+side))};
    Vec2 d=sub(p,nearest);
    return dot(d,d)<radius*radius;
}
// Segment against the interior of an axis-aligned rectangle (tangency is legal).
bool crosses(Vec2 p,Vec2 delta,Vec2 lo,Vec2 hi) {
    double enter=0, leave=1;
    auto axis=[&](double x,double d,double lower,double upper) {
        if (d==0) return x>lower && x<upper;
        double t0=(lower-x)/d,t1=(upper-x)/d;
        enter=std::max(enter,std::min(t0,t1));
        leave=std::min(leave,std::max(t0,t1));
        return enter<leave;
    };
    return axis(p.x,delta.x,lo.x,hi.x) && axis(p.y,delta.y,lo.y,hi.y);
}
// A square expanded by a disk is two strips plus four rounded corners.
bool sweptCell(Vec2 p,Vec2 d,double r,int x,int y) {
    if (crosses(p,d,{x-r,double(y)},{x+1+r,double(y+1)}) ||
        crosses(p,d,{double(x),y-r},{double(x+1),y+1+r})) return true;
    double squared=dot(d,d);
    for (int cy=y;cy<=y+1;++cy) for (int cx=x;cx<=x+1;++cx) {
        Vec2 v=sub({double(cx),double(cy)},p);
        double t=squared ? std::clamp(dot(v,d)/squared,0.,1.) : 0;
        Vec2 gap=sub(v,mul(d,t));
        if (dot(gap,gap)<r*r) return true;
    }
    return false;
}
}
const UnitStats& unitStats(UnitType type) {
    if (type<UnitType::baseunit1 || type>UnitType::Player) throw std::invalid_argument("Invalid unit type");
    return templates[static_cast<int>(type)];
}
bool Units::clearPath(Vec2 p,Vec2 q,double r) const {
    return sweepPath(p,q,r,nullptr);
}
bool Units::sweepPath(Vec2 p,Vec2 q,double r,const Team* team,BuildingId* hit) const {
    double nearest=std::numeric_limits<double>::infinity();
    auto inside=[&](Vec2 a) {
        return a.x>=r && a.y>=r && a.x<=map.width()-r && a.y<=map.height()-r;
    };
    if (!(r>0) || !inside(p) || !inside(q)) return false;
    Vec2 d=sub(q,p);
    for (int y=int(std::min(p.y,q.y)-r);y<=int(std::max(p.y,q.y)+r);++y)
        for (int x=int(std::min(p.x,q.x)-r);x<=int(std::max(p.x,q.x)+r);++x)
            if (!map.isWalkable({x,y}) && sweptCell(p,d,r,x,y)) {
                if(!team) return false;
                auto b=buildings.find(map.buildingAt({x,y}));
                if(!b || b->team==*team || b->life.invincible) return false;
                if(hit) {
                    const Vec2 v{std::clamp(p.x,double(x),x+1.)-p.x,std::clamp(p.y,double(y),y+1.)-p.y};
                    if(dot(v,v)<nearest) { nearest=dot(v,v); *hit=b->id(); }
                }
            }
    return true;
}
UnitId Units::spawn(UnitType t,Vec2 p,Team team) {
    double r=unitStats(t).radius;
    if (!nextId || !clearPath(p,p,r)) return 0;
    for (const auto& u:units)
        if (!u.removed && length(sub(p,u.position))<r+unitStats(u.type).radius) return 0;
    Unit u{};
    u.id=nextId; u.type=t; u.position=p; u.team=team;
    u.life={double(unitStats(t).maxHP),combat::armor[static_cast<size_t>(t)],false,1};
    units.push_back(u);
    return nextId++;
}
Unit* Units::find(UnitId id) {
    auto it=std::lower_bound(units.begin(),units.end(),id,[](const Unit& u,UnitId i){return u.id<i;});
    return it!=units.end() && it->id==id && !it->removed ? &*it : nullptr;
}
NavigationGrid Units::makeGrid(UnitType type) {
    return {map.width(),map.height(),unitStats(type).radius,
            [this](Vec2 a,Vec2 b,double r) {return clearPath(a,b,r);}};
}
void Units::move(UnitId id,Vec2 p) { moveGroup({id},p); }

bool Units::moveGroup(const std::set<UnitId>& ids,Vec2 p) {
    return command(ids,Order::Move,p);
}
bool Units::appendMove(const std::set<UnitId>& ids,Vec2 destination,Order order) {
    if(order!=Order::Move && order!=Order::Advance) {
        navStatus="Only Move and A-move can queue";
        return false;
    }
    if(!map.isInside(Map::worldToCell(destination)) || ids.empty())
        return command(ids,order,destination);
    std::set<UnitId> idle;
    bool queued=false,full=false;
    for(auto id:ids) {
        auto u=find(id);
        if(!u) continue;
        if(!u->route) idle.insert(id);
        else if(u->queuedOrders.size()>=config::maxQueuedOrders) full=true;
        else {
            u->queuedOrders.push_back({order,destination});
            queued=true;
        }
    }
    if(!idle.empty() && !command(idle,order,destination)) return false;
    if(full) {
        navStatus="Queue full on one or more units";
        return false;
    }
    if(queued) navStatus="Order queued";
    else if(idle.empty()) navStatus="Select a unit first";
    return queued || !idle.empty();
}
std::optional<Vec2> Units::flowWaypoint(Unit& u,double dt) {
    bool changed=u.checkedRevision!=u.route->generation;
    const bool displaced=u.displacedSinceGuide;
    u.displacedSinceGuide=false;
    if (changed || displaced) {
        u.checkedRevision=u.route->generation;
        u.stallSeconds=0;
        u.bestRemaining=std::numeric_limits<double>::infinity();
    }
    // A push changes the starting point, even when the shared field is still valid.
    // Keep the unreachable deadline if the new position also has no guide.
    if (changed || displaced || u.waitSeconds<0) {
        const auto& route=*u.route;
        auto& physical=navigation(u.type);
        auto guide=route.order==Order::Move ? route.field.guide(physical,u.position) :
            route.field.attackGuide(graph(route),physical,u.position,combat::wallMultiplier);
        if (guide) {
            if(u.waitSeconds>=0) navStatus="Route restored";
            u.waitSeconds=-1;
            if(guide->remaining+0.01<u.bestRemaining) {
                u.bestRemaining=guide->remaining;
                u.stallSeconds=0;
            } else u.stallSeconds+=dt;
            if(u.stallSeconds<config::flowStallSeconds) return guide->waypoint;
            clearOrder(u);
            navStatus="Movement blocked";
            return std::nullopt;
        }
        if(u.waitSeconds<0) u.waitSeconds=0;
    }
    u.waitSeconds+=dt;
    if(u.waitSeconds+1e-9>=config::flowGraceSeconds) {
        clearOrder(u);
        u.waitSeconds=-1;
        navStatus="Route timed out";
    } else navStatus="Waiting for route";
    return std::nullopt;
}

void Units::stop(UnitId id) {
    if(auto u=find(id)) cancelOrders(*u);
}
void Units::remove(UnitId id) {
    if(auto u=find(id)) {
        cancelOrders(*u);
        u->removed=true;
    }
}
void Units::cleanup() {
    units.erase(std::remove_if(units.begin(),units.end(),[](const Unit& u){return u.removed;}),units.end());
}
Vec2 Units::slide(Vec2 p,Vec2 delta,double r) const {
    Vec2 end=add(p,delta);
    if (clearPath(p,end,r)) return end;
    // Advance to contact; use only the unspent displacement for sliding.
    double lo=0,hi=1;
    for (int i=0;i<20;++i) {
        double mid=(lo+hi)/2;
        if (clearPath(p,add(p,mul(delta,mid)),r)) lo=mid; else hi=mid;
    }
    Vec2 contact=add(p,mul(delta,lo));
    Vec2 x{end.x,contact.y},y{contact.x,end.y};
    bool xOk=clearPath(contact,x,r), yOk=clearPath(contact,y,r);
    if (xOk && (!yOk || std::abs(delta.x)>=std::abs(delta.y))) return x;
    return yOk ? y : contact;
}
void Units::refreshNavigation(const std::vector<CombatBody>& scene) {
    for(auto& route:routes) refreshRoute(*route,scene);
}
void Units::update(double dt) {
    if (!(dt>0) || !std::isfinite(dt)) return;
    now+=dt;
    auto scene=bodies();
    routes.erase(std::remove_if(routes.begin(),routes.end(),[](const auto& route){return route.use_count()==1;}),routes.end());
    refreshNavigation(scene);
    resolveCombat(dt,scene);
    std::vector<Vec2> before;
    std::vector<double> budget(units.size(),std::min(config::pushSpeed*dt,config::maxPushStep));
    for (auto& u:units) {
        before.push_back(u.position);
        if (u.removed || !u.target || u.enemy.id) continue;
        auto waypoint=flowWaypoint(u,dt);
        if(!waypoint) continue;
        if(u.route->order!=Order::Move) {
            u.obstacle=0;
            sweepPath(u.position,*waypoint,unitStats(u.type).radius,&u.team,&u.obstacle);
        }
        Vec2 d=sub(*waypoint,u.position);
        double distance=length(d);
        if (distance<1e-7) { if((u.route->order==Order::Move || u.route->order==Order::Advance) && length(sub(*u.target,u.position))<1e-7) clearOrder(u); continue; }
        u.facing=mul(d,1/distance);
        Vec2 next=slide(u.position,mul(u.facing,std::min(distance,unitStats(u.type).speed*dt)),unitStats(u.type).radius);
        if ((u.route->order==Order::Move || u.route->order==Order::Advance) && length(sub(*u.target,next))<1e-7) clearOrder(u);
        u.position=next;
    }
    auto push=[&](std::size_t i,Vec2 axis,double amount) {
        auto& u=units[i];
        if (budget[i]<=0) return;
        Vec2 next=slide(u.position,mul(axis,std::min(amount,budget[i])),unitStats(u.type).radius);
        budget[i]-=length(sub(next,u.position));
        u.displaceTo(next);
    };
    for (int pass=0;pass<config::pushPasses;++pass) {
        for (std::size_t i=0;i<units.size();++i) for (std::size_t j=i+1;j<units.size();++j) {
            const auto& a=units[i]; const auto& b=units[j];
            if (a.removed || b.removed) continue;
            auto& sa=unitStats(a.type); auto& sb=unitStats(b.type);
            Vec2 d=sub(b.position,a.position);
            double range=sa.separation+sb.separation;
            if (dot(d,d)>=range*range) continue;
            double distance=length(d), correction=(range-distance)/(sa.weight+sb.weight);
            Vec2 axis=distance>1e-10 ? mul(d,1/distance) : Vec2{1,0};
            push(i,mul(axis,-1),correction*sb.weight);
            push(j,axis,correction*sa.weight);
        }
    }
    for (std::size_t i=0;i<units.size();++i) {
        auto& u=units[i];
        u.velocity=mul(sub(u.position,before[i]),1/dt);
        if(u.removed || u.route || u.queuedOrders.empty()) continue;
        // Start one leg after arrival or timeout. flowWaypoint handles blocked
        // destinations with the same grace period as a newly blocked route.
        auto [order,point]=u.queuedOrders.front();
        auto route=routeFor(u,order,point,{});
        refreshRoute(*route,scene);
        u.route=route;
        u.target=point;
        u.queuedOrders.erase(u.queuedOrders.begin());
    }
}
std::optional<Units::Plan> Units::planChange(Cell anchor,int side,bool displace) const {
    Plan plan;
    for (std::size_t i=0;i<units.size();++i) {
        const auto& u=units[i];
        double radius=unitStats(u.type).radius;
        if (u.removed || !intersects(u.position,radius,anchor,side)) continue;
        if (!displace) return std::nullopt;
        bool found=false;
        for (int step=1;step<=config::escapeSteps && !found;++step) {
            for (int ray=0;ray<config::escapeDirections;++ray) {
                double angle=ray*6.283185307179586/config::escapeDirections;
                Vec2 p=add(u.position,mul({std::cos(angle),std::sin(angle)},step*config::escapeSpacing));
                if (intersects(p,radius,anchor,side) || !clearPath(u.position,p,radius)) continue;
                bool overlaps=false;
                for (std::size_t j=0;j<units.size();++j) {
                    if (i==j || units[j].removed) continue;
                    Vec2 other=units[j].position;
                    for (const Shift& shift:plan) if (shift.index==j) { other=shift.point; break; }
                    if (length(sub(p,other))<radius+unitStats(units[j].type).radius) { overlaps=true; break; }
                }
                if (!overlaps) { plan.push_back({i,p}); found=true; break; }
            }
        }
        if (!found) return std::nullopt;
    }
    return plan;
}
void Units::apply(const Plan& plan) {
    for (const auto& shift:plan) units[shift.index].displaceTo(shift.point);
}
bool Units::canPlace(BuildingType t,Cell a) const {
    if (!buildings.canPlace(t,a)) return false;
    const auto& info=buildingTemplate(t);
    return planChange(a,info.size,info.blocksMovement).has_value();
}
bool Units::place(BuildingType t,Cell a,Team team) {
    if (!buildings.canPlace(t,a)) return false;
    const auto& info=buildingTemplate(t);
    auto plan=planChange(a,info.size,info.blocksMovement);
    if (!plan || !buildings.place(t,a,team)) return false;
    apply(*plan);
    return true;
}
bool Units::toggleGate(BuildingId id) {
    auto b=buildings.find(id);
    if (!b || b->type()!=BuildingType::Gate) return false;
    auto a=b->footprint().anchor();
    if (b->blocksMovement()) {
        // Opening is unconditional. Nearby units may receive one small outward nudge.
        if (!buildings.toggleGate(id)) return false;
        Vec2 center=b->footprint().center();
        for (auto& u:units) {
            if (u.removed) continue;
            Vec2 d=sub(u.position,center);
            double distance=length(d);
            double r=unitStats(u.type).radius;
            if (distance>0 && distance<r+config::gatePulseRange)
                u.displaceTo(slide(u.position,mul(d,config::gatePulseStep/distance),r));
        }
        return true;
    }
    auto plan=planChange(a,b->footprint().size(),true);
    if (!plan || !buildings.toggleGate(id)) return false;
    apply(*plan);
    return true;
}
bool Units::paint(Cell cell,Terrain value) {
    if (!map.isInside(cell)) return false;
    if (value==Terrain::Walkable || !map.terrainWalkable(cell)) return map.setTerrain(cell,value);
    if (map.buildingAt(cell)) return false;
    auto plan=planChange(cell,1,true);
    if (!plan || !map.setTerrain(cell,value)) return false;
    apply(*plan);
    return true;
}
