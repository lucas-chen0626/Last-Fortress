#include "Units.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
Vec2 add(Vec2 p, Vec2 d) { return {p.x+d.x,p.y+d.y}; }
Vec2 sub(Vec2 a, Vec2 b) { return {a.x-b.x,a.y-b.y}; }
Vec2 mul(Vec2 d,double k) { return {d.x*k,d.y*k}; }
double dot(Vec2 a,Vec2 b) { return a.x*b.x+a.y*b.y; }
double length(Vec2 d) { return std::hypot(d.x,d.y); }
// Only the active part of a step turns a unit. Later separation uses displaceTo.
void moveActively(Unit& u,Vec2 next) {
    Vec2 delta=sub(next,u.position);
    double distance=length(delta);
    if(distance>1e-8) u.facing=mul(delta,1/distance);
    u.position=next;
}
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
    if (type<UnitType::baseunit1 || type>=UnitType::Count) throw std::invalid_argument("Invalid unit type");
    return balance::units[static_cast<int>(type)];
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
UnitId Units::spawn(UnitType t,Vec2 p,Team team,Behavior behavior) {
    if(t==UnitType::Player && behavior==Behavior::Wander) return 0;
    double r=unitStats(t).radius;
    if (!nextId || !clearPath(p,p,r)) return 0;
    for (const auto& u:units)
        if (!u.removed && length(sub(p,u.position))<r+unitStats(u.type).radius) return 0;
    Unit u{};
    if(t==UnitType::Player)
        for(const auto& entry:balance::playerWeapons) u.loadout.push_back(entry.stats);
    u.id=nextId; u.type=t; u.position=p; u.team=team;
    const auto& stats=unitStats(t);
    if(behavior==Behavior::Wander)
        u.wander=WanderState{p,std::minstd_rand(static_cast<unsigned>(u.id))};
    u.life={double(stats.maxHP),stats.armor,team==Team::Blue && godMode(),
            stats.reward*(u.wander ? balance::wanderRewardMultiplier : 1)};
    if(t==UnitType::Player && team==Team::Blue) {
        applyShopHero(u.life);
        u.shopRangeMultiplier=heroRangeMultiplier();
    }
    units.push_back(std::move(u));
    return nextId++;
}
Unit* Units::find(UnitId id) {
    auto it=std::lower_bound(units.begin(),units.end(),id,[](const Unit& u,UnitId i){return u.id<i;});
    return it!=units.end() && it->id==id && !it->removed ? &*it : nullptr;
}
NavigationGrid Units::makeGrid(double radius) {
    return {map.width(),map.height(),radius,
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
        if(!u || u->wander) continue;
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
    else if(idle.empty()) navStatus="Select a controllable unit";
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
    for(auto& u:units) {
        if(u.removed && u.type==UnitType::Player && u.team==Team::Blue && !economy.sandbox())
            deadPlayer=PlayerProgress{u.life,std::move(u.loadout),u.weaponSlot};
    }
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
void Units::wanderStep(Unit& u,double dt) {
    auto& w=*u.wander;
    auto& stats=unitStats(u.type);
    Vec2 home=sub(w.home,u.position);
    double distance=length(home);
    if(w.turnLeft<=0) {
        // Near the leash, sample an inward arc. No route or map search.
        double angle=std::uniform_real_distribution<double>(-3.141592653589793,3.141592653589793)(w.random);
        if(distance>=config::wanderRadius*.8) angle=std::atan2(home.y,home.x)+angle*.4;
        u.facing={std::cos(angle),std::sin(angle)};
        w.turnLeft=config::wanderTurnSeconds;
        w.moveLeft=config::wanderMoveSeconds;
        w.stalled=0;
    }
    w.turnLeft-=dt;
    if(w.moveLeft<=0) return;
    double step=stats.speed*config::wanderSpeedScale*std::min(dt,w.moveLeft);
    w.moveLeft-=dt;
    Vec2 desired=add(u.position,mul(u.facing,step));
    Vec2 next=slide(u.position,sub(desired,u.position),stats.radius);
    // External pushes can exceed the radius. Allow recovery without teleporting.
    if(length(sub(next,w.home))>std::max(distance,config::wanderRadius)) {
        w.turnLeft=0;
        return;
    }
    if(length(sub(next,desired))>1e-7) w.turnLeft=0;
    moveActively(u,next);
}
void Units::refreshNavigation(const std::vector<CombatBody>& scene) {
    for(auto& route:routes) refreshRoute(*route,scene);
}
void Units::collectPushNeighbors(double maxTravel) {
    constexpr double maxSeparation=[] {
        double largest=0;
        for(const auto& stats:balance::units) largest=std::max(largest,stats.separation);
        return largest;
    }();
    // Both units may move during the passes. Even at maximum travel a pair
    // that can touch starts in the same cell or one of its eight neighbors.
    constexpr double cellSize=2*(maxSeparation+config::maxPushStep);
    static_assert(cellSize>0);
    const int columns=int(std::ceil(map.width()/cellSize));
    const int rows=int(std::ceil(map.height()/cellSize));
    const size_t end=units.size();
    pushNeighbors.resize(end);
    if(end<2) {
        if(end) pushNeighbors.front().clear();
        return;
    }
    pushHeads.assign(columns*rows,end);
    pushNext.resize(end);
    // Insert in reverse so every neighbor already in the grid has j > i.
    for(size_t i=end;i-- > 0;) {
        auto& neighbors=pushNeighbors[i];
        neighbors.clear();
        const auto& a=units[i];
        if(a.removed) continue;
        const int x=int(a.position.x/cellSize), y=int(a.position.y/cellSize);
        const double reach=unitStats(a.type).separation+maxSeparation+2*maxTravel;
        for(int row=std::max(0,y-1);row<=std::min(rows-1,y+1);++row) {
            for(int col=std::max(0,x-1);col<=std::min(columns-1,x+1);++col) {
                for(size_t j=pushHeads[row*columns+col];j!=end;j=pushNext[j]) {
                    Vec2 d=sub(units[j].position,a.position);
                    if(dot(d,d)<=reach*reach) neighbors.push_back(j);
                }
            }
        }
        // Corrections are immediate, so preserve the old global pair order.
        std::sort(neighbors.begin(),neighbors.end());
        auto& head=pushHeads[y*columns+x];
        pushNext[i]=head;
        head=i;
    }
}
void Units::update(double dt) {
    if (!(dt>0) || !std::isfinite(dt)) return;
    now+=dt;
    auto scene=bodies();
    routes.erase(std::remove_if(routes.begin(),routes.end(),[](const auto& route){return !route->keepWarm && route.use_count()==1;}),routes.end());
    refreshNavigation(scene);
    resolveCombat(dt,scene);
    if(!economy.sandbox()) economy.add(static_cast<Economy::Amount>(takeKillRewards(Team::Blue)));
    std::vector<Vec2> before;
    const double maxTravel=std::min(config::pushSpeed*dt,config::maxPushStep);
    std::vector<double> budget(units.size(),maxTravel);
    for (auto& u:units) {
        before.push_back(u.position);
        if(u.removed) continue;
        if(u.wander) { wanderStep(u,dt); continue; }
        if(!u.target || u.enemy.id) continue;
        auto waypoint=flowWaypoint(u,dt);
        if(!waypoint) continue;
        if(u.route->order!=Order::Move) {
            u.obstacle=0;
            sweepPath(u.position,*waypoint,unitStats(u.type).radius,&u.team,&u.obstacle);
        }
        Vec2 d=sub(*waypoint,u.position);
        double distance=length(d);
        if (distance<1e-7) { if((u.route->order==Order::Move || u.route->order==Order::Advance) && length(sub(*u.target,u.position))<1e-7) clearOrder(u); continue; }
        Vec2 direction=mul(d,1/distance);
        Vec2 next=slide(u.position,mul(direction,std::min(distance,unitStats(u.type).speed*dt)),unitStats(u.type).radius);
        if ((u.route->order==Order::Move || u.route->order==Order::Advance) && length(sub(*u.target,next))<1e-7) clearOrder(u);
        moveActively(u,next);
    }
    auto push=[&](std::size_t i,Vec2 axis,double amount) {
        auto& u=units[i];
        if (budget[i]<=0) return;
        Vec2 next=slide(u.position,mul(axis,std::min(amount,budget[i])),unitStats(u.type).radius);
        budget[i]-=length(sub(next,u.position));
        u.displaceTo(next);
    };
    collectPushNeighbors(maxTravel);
    for (int pass=0;pass<config::pushPasses;++pass) {
        for (std::size_t i=0;i<units.size();++i) for (size_t j:pushNeighbors[i]) {
            const auto& a=units[i]; const auto& b=units[j];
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
        if(u.removed) continue;
        if(u.wander) {
            // Measure progress after friendly pushes, ignoring scheduled rests.
            auto& w=*u.wander;
            if(w.moveLeft>0 && dot(u.velocity,u.facing)<unitStats(u.type).speed*config::wanderSpeedScale*.1)
                w.stalled+=dt;
            else w.stalled=0;
            if(w.stalled>=config::wanderStallSeconds) w.turnLeft=0;
            continue;
        }
        if(u.route || u.queuedOrders.empty()) continue;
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
bool Units::canPlace(BuildingType t,Cell a,Team team) const {
    if (!buildings.canPlace(t,a) || (isGate(t) && !buildings.hasGateSupports(a,team))) return false;
    const auto& info=buildingTemplate(t);
    return economy.canAfford(info.buildPrice) && planChange(a,info.size,info.blocksMovement).has_value();
}
void Units::setGodMode(bool enabled) {
    buildings.setGodMode(enabled);
    for(auto& u:units) if(u.team==Team::Blue) u.life.invincible=enabled;
}

bool Units::respawnPlayer(int searchRings) {
    auto base=survivalBase();
    if(!base || !deadPlayer || player(Team::Blue)) return false;
    const auto a=base->footprint().anchor();
    int side=base->footprint().size();
    for(int ring=1;ring<=searchRings;++ring) {
        int lo=-ring,hi=side+ring-1;
        for(int y=lo;y<=hi;++y) for(int x=lo;x<=hi;++x) {
            if(x!=lo && x!=hi && y!=lo && y!=hi) continue;
            Cell c{a.x+x,a.y+y};
            if(!map.isInside(c) || map.buildingAt(c) || !spawn(UnitType::Player,Map::cellCenter(c))) continue;
            auto& hero=units.back();
            hero.loadout=std::move(deadPlayer->loadout);
            hero.weaponSlot=deadPlayer->slot;
            hero.life=deadPlayer->life;
            hero.life.current=hero.life.maximum;
            hero.life.invincible=godMode();
            deadPlayer.reset();
            return true;
        }
    }
    return false;
}

std::size_t Units::cardWeaponSlot() const {
    if(auto hero=player(Team::Blue)) return hero->weaponSlot;
    return deadPlayer ? deadPlayer->slot : 0;
}

bool Units::chooseCard(std::size_t index) {
    if(!cards.choose(index,cardWeaponSlot())) return false;
    // Cancel lingering burn and card-specific visual effects from the old card.
    // Damage already inflicted and money already earned are not reverted.
    for(auto& u:units) u.burn={};
    skillCooldowns.fill(0);
    travellingWaves.clear();
    visuals.erase(std::remove_if(visuals.begin(),visuals.end(),[](const CombatEffect& e) {
        return !e.shopSkill && (e.cardFx!=CardFx::None || e.kind==CombatEffect::CardBullet ||
               e.kind==CombatEffect::CardShell || e.kind==CombatEffect::CardGroup);
    }),visuals.end());
    newEffectIndex=visuals.size();
    return true;
}

namespace {
void setShopLife(Vitality& life,double maximum,double armor) {
    const double delta=maximum-life.maximum;
    if(life.current>0) life.current=std::clamp(life.current+delta,0.,maximum);
    life.maximum=maximum;
    life.armor=armor;
}
}
void Units::applyShopHero(Vitality& life) {
    const auto& base=unitStats(UnitType::Player);
    setShopLife(life,base.maxHP*(1+shopConfig::heroHP*shop.level(ShopItem::HeroHP)),
        base.armor+shopConfig::armor*shop.level(ShopItem::HeroArmor));
}
void Units::applyShopHeroRange(Unit& u) {
    const double factor=heroRangeMultiplier();
    if(u.shopRangeMultiplier==factor) return;
    u.shopRangeMultiplier=factor;
    u.enemy={};
    auto r=u.route;
    if(r && (r->order==Order::Attack || r->order==Order::Siege) && r->goalRange!=u.currentFlowRange()) {
        // Rebuild this hero's field without altering shared NPC paths.
        u.route=routeFor(u,r->order,r->point,r->object);
        refreshRoute(*u.route,bodies());
        u.checkedRevision=0;
        u.obstacle=0;
    }
}
void Units::applyShopBuilding(Building& b) {
    if(b.team!=Team::Blue) return;
    const auto& base=buildingTemplate(b.type());
    double hp=1, armor=base.armor;
    if(isTower(b.type())) {
        hp+=shopConfig::towerHP*shop.level(ShopItem::TowerHP);
        armor+=shopConfig::armor*shop.level(ShopItem::TowerArmor);
    } else if(isWall(b.type()) || isGate(b.type())) {
        hp+=shopConfig::wallHP*shop.level(ShopItem::WallHP);
        armor+=shopConfig::armor*shop.level(ShopItem::WallArmor);
    } else if(b.type()==BuildingType::Base) {
        hp+=shopConfig::baseHP*shop.level(ShopItem::BaseHP);
        armor+=shopConfig::armor*shop.level(ShopItem::BaseArmor);
    } else return;
    setShopLife(b.life,base.maxHP*hp,armor);
}
bool Units::buyShopItem(ShopItem item) {
    const auto i=static_cast<std::size_t>(item);
    if(i>=shopConfig::items.size() || economy.sandbox() || shop.maxed(item)) return false;
    if(!economy.spend(shop.price(item))) return false;
    shop.apply(item);
    const auto category=shopConfig::items[i].category;
    if(category==shopConfig::Category::Hero) {
        for(auto& u:units) if(!u.removed && u.team==Team::Blue && u.type==UnitType::Player) {
            applyShopHero(u.life);
            applyShopHeroRange(u);
        }
        if(deadPlayer) applyShopHero(deadPlayer->life);
    } else if(category!=shopConfig::Category::Skills) {
        buildings.forEachAlive([&](const Building& b) {
            const bool relevant=(category==shopConfig::Category::Towers && isTower(b.type())) ||
                (category==shopConfig::Category::Walls && (isWall(b.type()) || isGate(b.type()))) ||
                (category==shopConfig::Category::Base && b.type()==BuildingType::Base);
            if(relevant && b.team==Team::Blue) applyShopBuilding(*buildings.find(b.id()));
        });
    }
    return true;
}

void Units::beginSurvival() {
    soundEvents.clear();
    bool hadUpgrades=false;
    for(std::size_t i=0;i<shopConfig::items.size();++i)
        hadUpgrades|=shop.level(static_cast<ShopItem>(i))>0;
    shop.reset();
    shopCooldowns.fill(0);
    if(hadUpgrades) {
        for(auto& u:units) if(!u.removed && u.team==Team::Blue && u.type==UnitType::Player) {
            applyShopHero(u.life);
            applyShopHeroRange(u);
        }
        buildings.forEachAlive([&](const Building& b) { applyShopBuilding(*buildings.find(b.id())); });
    }
    cards.reset();
    skillCooldowns.fill(0);
    travellingWaves.clear();
    visuals.erase(std::remove_if(visuals.begin(),visuals.end(),[](const CombatEffect& e){
        return e.kind==CombatEffect::WaveShot && e.cardFx==CardFx::Wave;
    }),visuals.end());
    newEffectIndex=visuals.size();
    for(auto& u:units) u.burn={};
    setGodMode(false);
    deadPlayer.reset();
    baseId=0;
    buildings.forEachAlive([&](const Building& b){
        if(b.type()==BuildingType::Base && b.team==Team::Blue) baseId=b.id();
    });
    pendingRewards={};
    economy.reset(false);
}

bool Units::setKillReward(UnitId id,int amount) {
    auto unit=find(id);
    if(!unit || amount<0) return false;
    unit->life.reward=amount;
    return true;
}

bool Units::demolish(BuildingId id,Team team) {
    auto b=buildings.find(id);
    if(!b || b->type()==BuildingType::Base || b->team!=team ||
       (!economy.sandbox() && team!=Team::Blue)) return false;
    auto refund=Economy::Amount(b->paidPrice)*balance::refundPercent/100;
    if(!buildings.remove(id)) return false;
    economy.add(refund);
    return true;
}

bool Units::place(BuildingType t,Cell a,Team team) {
    if (!buildings.canPlace(t,a) || (isGate(t) && !buildings.hasGateSupports(a,team))) return false;
    const auto& info=buildingTemplate(t);
    if(!economy.canAfford(info.buildPrice)) return false;
    auto plan=planChange(a,info.size,info.blocksMovement);
    if(!plan) return false;
    auto id=buildings.place(t,a,team);
    if(!id) return false;
    auto before=economy.balance();
    economy.spend(info.buildPrice);
    auto* building=buildings.find(id);
    building->paidPrice=int(before-economy.balance());
    applyShopBuilding(*building);
    apply(*plan);
    return true;
}
const Unit* Units::player(Team team) const {
    // Sandbox may have several Players. Spawn order survives cleanup.
    auto it=std::find_if(units.begin(),units.end(),[&](const Unit& u) {
        return !u.removed && u.team==team && u.type==UnitType::Player;
    });
    return it==units.end() ? nullptr : &*it;
}
Units::GateResult Units::setPlayerGates(Team team,bool open) {
    auto hero=player(team);
    if(!hero) return GateResult::NoPlayer;

    // Snapshot the sector before any gate pulse or safe displacement moves the Player.
    const AttackArea sector{DamageShape::sector(config::gateReach,config::gateAngleDegrees),
                            hero->position,hero->facing,{}};
    auto result=GateResult::Done;
    buildings.forEachAlive([&](const Building& gate) {
        if(!isGate(gate.type()) || gate.team!=team || gate.blocksMovement()!=open) return;
        const auto& area=gate.footprint();
        CombatBody body{{true,gate.id()},team,area.center(),area.size()*.5,false,-1};
        if(sector.intersects(body) && !toggleGate(gate.id())) result=GateResult::Blocked;
    });
    return result;
}
bool Units::toggleGate(BuildingId id) {
    auto b=buildings.find(id);
    if (!b || !isGate(b->type())) return false;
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
