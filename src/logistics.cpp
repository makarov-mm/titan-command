#include "battle.hpp"
#include "obstacle_grid.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
namespace {
float distanceXZ(Vec3 a,Vec3 b) {
    return titan::syncmath::hypot(a.x-b.x,a.z-b.z);
}
constexpr int captureTicks=5*tickRate, restoreTicks=3*tickRate;
bool isHelper(const Unit& u) {
    return u.role==Role::Engineer || u.role==Role::RepairTruck || u.role==Role::Medic;
}
void resetWork(Unit& u) {
    u.serviceTicks=0;
    u.serviceProgress=0;
    u.servicing=false;
}
}

// These masks are also used by the terrain material in scene.frag. At road
// crossings the hard surface takes priority over an underlying patch of mud.
Surface surfaceAt(Arena arena,Vec3 p,float saturation) {
    return titan::waterDepth(arena,p)>0?Surface::Water:landSurface(arena,p,saturation);
}

Surface landSurface(Arena arena,Vec3 p,float saturation) {
    const auto a=float(arena);
    const float dx=std::abs(std::remainder(p.x-13*a,200.f));
    const float dz=std::abs(p.z)>400.f ? std::abs(p.z-std::copysign(460.f,p.z)-13.f)
                                       : std::abs(std::remainder(p.z-titan::roadOffsetZ(arena),160.f));
    if (titan::roadDistrict(arena,p.x) && std::min(dx,dz)<9) return Surface::Road;
    const float wet=titan::syncmath::sin(.051f*p.x+.033f*p.z+2*a)+.65f*titan::syncmath::cos(.063f*p.z-.024f*p.x+a)
                     +.36f*titan::syncmath::sin(.119f*p.x+.105f*p.z);
    return wet+1.12f*saturation>1.08f ? Surface::Mud : Surface::Soil;
}

// Refine the paint surface for locomotion only. Radar, ore placement and
// shoreline decals must still agree on the underlying land/water mask.
Surface Battle::travelSurface(Vec3 p) const {
    const auto base=currentSurface(p);
    if(base==Surface::Water)
        return waterDepth(ground(),p)<=bankLimit(arena,Mobility::Walker)?Surface::Shallows:Surface::Water;
    if(base==Surface::Road) return base;
    for(const auto& ruin:rubble)
        if(std::abs(p.x-ruin.center.x)<ruin.half.x && std::abs(p.z-ruin.center.z)<ruin.half.z)
            return Surface::Rubble;
    if(!movementBins.empty()) {
        using namespace obstacle_grid;
        const auto& binsHere=movementBins[obstacle_grid::bin(p.z)*binCount+obstacle_grid::bin(p.x)];
        const int rockEnd=citySiteCount+int(titan::cliffsFor(ground()).size());
        for(int i:binsHere) {
            if(i<citySiteCount || (i>=rockEnd && (i<slopeFirst || i>=slopeEnd))) continue;
            const auto& c=obstacles[i];
            if(std::abs(p.x-c.center.x)<=c.half.x+5.8f &&
               std::abs(p.z-c.center.z)<=c.half.z+5.8f)
                return i>=slopeFirst?Surface::Slope:Surface::Scree;
        }
    }
    // The permanent shelf regains its slick surface when the snow thins.
    if(arena==Arena::Icebreaker && weather.snow<.60f) return Surface::Ice;
    if(weather.snow>=.35f) return Surface::Snow;
    if(arena==Arena::Giza || arena==Arena::Desert) return Surface::Sand;
    if(groundNormal(ground(),p).y<.969f) return Surface::Slope;
    return base;
}

