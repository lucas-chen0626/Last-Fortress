#include "Units.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

const Weapon& weapon(UnitType t) {
    return unitStats(t).weapon;
}
double flowRange(UnitType type) {
    return unitStats(type).flowRange;
}
namespace {
constexpr double hitEpsilon=1e-8;
// Flat-ended oriented rectangle. Zero width also tests a sector boundary ray.
bool stripIntersects(Vec2 offset,Vec2 axis,double length,double halfWidth,const CombatBody& b) {
    double along=offset.x*axis.x+offset.y*axis.y;
    double across=std::abs(offset.y*axis.x-offset.x*axis.y);
    if(!b.key.building) {
        double dx=along-std::clamp(along,0.,length);
        double dy=std::max(0.,across-halfWidth);
        return dx*dx+dy*dy<=(b.size+hitEpsilon)*(b.size+hitEpsilon);
    }
    // Separating axes of both rectangles: forward, transverse, world X and Y.
    double x=std::abs(axis.x), y=std::abs(axis.y), h=length*.5;
    double projected=b.size*(x+y)+hitEpsilon;
    return std::abs(along-h)<=h+projected && across<=halfWidth+projected &&
           std::abs(offset.x-axis.x*h)<=b.size+h*x+halfWidth*y+hitEpsilon &&
           std::abs(offset.y-axis.y*h)<=b.size+h*y+halfWidth*x+hitEpsilon;
}
double separation(const CombatBody& a,const CombatBody& b) {
    if(!a.key.building) return std::max(0.,b.distanceTo(a.center)-a.size);
    if(!b.key.building) return std::max(0.,a.distanceTo(b.center)-b.size);
    return std::hypot(std::max(0.,std::abs(a.center.x-b.center.x)-a.size-b.size),
                      std::max(0.,std::abs(a.center.y-b.center.y)-a.size-b.size));
}
// An edit can change distances in an old component only by touching it, or
// by creating/removing a terminal. Include off-lattice connectors at both ends.
bool mayChangeDistances(const Route& route,const NavigationGrid& grid,const Map& map) {
    if(!route.revision || route.field.distance.empty()) return true;
    const double radius=route.radius;
    const double pad=radius+3*config::navSpacing;
    for(int y=0;y<map.height();++y) for(int x=0;x<map.width();++x) {
        if(map.cellWalkRevision(x,y)<=*route.revision) continue;
        auto near=[&](Vec2 p,double extent){
            return p.x>=x-extent && p.x<=x+1+extent && p.y>=y-extent && p.y<=y+1+extent;
        };
        if(route.order==Order::Move || route.order==Order::Advance) {
            if(near(route.point,pad)) return true;
        } else for(const auto& goal:route.goals)
            if(near(goal.center,goal.size+route.goalRange+radius+pad)) return true;
        int left=std::max(0,int(std::floor((x-pad)/config::navSpacing)));
        int right=std::min(grid.columns-1,int(std::ceil((x+1+pad)/config::navSpacing)));
        int top=std::max(0,int(std::floor((y-pad)/config::navSpacing)));
        int bottom=std::min(grid.rows-1,int(std::ceil((y+1+pad)/config::navSpacing)));
        for(int row=top;row<=bottom;++row) for(int col=left;col<=right;++col)
            if(std::isfinite(route.field.distance[grid.index(col,row)])) return true;
    }
    return false;
}
const CombatBody* lookup(const std::vector<CombatBody>& scene,TargetId key) {
    if(!key.id) return nullptr;
    auto it=std::lower_bound(scene.begin(),scene.end(),key,[](const CombatBody& body,TargetId id){
        return std::tie(body.key.building,body.key.id)<std::tie(id.building,id.id);
    });
    return it!=scene.end() && it->key==key ? &*it : nullptr;
}
}
double CombatBody::distanceTo(Vec2 p) const {
    double x=std::abs(p.x-center.x),y=std::abs(p.y-center.y);
    return key.building ? std::hypot(std::max(0.,x-size),std::max(0.,y-size)) :
                          std::max(0.,std::hypot(x,y)-size);
}
bool AttackArea::intersects(const CombatBody& b) const {
    if(shape.kind==AttackShape::Single) return b.key==target;
    Vec2 offset{b.center.x-origin.x,b.center.y-origin.y};
    if(shape.kind==AttackShape::Line)
        return stripIntersects(offset,facing,shape.length,shape.width*.5,b);

    if(b.distanceTo(origin)>shape.radius+hitEpsilon) return false;
    if(shape.kind==AttackShape::Circle) return true;

    // Sector: if the nearest point is outside the angle, any intersection
    // must cross a radial edge. This also catches squares with no corner inside.
    Vec2 p=offset;
    if(b.key.building) {
        p.x-=std::clamp(p.x,-b.size,b.size);
        p.y-=std::clamp(p.y,-b.size,b.size);
    }
    const double c=std::cos(halfAngle()), s=std::sin(halfAngle());
    if(p.x*facing.x+p.y*facing.y+hitEpsilon>=std::hypot(p.x,p.y)*c) return true;
    for(double turn:{-s,s}) {
        Vec2 ray{facing.x*c-facing.y*turn,facing.y*c+facing.x*turn};
        if(stripIntersects(offset,ray,shape.radius,0,b)) return true;
    }
    return false;
}
std::vector<CombatBody> Units::bodies() const {
    std::vector<CombatBody> scene;
    for(const auto& u:units) if(!u.removed)
        scene.push_back({{false,u.id},u.team,u.position,unitStats(u.type).radius,true,
                         u.type==UnitType::Player ? combat::playerCost : -1.});
    buildings.forEachAlive([&](const Building& b){
        bool tower=isTower(b.type());
        double cost=b.type()==BuildingType::Base ? combat::baseCost :
                    tower ? combat::turretCost : -1.;
        scene.push_back({{true,b.id()},b.team,b.footprint().center(),b.footprint().size()/2.,
                         b.type()==BuildingType::Base || tower,cost});
    });
    return scene;
}
void Units::clearOrder(Unit& u) {
    u.checkedRevision=0;
    u.route.reset(); u.target.reset(); u.enemy={}; u.obstacle=0; u.waitSeconds=-1;
}
void Units::cancelOrders(Unit& u) {
    clearOrder(u);
    u.queuedOrders.clear();
}
const Route* Units::observedRoute(UnitType type,Team team) const {
    for(auto it=units.rbegin();it!=units.rend();++it)
        if(it->type==type && it->team==team && it->route) return it->route.get();
    return nullptr;
}
const FlowField& Units::activeFlow(UnitType type,Team team) const {
    static const FlowField empty;
    auto r=observedRoute(type,team);
    return r ? r->field : empty;
}
const NavigationGrid& Units::navigation(const Route& r) const {
    return r.order==Order::Move ? grids[layer(r.radius)] : attackGrids.at({r.team,layer(r.radius)});
}
NavigationGrid& Units::graph(const Route& r) {
    if(r.order==Order::Move) return grids[layer(r.radius)];
    auto key=std::make_pair(r.team,layer(r.radius));
    auto it=attackGrids.find(key);
    if(it!=attackGrids.end()) return it->second;
    return attackGrids.try_emplace(key,map.width(),map.height(),r.radius,
        [this,team=r.team](Vec2 a,Vec2 b,double radius){return sweepPath(a,b,radius,&team);}).first->second;
}
void Units::refreshRoute(Route& r,const std::vector<CombatBody>& scene) {
    auto& physical=grids[layer(r.radius)];
    auto& grid=graph(r);
    bool dirty=false;
    if(r.revision!=map.walkRevision()) {
        physical.refresh(map);
        if(r.order!=Order::Move) grid.refresh(map);
        dirty=mayChangeDistances(r,grid,map);
        r.revision=map.walkRevision();
    }
    std::vector<CombatBody> goals;
    if(r.order==Order::Attack || r.order==Order::Siege) {
        for(const auto& b:scene) if(b.team!=r.team &&
            (r.order==Order::Attack ? b.key==r.object : b.goalCost>=0)) goals.push_back(b);
        if(goals.size()!=r.goals.size()) dirty=true;
        for(size_t i=0;!dirty && i<goals.size();++i) {
            const auto& a=goals[i]; const auto& b=r.goals[i];
            dirty=a.key!=b.key || (now-r.sampledAt>=combat::retargetInterval &&
                                   (a.center.x!=b.center.x || a.center.y!=b.center.y));
        }
    }
    if(!dirty) return;
    r.goals=std::move(goals); r.sampledAt=now; ++r.generation;
    if(r.order==Order::Move) { r.field.build(physical,r.point); return; }
    std::vector<FlowSeed> seeds;
    const double radius=r.radius,reach=radius+r.goalRange;
    auto collect=[&](Vec2 center,double extent,auto visit) {
        double step=config::navSpacing;
        int x0=std::max(0,int(std::floor((center.x-extent)/step)));
        int y0=std::max(0,int(std::floor((center.y-extent)/step)));
        int x1=std::min(grid.columns-1,int(std::ceil((center.x+extent)/step)));
        int y1=std::min(grid.rows-1,int(std::ceil((center.y+extent)/step)));
        for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) {
            int i=grid.index(x,y);
            if(grid.walkable[i]) visit(i,grid.point(i));
        }
    };
    if(r.order==Order::Advance && physical.clear(r.point,r.point)) {
        collect(r.point,config::navSpacing*2,[&](int i,Vec2 p){
            if(physical.clear(p,r.point)) seeds.push_back({i,std::hypot(p.x-r.point.x,p.y-r.point.y),r.point});
        });
    }
    // A base can be surrounded so tightly that its entire melee perimeter is
    // inside enemy walls. Price the missing approach through destructible space,
    // stopping at real standing positions on the outside of that shell.
    std::vector<FlowSeed> enclosed;
    for(const auto& b:r.goals) {
        collect(b.center,b.size+reach+config::navSpacing,[&](int i,Vec2 p){
            double edge=b.distanceTo(p);
            if(b.key.building && edge<radius) return;
            double gap=std::max(0.,edge-reach);
            if(gap>config::navSpacing) return;
            Vec2 end=p;
            if(gap>0) {
                Vec2 aim=b.center;
                if(b.key.building) {
                    aim.x=std::clamp(p.x,b.center.x-b.size,b.center.x+b.size);
                    aim.y=std::clamp(p.y,b.center.y-b.size,b.center.y+b.size);
                }
                double len=std::hypot(aim.x-p.x,aim.y-p.y);
                end={p.x+(aim.x-p.x)*gap/len,p.y+(aim.y-p.y)*gap/len};
            }
            double cost=r.order==Order::Siege ? b.goalCost : 0.;
            if(physical.walkable[i] && physical.clear(p,end)) seeds.push_back({i,cost+gap,end});
            else if(grid.clear(p,end)) enclosed.push_back({i,cost+gap*combat::wallMultiplier,end});
        });
    }
    if(!enclosed.empty()) {
        FlowField shell;
        shell.build(grid,enclosed,physical,combat::wallMultiplier,true);
        for(int i=0;i<int(shell.next.size());++i) if(physical.walkable[i] && std::isfinite(shell.distance[i])) {
            Vec2 entry=shell.next[i]>=0 ? grid.point(shell.next[i]) : shell.endpoints[i];
            seeds.push_back({i,shell.distance[i],entry});
        }
    }
    r.field.build(grid,seeds,physical,combat::wallMultiplier);
}
std::shared_ptr<Route> Units::routeFor(const Unit& unit,Order order,Vec2 point,TargetId object) {
    // Costs are shared by team and order. Speed affects steering only.
    const double radius=unitStats(unit.type).radius;
    const double reach=(order==Order::Attack || order==Order::Siege) ? unit.currentFlowRange() : 0;
    auto it=std::find_if(routes.begin(),routes.end(),[&](const auto& r){
        return r->team==unit.team && r->radius==radius && r->goalRange==reach && r->order==order && r->object==object &&
               (order==Order::Attack || order==Order::Siege || (r->point.x==point.x && r->point.y==point.y));
    });
    if(it!=routes.end()) return *it;
    auto r=std::make_shared<Route>();
    r->goalRange=reach;
    r->team=unit.team; r->radius=radius; r->order=order; r->point=point; r->object=object;
    routes.push_back(r);
    return r;
}
void Units::prepareSiege(Team team) {
    const auto scene=bodies();
    // Use the same keys as a real siege order without inserting a unit.
    Unit profile{};
    profile.team=team;
    for(auto type:{UnitType::NormalZombie,UnitType::HeavyZombie,UnitType::BossZombie}) {
        profile.type=type;
        auto route=routeFor(profile,Order::Siege,{},{});
        route->keepWarm=true;
        refreshRoute(*route,scene);
    }
}
bool Units::setPlayerWeaponShape(UnitId id,size_t slot,DamageShape shape) {
    auto u=find(id);
    if(!u || u->type!=UnitType::Player || slot>=u->loadout.size()) return false;
    u->loadout[slot].area=shape;
    return true;
}
bool Units::switchWeapon(Team team,size_t slot) {
    auto hero=player(team);
    if(!hero || slot>=std::size(balance::playerWeapons)) return false;
    if(hero->weaponSlot==slot) return true;
    Unit& u=*find(hero->id);
    u.weaponSlot=slot;
    u.enemy={}; // Reacquire on the next combat tick, keeping the explicit order.
    auto r=u.route;
    if(r && (r->order==Order::Attack || r->order==Order::Siege) && r->goalRange!=u.currentFlowRange()) {
        // Other Players may still use the old field. Preserve target, queue and unreachable deadline.
        u.route=routeFor(u,r->order,r->point,r->object);
        refreshRoute(*u.route,bodies());
        u.checkedRevision=0;
        u.obstacle=0;
    }
    return true;
}
bool Units::command(const std::set<UnitId>& ids,Order order,Vec2 point,TargetId object) {
    if(std::none_of(ids.begin(),ids.end(),[&](UnitId id){
        auto u=find(id);
        return u && !u->wander;
    })) {
        navStatus="Select a controllable unit";
        return false;
    }
    if((order==Order::Move || order==Order::Advance) && !map.isInside(Map::worldToCell(point))) {
        navStatus="Destination outside map";
        return false;
    }
    const auto scene=bodies();
    const auto* target=lookup(scene,object);
    if(order==Order::Attack && !target) return false;
    bool accepted=true;
    bool missingObjective=false;
    for(auto id:ids) {
        auto u=find(id);
        if(!u || u->wander) continue;
        if(order==Order::Siege && std::none_of(scene.begin(),scene.end(),[&](const CombatBody& b){
            return b.team!=u->team && b.goalCost>=0;
        })) {
            accepted=false;
            missingObjective=true;
            continue;
        }
        if(order==Order::Attack && target->team==u->team) {accepted=false; continue;}
        auto r=routeFor(*u,order,point,object);
        refreshRoute(*r,scene);
        if(order==Order::Move && !r->field.guide(navigation(u->type),u->position)) { accepted=false; continue; }
        cancelOrders(*u);
        u->route=r;
        u->target=target ? target->center : point;
    }
    navStatus=missingObjective ? "Siege needs an enemy Base, Player or Turret" :
              accepted ? "Route ready" : "Unreachable order";
    return accepted;
}