float speedFactor(const Unit& u,Surface ground) {
    const auto mode=mobility(u);
    if(mode==Mobility::Air || mode==Mobility::Water) return 1;
    if(infantry(u.role)) {
        if(ground==Surface::Water || ground==Surface::Shallows) return 0;
        return ground==Surface::Mud || ground==Surface::Snow || ground==Surface::Ice ? .88f : 1.f;
    }
    // Rows follow Surface, columns are wheels, tracks, legs and hover.
    // Shore permissions are tested by the route graph before movement.
    constexpr float factors[][4]{
        {1.25f,1.f,1.f,.98f}, {.88f,1.14f,1.f,.95f}, {.38f,1.05f,1.f,1.04f},
        {0,0,0,1.08f}, {.70f,.97f,.96f,1.06f}, {.53f,.82f,.95f,1.02f},
        {.45f,.79f,1.04f,.67f}, {.52f,.74f,.98f,.64f}, {0,.45f,.78f,1.08f},
        {.38f,.71f,1.f,.77f}, {.42f,.76f,.93f,1.08f}
    };
    static_assert(std::size(factors)==int(Surface::Ice)+1);
    return factors[int(ground)][baseDrive(u.design.drive)];
}

// Resolve the included truck after movement, damage and ownership changes.
// A blocked bay holds its truck until it clears, never at another factory.
void Battle::launchHarvesters() {
    for(auto& site:buildings) {
        if(!site.harvesterPending || site.progress<1 || site.disabled) continue;
        const Vec3 exit=unloadPoint(site);
        if(!passable(exit) || std::any_of(units.begin(),units.end(),[&](const Unit& u) {
            return mobility(u)!=Mobility::Air && distanceXZ(u.pos,exit)<unitRadius+unitSize(u);
        })) continue;
        deploy(Role::Harvester,site.team,exit);
        dispatchToRally(site,units.back());
        site.harvesterPending=false;
        site.rallySet=site.rallyBlocked=false;
        site.rally={};
    }
}

void Battle::gather(Unit& u) {
    if (!u.gathering || (u.manualTravel && !u.path.empty()) || ticks<u.retry) return;
    if (u.leavingBay) {
        if (ticks<u.leavingBay && !u.path.empty() && !u.manualTravel) return;
        if (!u.manualTravel) u.path.clear();
        u.leavingBay=0;
    }
    u.manualTravel=false;
    const auto mode=mobility(u);
    const int t=u.team;
    if (u.cargo==cargoCapacity) u.returning=true;
    if (u.returning) {
        u.extraction=0;
        const auto* dock=building(u.dock);
        if (!dock || dock->team!=t || dock->disabled) {
            u.dock=-1;
            u.path.clear();
            std::vector<std::pair<float,int>> options;
            for (const auto& b:buildings) {
                if (b.team!=t || b.type!=Structure::Refinery || b.disabled || b.progress<1) continue;
                float distance=distanceXZ(u.pos,unloadPoint(b));
                for (const auto& v:units) if (v.dock==b.id && v.id!=u.id) distance+=40;
                options.emplace_back(distance,b.id);
            }
            std::sort(options.begin(),options.end());
            for (auto [distance,id]:options) {
                dock=building(id);
                u.path=route(u.pos,unloadPoint(*dock),mode);
                if (!u.path.empty()) { u.dock=id; break; }
            }
            if (u.dock<0) { u.retry=ticks+tickRate; return; }
        }
        const Vec3 point=unloadPoint(*dock);
        const float gap=distanceXZ(u.pos,point);
        // Arbitrate only the last truck length. A long cross-map route must
        // never lock out a closer truck. Leave the bay open during discharge.
        if (gap<14.f) for (const auto& other:units) {
            if (other.dock!=dock->id || other.id==u.id) continue;
            const float ahead=distanceXZ(other.pos,point);
            if (ahead<gap || (ahead==gap && other.id<u.id)) {
                u.path.clear();
                u.retry=ticks+6;
                return;
            }
        }
        if (gap>2.6f) {
            if (u.path.empty()) {
                u.path=route(u.pos,point,mode);
                if(u.path.empty()) {u.dock=-1;u.retry=ticks+10;}
            }
            return;
        }
        u.path.clear();
        // Drain the bed in visible increments and hold any excess on board.
        // A colored crystal weighs one unit and pays three credits. If a
        // silo fills mid-crystal, remember the partial payment on the truck.
        for(int n=0;n<5 && u.cargo>0 && credits[t]<capacity[t];++n) {
            const bool rich=u.richCargo>0;
            const int due=(rich?3:1)-u.partialCredit;
            const int paid=std::min(due,capacity[t]-credits[t]);
            credits[t]+=paid;
            stats[t].income+=paid;
            stats[t].harvested+=paid;
            if(!t && settings.mission==trainingMission && missionProgress==2 && paid>0)
                missionProgress=3; // Drill revenue must not complete the first delivery lesson.
            if(paid<due) { u.partialCredit+=paid; break; }
            u.partialCredit=0;
            u.richCargo-=int(rich);
            --u.cargo;
        }
        if (!u.cargo) {
            u.returning=false;
            u.dock=-1;
            // Pull out of the receiving lane before trying to pass a truck
            // coming in along it. Adjacent construction can close the bypass.
            // Two empty trucks can pick the same passing place, so neither
            // waits there for longer than the maneuver takes.
            const bool inbound=std::any_of(units.begin(),units.end(),[&](const Unit& other) {
                return other.dock==dock->id && distanceXZ(other.pos,point)<32;
            });
            const auto bypass=point+Vec3{0,0,12};
            if (inbound && traversable(u.pos,bypass,mode)) {
                u.path={onGround(ground(),bypass)};
                u.leavingBay=ticks+3*tickRate;
            }
        }
        return;
    }
    const int previous=u.field;
    if (u.field>=0 && (fields[u.field].amount==0 ||
        (!u.cargo && u.path.empty() && std::any_of(units.begin(),units.end(),[&](const Unit& v) {
            return v.id!=u.id && v.field==u.field && v.gathering && !v.returning &&
                   (v.extraction || !v.path.empty());
        })))) {
        u.field=-1;
        u.path.clear();
        u.extraction=0;
    }
    if (u.field<0) {
        // Prefer neighbors of the exhausted cell. Avoid converging on a cell
        // already claimed by another truck, and don't cross the map half full.
        std::vector<std::pair<float,int>> options;
        for (int i=0;i<int(fields.size());++i) {
            const auto& cell=fields[i];
            if (!cell.amount) continue;
            const float d=distanceXZ(u.pos,cell.pos);
            if (u.cargo && d>2.5f*buildCell) continue;
            const bool busy=std::any_of(units.begin(),units.end(),[&](const Unit& other){
                return other.id!=u.id && other.gathering && !other.returning && other.field==i;
            });
            if (busy) continue;
            float score=d;
            if (previous>=0) score+=distanceXZ(fields[previous].pos,cell.pos);
            options.emplace_back(score,i);
        }
        std::sort(options.begin(),options.end());
        for (auto [distance,index]:options) {
            u.path=route(u.pos,fields[index].pos,mode);
            if (!u.path.empty()) {u.field=index;break;}
        }
        if (u.field<0) {
            if (u.cargo) u.returning=true;
            else u.retry=ticks+tickRate;
            return;
        }
    }
    auto& field=fields[u.field];
    if (distanceXZ(u.pos,field.pos)>2.f) {
        u.extraction=0;
        if (!u.path.empty()) return;
        u.path=route(u.pos,field.pos,mode);
        if (u.path.empty()) { u.retry=ticks+tickRate; u.field=-1; }
        return;
    }
    u.path.clear();
    ++u.extraction;
    const int load=std::min({1,field.amount,cargoCapacity-u.cargo});
    field.amount-=load;
    u.cargo+=load;
    if(field.rich) u.richCargo+=load;
    if (u.cargo==cargoCapacity) u.returning=true;
}

bool canService(const Unit& helper,const Unit& target) {
    return isHelper(helper) && helper.id!=target.id && helper.team==target.team &&
        target.hp>0 && target.hp<target.maxHp && mobility(target)!=Mobility::Air &&
        (helper.role==Role::Medic)==humanInfantry(target.role);
}