std::uint64_t Units::takeKillRewards(Team team) {
    auto& pending=pendingRewards[static_cast<size_t>(team)];
    auto result=pending;
    pending=0;
    return result;
}

void Units::resolveCombat(double dt,const std::vector<CombatBody>& scene) {
    for(auto& v:visuals) v.time-=dt;
    visuals.erase(std::remove_if(visuals.begin(),visuals.end(),[](const auto& v){return v.time<=0;}),visuals.end());
    newEffectIndex=visuals.size();
    struct Hit { TargetId target; double raw; Vec2 center; Team attacker; Vec2 source; bool rail=false; };
    std::vector<Hit> hits;
    auto tagBuilding=[&](const CombatBody& source) {
        if(source.key.building) {
            visuals.back().buildingId=source.key.id;
            visuals.back().buildingType=buildings.find(source.key.id)->type();
        }
    };
    auto blast=[&](const CombatBody& source,const Weapon& w,const AttackArea& area) {
        const auto before=hits.size();
        bool rail=source.key.building && buildings.find(source.key.id)->type()==BuildingType::PiercingTower;
        for(const auto& b:scene) if(b.team!=source.team && area.intersects(b))
            hits.push_back({b.key,w.damage,b.center,source.team,source.center,rail});
        if(hits.size()==before) return false;
        visuals.push_back({area.origin,area.origin,w.area.radius,.32,CombatEffect::Blast,area});
        tagBuilding(source);
        return true;
    };
    auto fire=[&](const CombatBody& source,const CombatBody& victim,const Weapon& w,Vec2 facing) {
        visuals.push_back({source.center,victim.center,0,.12,CombatEffect::Shot});
        tagBuilding(source);
        visuals.back().area.facing=facing;
        if(w.area.kind==AttackShape::Single) {
            hits.push_back({victim.key,w.damage,victim.center,source.team,source.center});
            return;
        }
        Vec2 origin=w.area.kind==AttackShape::Circle ? victim.center : source.center;
        blast(source,w,{w.area,origin,facing,victim.key});
    };
    auto engage=[&](const CombatBody& source,const Weapon& w,TargetId& enemy,double& cooldown,
                    Vec2& facing,const Route* route,BuildingId obstacle) {
        auto valid=[&](const CombatBody* b){return b && b->team!=source.team && separation(source,*b)<=w.range+hitEpsilon;};
        const CombatBody* victim=nullptr;
        if(route && route->order==Order::Attack) victim=lookup(scene,route->object);
        if(!valid(victim)) victim=lookup(scene,{true,obstacle});
        bool automatic=!route || route->order!=Order::Attack;
        if(!valid(victim) && automatic) {
            victim=lookup(scene,enemy);
            if(!valid(victim) || (route && !victim->incidental)) {
                victim=nullptr;
                double best=w.range+hitEpsilon;
                for(const auto& b:scene) if(b.team!=source.team && (!route || b.incidental)) {
                    double d=separation(source,b);
                    if(d<=best && (!victim || d<best)) { best=d; victim=&b; }
                }
            }
        }
        if(!valid(victim)) { enemy={}; return; }
        enemy=victim->key;
        Vec2 delta{victim->center.x-source.center.x,victim->center.y-source.center.y};
        double distance=std::hypot(delta.x,delta.y);
        if(distance>hitEpsilon) facing={delta.x/distance,delta.y/distance};
        if(cooldown<=1e-8) {fire(source,*victim,w,facing); cooldown=w.interval;}
    };
    for(const auto& body:scene) {
        if(body.key.building) {
            auto b=buildings.find(body.key.id);
            const bool trap=b->type()==BuildingType::ElectricTrap;
            if(!trap && !isTower(b->type())) continue;
            const auto& attack=buildingTemplate(b->type()).weapon;
            b->cooldown=std::max(0.,b->cooldown-dt);
            if(trap) {
                // A single pass both detects contact and queues the pulse.
                if(b->cooldown<=1e-8 && blast(body,attack,{attack.area,body.center,{},{}}))
                    b->cooldown=attack.interval;
            } else engage(body,attack,b->enemy,b->cooldown,b->facing,nullptr,0);
        } else {
            auto u=find(body.key.id);
            if(u->wander) continue;
            const size_t slots=u->type==UnitType::Player ? u->cooldowns.size() : 1;
            for(size_t i=0;i<slots;++i) u->cooldowns[i]=std::max(0.,u->cooldowns[i]-dt);
            auto r=u->route.get();
            if(r && r->order==Order::Move) continue;
            if(r && ((r->order==Order::Attack && !lookup(scene,r->object)) ||
                     (r->order==Order::Siege && r->goals.empty()))) { clearOrder(*u); continue; }
            if(r && r->generation!=u->checkedRevision) u->obstacle=0;
            engage(body,u->currentWeapon(),u->enemy,u->cooldowns[u->weaponSlot],u->facing,r,u->obstacle);
            if(u->enemy.id) {
                u->waitSeconds=-1; u->stallSeconds=0; u->bestRemaining=std::numeric_limits<double>::infinity();
            }
        }
    }
    bool anyDeath=false;
    for(const auto& hit:hits) {
        Vitality* life=nullptr;
        Unit* u=nullptr;
        Building* building=nullptr;
        if(hit.target.building) {
            building=buildings.find(hit.target.id);
            if(building) life=&building->life;
        }
        else if((u=find(hit.target.id))) life=&u->life;
        if(!life || !life->damage(hit.raw)) continue;
        bool died=life->current<=0;
        visuals.push_back({hit.center,hit.center,died?.7:.22,died?.3:.12,died?CombatEffect::Death:CombatEffect::Hit});
        visuals.back().railHit=hit.rail;
        if(building) {
            visuals.back().buildingId=building->id();
            visuals.back().buildingType=building->type();
            visuals.back().from=hit.source;
        }
        anyDeath|=died;
        if(died && life->reward>0) pendingRewards[static_cast<size_t>(hit.attacker)]+=life->reward;
        if(died && u) {
            cancelOrders(*u);
            u->removed=true;
        }
    }
    if(!anyDeath) return;
    const auto survivors=bodies();
    for(auto& route:routes) if(route->order==Order::Siege) refreshRoute(*route,survivors);
    for(auto& u:units) if(u.route && u.route->order==Order::Siege && u.route->goals.empty()) clearOrder(u);
    // Clear explicit orders in the same tick as a lethal hit, before movement.
    buildings.forEachAlive([&](const Building& b){
        if(b.enemy.id && !lookup(survivors,b.enemy)) buildings.find(b.id())->enemy={};
    });
    for(auto& u:units) if(u.enemy.id && !lookup(survivors,u.enemy)) u.enemy={};
    for(auto& u:units) if(u.route && u.route->order==Order::Attack) {
        auto key=u.route->object;
        if(key.building ? !buildings.find(key.id) : !find(key.id)) clearOrder(u);
    }
}