bool Battle::repair(const std::vector<int>& ids,int id) {
    if (winner>=0) return false;
    const auto* b=building(id);
    const auto* v=find(id);
    if(b && b->team && occupants(id)) return false;
    if (b && (b->progress<1 || (allied(0,b->team) && (b->team!=0 || b->hp>=b->maxHp)))) return false;
    bool accepted=false;
    for (auto& u:units) {
        if (u.team || std::find(ids.begin(),ids.end(),u.id)==ids.end()) continue;
        if (b ? u.role!=Role::Engineer : !v || !canService(u,*v)) continue;
        u.clearOrders();
        u.triage=false;
        const bool same=u.repairId==id && u.capturing==bool(b && b->team);
        if (!same) {
            cancelRepair(u);
            u.boarding=-1;
            u.path.clear();
            resetWork(u);
            u.repairId=id;
            u.crossing=-1;
            u.capturing=b && b->team;
            u.retry=ticks;
            u.focus=u.target=-1;
            u.attackMove=false;
        }
        accepted=true;
    }
    return accepted;
}

void Battle::assist(Unit& u) {
    // An idle helper stays with its column. Only explicit jobs allow pursuit.
    const bool scan=(ticks+u.id)%12==0;
    if(u.role==Role::RepairTruck && (scan || u.repairId>=0) &&
       std::any_of(units.begin(),units.end(),[&](const Unit& v){return v.refitPad==u.id;})) {
        if(u.triage) { u.repairId=-1; u.triage=false; resetWork(u); }
        return;
    }
    if(scan && (u.role==Role::Medic || u.role==Role::RepairTruck) &&
       !u.busy() && !u.patrolling && u.orders.empty()) {
        float worst=1;
        for(const auto& v:units) if(canService(u,v) &&
            distanceXZ(u.pos,v.pos)<=unitSize(u)+unitSize(v)+4.8f &&
            v.hp/v.maxHp<worst && clearFire(u.pos+Vec3{0,2.2f,0},centerOfUnit(v),u.id,v.id)) {
            u.repairId=v.id;
            u.triage=true;
            worst=v.hp/v.maxHp;
        }
    }
    if (u.repairId<0) return;
    auto* v=find(u.repairId);
    auto* b=building(u.repairId);
    if (b ? (b->team!=u.team)!=u.capturing || (u.capturing && (allied(b->team,u.team) || occupants(b->id))) || (!u.capturing && b->hp>=b->maxHp) :
             !v || !canService(u,*v)) {
        u.path.clear();
        u.repairId=-1;
        u.capturing=false;
        resetWork(u);
        return;
    }
    const auto box=b ? foundation(*b) : titan::Cover{v->pos,{}};
    const auto c=box.center;
    const auto h=box.half;
    const auto distance=[&](Vec3 p){
        return titan::syncmath::hypot(std::max(0.f,std::abs(p.x-c.x)-h.x),std::max(0.f,std::abs(p.z-c.z)-h.z));
    };
    const float reach=b?7.4f:unitSize(u)+unitSize(*v)+4.8f;
    const Vec3 aim=b ? b->pos+Vec3{0,3,0} : centerOfUnit(*v);
    auto legal=[&](Vec3 p){
        return distance(p)<=reach && clearFire(p+Vec3{0,2.2f,0},aim,u.id,u.repairId);
    };
    if (!legal(u.pos)) {
        resetWork(u);
        if(u.triage) {u.repairId=-1;return;}
        if (ticks<u.retry) return;
        u.retry=ticks+20;
        if (!u.path.empty() && legal(u.path.back())) return;
        u.path.clear();
        // Search all sides: the closest facade may be sealed by an adjacent
        // foundation, or a damaged craft may be just off a curved beach.
        std::vector<Vec3> spots;
        for(int i=0;i<32;++i) {
            const float a=2*titan::kPi<float>*i/32;
            const Vec3 d{titan::syncmath::sin(a),0,titan::syncmath::cos(a)};
            const float gap=b?5.1f:reach-1;
            float radius=gap;
            if (b) radius=1/std::max(std::abs(d.x)/(h.x+gap),std::abs(d.z)/(h.z+gap));
            const Vec3 p=onGround(ground(),c+d*radius);
            if (passable(p) && legal(p)) spots.push_back(p);
        }
        std::sort(spots.begin(),spots.end(),[&](Vec3 a,Vec3 q){
            const auto da=distanceXZ(u.pos,a),dq=distanceXZ(u.pos,q);
            return da!=dq?da<dq:a.x!=q.x?a.x<q.x:a.z<q.z;
        });
        for (auto point:spots) {
            u.path=route(u.pos,point);
            if (!u.path.empty()) break;
        }
        return;
    }
    u.path.clear();
    u.servicing=true;
    u.yaw=titan::syncmath::atan2(aim.x-u.pos.x,u.pos.z-aim.z);
    if (b) {
        const int required=u.capturing ? captureTicks : restoreTicks;
        u.serviceProgress=float(++u.serviceTicks)/required;
    } else {
        auto& patient=units[v-units.data()];
        const float rate=u.role==Role::RepairTruck ? 110.f : u.role==Role::Medic ? 48.f : 35.f;
        patient.hp=std::min(patient.maxHp,patient.hp+rate/tickRate);
        u.serviceProgress=patient.hp/patient.maxHp;
    }
}

// Commit only after incoming damage has been applied. A lethal hit on the
// final tick can still foil a takeover. Multiple engineers cannot stack timers.
bool Battle::finishService(Unit& u) {
    if (u.hp<=0 || !u.servicing || u.role!=Role::Engineer ||
        u.serviceTicks<(u.capturing?captureTicks:restoreTicks)) return false;
    const auto* b=building(u.repairId);
    if (!b || (b->team!=u.team)!=u.capturing || (u.capturing && allied(b->team,u.team))) return false;
    auto& site=buildings[b-buildings.data()];
    if (u.capturing) {
        // Transferred orders retain their original owner and progress.
        retireLine(site);
        site.team=u.team;
        site.rallySet=site.rallyBlocked=false;
        site.rally={};
        site.harvesterPending=false;
        site.disabled=site.repairing=false;
        site.target=-1;
        site.nextScan=ticks+1;
        for(auto& other:units) if (allied(other.team,u.team) && (other.focus==site.id || other.target==site.id)) {
            if(other.focus==site.id) other.path.clear();
            other.focus=other.target=-1;
            other.nextScan=ticks+1;
        }
    } else {
        if(site.hp>=site.maxHp) return false;
        site.hp=site.maxHp;
    }
    u.hp=0; // Consumed by the building, no casualty or wreck effect.
    return u.capturing;
}

// Approach the service area from a reachable side. A monument or an
// adjacent foundation may block the nearest point of the ring.
std::vector<Vec3> Battle::serviceRoute(const Unit& u,Vec3 center,float radius) const {
    const auto m=mobility(u);
    const auto origin=repairExit(u);
    if(distanceXZ(center,origin)<=radius) return {origin};
    const float start=titan::syncmath::atan2(origin.x-center.x,origin.z-center.z);
    for(const float r:{radius-2,radius-5,radius-.25f}) {
        for(int i=0;i<32;++i) {
            const float a=start+titan::kPi<float>*((i+1)/2)*(i%2?1.f:-1.f)/16;
            const Vec3 point=center+Vec3{titan::syncmath::sin(a)*r,0,titan::syncmath::cos(a)*r};
            if(!passable(point,m)) continue;
            if(std::any_of(units.begin(),units.end(),[&](const Unit& other) {
                return other.id!=u.id && (mobility(other)==Mobility::Air)==(m==Mobility::Air) &&
                       distanceXZ(point,other.pos)<unitSize(u)+unitSize(other)+.5f;
            })) continue;
            auto path=route(origin,point,m);
            if(!path.empty()) return path;
        }
    }
    return {};
}

const char* Battle::approachDepot(const std::vector<int>& ids,int index) {
    if(winner>=0 || index<0 || index>=citySiteCount || !city[index].depot || city[index].hp<=0)
        return "Invalid order";
    const auto center=titan::coverFor(ground())[index].center;
    if(!canSee(0,center) && !explored(0,center)) return "Invalid order";
    bool accepted=false;
    for(int id:ids) {
        const auto* u=find(id);
        if(!u || u->team || !canClaim(city[index].depot,*u)) continue;
        auto path=serviceRoute(*u,center,depotRadius(city[index].depot));
        if(path.empty()) continue;
        stop({id});
        units[u-units.data()].path=std::move(path);
        accepted=true;
    }
    return accepted?nullptr:"No route";
}

const char* Battle::sendToRepair(int unitId) {
    const auto* u=find(unitId);
    if(winner>=0 || !u || u->team || u->hp>=u->maxHp) return "Invalid order";
    struct Site { float radius; Vec3 pos; int pad; };
    std::vector<Site> sites;
    const auto kind=serviceFor(*u);
    if(!infantry(u->role) && kind!=DryDock) for(const auto& site:buildings)
        if(!site.team && site.type==Structure::Repair && site.hp>0 && site.progress==1 &&
           !site.disabled && power[0]>=demand[0]) sites.push_back({20.f,site.pos,site.id});
    if(kind!=NoService) for(int i=0;i<citySiteCount;++i)
        if(city[i].depot==kind && city[i].hp>0 && allied(0,city[i].owner) && !city[i].contested &&
           city[i].capturing<0)
            sites.push_back({depotServiceRadius(kind),titan::coverFor(ground())[i].center,-1});
    std::sort(sites.begin(),sites.end(),[&](const auto& a,const auto& b) {
        const auto da=distanceXZ(u->pos,a.pos),db=distanceXZ(u->pos,b.pos);
        if(da!=db) return da<db;
        if(a.pad!=b.pad) return a.pad<b.pad;
        return a.pos.x!=b.pos.x?a.pos.x<b.pos.x:a.pos.z<b.pos.z;
    });
    for(const auto& [radius,p,pad]:sites) {
        if(pad>=0) {
            if(!queueRepair({unitId},pad)) return nullptr;
            continue;
        }
        auto path=serviceRoute(*u,p,radius);
        if(path.empty()) continue;
        stop({unitId});
        units[u-units.data()].path=std::move(path);
        return nullptr;
    }
    return sites.empty()?"No repair site":"No route";
}

int refitCost(const Unit& u,Design target) {
    const auto& d=u.design;
    int amount=0;
    for(int arm:{0,1}) {
        const int installed=arm?d.right:d.left, replacement=arm?target.right:target.left;
        if(installed!=replacement) amount+=replacement?25:10;
    }
    if(d.roof!=target.roof && target.roof>=0 && target.roof<int(std::size(roofCost)))
        amount+=target.roof?roofCost[target.roof]:30;
    return amount?amount+20:0;
}
namespace {
bool fieldBay(const Battle& b,const Unit& client,const Unit& truck,int requested) {
    if(b.settings.doctrine[client.team]!=Doctrine::Caravan || truck.role!=Role::RepairTruck ||
       truck.hp<=0 || truck.team!=client.team || !truck.path.empty() || truck.servicing ||
       truck.repairPad>=0 || truck.boarding>=0 || (requested>=0 && truck.id!=requested) ||
       distanceXZ(client.pos,truck.pos)>(client.refitPad==truck.id?21.f:18.f)) return false;
    return std::none_of(b.units.begin(),b.units.end(),[&](const Unit& other) {
        return other.id!=client.id && other.refitPad==truck.id;
    });
}
}
const char* Battle::canRefit(int unitId,Design d,int pad) const {
    const auto* u=find(unitId);
    if(winner>=0 || !u || u->team) return "Invalid order";
    if(!isVehicle(u->role) || u->role==Role::Strider || !validDesign(d) || d.harvester ||
       d.platform || d.hull!=u->design.hull || d.drive!=u->design.drive)
        return "Same drive and hull required";
    if(u->refitPad>=0) return "Refit in progress";
    if(u->design==d) return "Already equipped";
    if(const auto* issue=partIssue(d)) return issue;
    if(std::none_of(buildings.begin(),buildings.end(),[pad](const Building& site) {
        return (pad<0 || site.id==pad) && !site.team && site.hp>0 && site.progress==1 &&
               site.type==Structure::Repair && !site.disabled;
    }) && std::none_of(units.begin(),units.end(),[&](const Unit& truck){
        return fieldBay(*this,*u,truck,pad);
    })) return "Requires repair pad";
    return credits[0]<refitCost(*u,d)?"Insufficient credits":nullptr;
}
const char* Battle::refit(int unitId,Design d,std::string name,int pad) {
    if(const auto* issue=canRefit(unitId,d,pad)) return issue;
    auto& u=units[find(unitId)-units.data()];
    std::vector<std::pair<float,int>> sites;
    for(const auto& truck:units) if(fieldBay(*this,u,truck,pad))
        sites.emplace_back(distanceXZ(u.pos,truck.pos),truck.id);
    for(const auto& site:buildings)
        if((pad<0 || site.id==pad) && !site.team && site.hp>0 && site.progress==1 &&
           site.type==Structure::Repair && !site.disabled)
            sites.emplace_back(distanceXZ(u.pos,site.pos),site.id);
    std::sort(sites.begin(),sites.end());
    for(const auto& site:sites) {
        std::vector<Vec3> path;
        if(auto* bay=building(site.second)) {
            path=serviceRoute(u,bay->pos,20);
            if(path.empty()) continue;
        }
        stop({unitId});
        u.refitPad=site.second;
        u.refitPaid=refitCost(u,d);
        u.refitSequence=nextOrder++;
        u.refitDesign=d;
        u.refitName=std::move(name);
        u.path=std::move(path);
        u.retry=ticks;
        spend(0,u.refitPaid);
        return nullptr;
    }
    return "No route";
}
void Battle::cancelRefit(Unit& u) {
    if(u.refitPad<0) return;
    spend(u.team,-u.refitPaid);
    u.refitPaid=u.refitTicks=0;
    u.refitPad=-1;
    u.refitProgress=0;
    u.refitName.clear();
}
void Battle::updateRefit(Unit& u) {
    const auto* pad=building(u.refitPad);
    const auto* truck=pad?nullptr:find(u.refitPad);
    if(truck && fieldBay(*this,u,*truck,u.refitPad)) {
        u.focus=u.target=-1;
        if(partIssue(u.refitDesign,u.team)) return;
        u.refitProgress=float(++u.refitTicks)/(9*tickRate);
    } else if(!pad || pad->team!=u.team || pad->type!=Structure::Repair) {
        u.path.clear();
        cancelRefit(u);
        return;
    }
    if(pad) {
    if(distanceXZ(u.pos,pad->pos)>20.f) {
        if(u.path.empty() && ticks>=u.retry) {
            u.path=serviceRoute(u,pad->pos,20);
            u.retry=ticks+tickRate;
        }
        return;
    }
    u.path.clear();
    u.focus=u.target=-1;
    if(pad->disabled || power[u.team]<demand[u.team] || partIssue(u.refitDesign,u.team)) return;
    for(const auto& other:units) {
        if(other.onPad && other.repairPad==pad->id) return;
        if(other.refitPad==pad->id && other.refitSequence<u.refitSequence &&
           distanceXZ(other.pos,pad->pos)<=20.f && !partIssue(other.refitDesign,other.team)) return;
    }
    u.refitProgress=float(++u.refitTicks)/(6*tickRate);
    }
    if(u.refitProgress<1) return;
    // Replace weapons only. Preserve the chassis, damage, firing cooldowns,
    // unit ID, command groups and all existing orders for other vehicles.
    const auto bp=spec(u.refitDesign);
    u.deployment=0;
    u.deploying=false;
    u.design=u.refitDesign;
    u.role=Role::Custom;
    u.kit=bp.kit;
    u.range=bp.range;
    u.planName=std::move(u.refitName);
    u.elevation=bp.kit.secondary?.7f:0;
    u.refitPaid=0;
    cancelRefit(u);
    effects.push_back({Fx::Refit,u.pos,centerOfUnit(u),u.team,0,.8f,u.role,Structure::Count,u.design});
}
} // namespace tc
