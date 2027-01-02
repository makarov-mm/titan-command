#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace tc {
namespace {
bool chosen(const std::vector<int>& ids,const Unit& u) {
    return !u.team && u.hp>0 && std::find(ids.begin(),ids.end(),u.id)!=ids.end();
}
float gap(Vec3 a,Vec3 b) {return titan::syncmath::hypot(a.x-b.x,a.z-b.z);}
float rampReach(Role role) {
    // Ships stop offshore. The ramp must span the navigation clearance
    // on both sides of the waterline in addition to the hull radius.
    return role==Role::LandingCraft?22.f:9.f;
}
bool rampClear(const Battle& battle,const Unit& transport,Vec3 landing) {
    if(!battle.passable(landing)) return false;
    if(transport.role==Role::Dropship) return true;
    return battle.traversable(transport.pos,landing,
        transport.role==Role::LandingCraft?Mobility::Hover:Mobility::Land);
}
bool atRamp(const Battle& battle,const Unit& transport,Vec3 p) {
    return gap(p,transport.pos)<=rampReach(transport.role) && rampClear(battle,transport,p);
}
} // namespace

std::vector<Vec3> Battle::boardingRoute(const Unit& soldier,const Unit& transport) const {
    if(atRamp(*this,transport,soldier.pos)) return {soldier.pos};
    const float limit=rampReach(transport.role);
    auto path=serviceRoute(soldier,transport.pos,limit);
    if(!path.empty() && atRamp(*this,transport,path.back())) return path;
    // A wall can separate the closest reachable point from the doors.
    // Try the remaining sides before reporting an inaccessible transport.
    for(int i=0;i<16;++i) {
        const float a=2*titan::kPi<float>*i/16;
        const Vec3 point=transport.pos+Vec3{titan::syncmath::sin(a),0,titan::syncmath::cos(a)}*(limit-1);
        if(!rampClear(*this,transport,point)) continue;
        path=route(soldier.pos,point);
        if(!path.empty()) return path;
    }
    return {};
}

bool Battle::embark(const std::vector<int>& ids,int transportId) {
    const auto* transport=find(transportId);
    if(winner>=0 || !transport || transport->team || transport->onPad ||
       !transportCapacity(transport->role)) return false;
    int seats=transportCapacity(transport->role)-passengerCount(*transport);
    for(const auto& u:units) if(u.boarding==transportId && u.hp>0) --seats;
    std::vector<std::pair<float,int>> candidates;
    bool accepted=false;
    for(const auto& u:units) {
        if(!chosen(ids,u) || !infantry(u.role)) continue;
        if(u.boarding==transportId) accepted=true;
        else candidates.emplace_back(gap(u.pos,transport->pos),u.id);
    }
    // Reserve seats in distance order. Subsequent clicks cannot overbook
    // the same transport while a squad is walking towards it.
    std::sort(candidates.begin(),candidates.end());
    for(const auto& candidate:candidates) {
        if(seats<=0) break;
        auto& u=units[find(candidate.second)-units.data()];
        auto path=boardingRoute(u,*transport);
        if(path.empty()) continue;
        stop({u.id});
        u.boarding=transportId;
        u.boardingBlockedUntil=0;
        u.nextPath=ticks+tickRate/2;
        u.path=std::move(path);
        --seats;
        accepted=true;
    }
    return accepted;
}

void Battle::embarkUnit(Unit& u,std::vector<Unit>& passengers) {
    // An unload order can restore this ID before the next missile update.
    // Drop the lock now, without affecting shells fired by the passenger.
    for(auto& e:effects)
        if(e.kind==Fx::Rocket && e.structure==Structure::Missile && e.shooter==u.id) e.shooter=-1;
    passengers.push_back(std::move(u));
    u.hp=0; // Defer removal until after iteration, without recording a casualty.
}

void Battle::updateBoarding() {
    bool changed=false;
    for(auto& u:units) if(u.boarding>=0 && u.hp>0) {
        if(seats(u.boarding)>0) continue;
        const auto* transport=find(u.boarding);
        if(!transport || transport->onPad || transport->team!=u.team ||
           passengerCount(*transport)>=transportCapacity(transport->role)) {
            u.boarding=-1;
            u.path.clear();
            continue;
        }
        if(u.stunned(ticks) || transport->stunned(ticks)) continue;
        if(!atRamp(*this,*transport,u.pos)) {
            if(ticks<u.nextPath) continue;
            u.nextPath=ticks+tickRate/2;
            if(!u.path.empty() && atRamp(*this,*transport,u.path.back())) continue;
            u.path=boardingRoute(u,*transport);
            // A Dropship can temporarily cross water or a rooftop.
            if(!u.path.empty()) u.boardingBlockedUntil=0;
            else if(transport->role!=Role::Dropship) u.boarding=-1;
            else if(!u.boardingBlockedUntil) u.boardingBlockedUntil=ticks+5*tickRate;
            else if(ticks>=u.boardingBlockedUntil) u.boarding=-1;
            continue;
        }
        u.boarding=u.target=u.focus=-1;
        u.path.clear();
        u.velocity={};
        u.lane=-1;
        embarkUnit(u,units[transport-units.data()].passengers);
        changed=true;
    }
    if(changed) std::erase_if(units,[](const Unit& u){return u.hp<=0;});
}

bool Battle::unload(const std::vector<int>& ids) { return unloadFor(0,ids); }

bool Battle::unloadFor(int owner,const std::vector<int>& ids) {
    if(winner>=0) return false;
    std::vector<Unit> landed;
    auto freeSpot=[&](Vec3 point) {
        const auto occupied=[&](const Unit& other) {
            return mobility(other)!=Mobility::Air && gap(point,other.pos)<unitSize(other)+1.55f;
        };
        return std::none_of(units.begin(),units.end(),occupied) &&
               std::none_of(landed.begin(),landed.end(),occupied);
    };
    for(auto& ship:units) {
        if(!transportCapacity(ship.role) || ship.stunned(ticks) || ship.onPad || ship.passengers.empty() || ship.team!=owner ||
           ship.hp<=0 || std::find(ids.begin(),ids.end(),ship.id)==ids.end()) continue;
        const auto before=landed.size();
        // Fill short rings from the rear hatch. A blocked or offshore
        // landing never discards troops who could not find a legal slot.
        const float start=ship.role==Role::Dropship?2.5f:6.25f;
        const float end=ship.role==Role::LandingCraft?22.f:10.f;
        for(float r=start;r<end+3.f && !ship.passengers.empty();r+=3.4f) {
            const int count=int(std::ceil(2*titan::kPi<float>*std::min(r,end)/3.2f));
            const float stride=2*titan::kPi<float>/count;
            for(int i=0;i<count && !ship.passengers.empty();++i) {
                const float a=ship.baseYaw+stride*((i+1)/2)*(i%2?1.f:-1.f);
                const auto p=onGround(ground(),ship.pos+Vec3{-titan::syncmath::sin(a),0,titan::syncmath::cos(a)}*std::min(r,end));
                if(!rampClear(*this,ship,p) || !freeSpot(p)) continue;
                auto& u=landed.emplace_back(std::move(ship.passengers.back()));
                ship.passengers.pop_back();
                u.pos=p;
                u.nextScan=ticks;
                u.hurt=0;
                u.yaw=u.baseYaw=ship.baseYaw;
            }
        }
        if(landed.size()>before) {
            if(!owner) stop({ship.id});
            else {
                ship.clearOrders();
                ship.path.clear();
                ship.focus=ship.target=ship.lane=-1;
                ship.attackMove=false;
            }
            for(auto& u:units) if(u.boarding==ship.id) {
                u.boarding=-1;
                u.path.clear();
                u.velocity={};
            }
        }
    }
    if(landed.empty()) return false;
    // Battle::find uses a binary search and passengers keep their old IDs.
    const auto byId=[](const Unit& a,const Unit& b){return a.id<b.id;};
    std::sort(landed.begin(),landed.end(),byId);
    const auto split=units.size();
    for(auto& u:landed) units.push_back(std::move(u));
    std::inplace_merge(units.begin(),units.begin()+split,units.end(),byId);
    updateSight();
    return true;
}

// A field crane works one vehicle at a time. Half-second pulses and a
// stable ID tie-break keep repair ownership independent of the local seat.
void Battle::fieldService(Unit& u) {
    if((ticks+u.id)%(tickRate/2) || u.hp<=0 || u.onPad) return;
    Unit* patient=nullptr;
    for(auto& v:units) {
        if(v.id==u.id || !allied(u.team,v.team) || v.hp<=0 || v.hp>=v.maxHp ||
           infantry(v.role) || v.onPad || mobility(v)==Mobility::Air || mobility(v)==Mobility::Water ||
           gap(u.pos,v.pos)>36.f || !v.path.empty()) continue;
        if(!patient || v.hp*patient->maxHp<patient->hp*v.maxHp ||
           (v.hp*patient->maxHp==patient->hp*v.maxHp && v.id<patient->id)) patient=&v;
    }
    if(!patient) return;
    patient->hp=std::min(patient->maxHp,patient->hp+36.f);
    effects.push_back({Fx::Service,centerOfUnit(u),centerOfUnit(*patient),u.team,0,.42f,Role::Custom});
}

void Battle::reclaim(const Unit& wreck) {
    // Settle each loss once, before the wreck becomes a cosmetic effect.
    // Nearby cranes compete for a single claim. Passengers have no separate hull.
    if(infantry(wreck.role) || mobility(wreck)==Mobility::Air || mobility(wreck)==Mobility::Water ||
       titan::waterDepth(ground(),wreck.pos)>0) return;
    const Unit* crane=nullptr;
    float best=44.f;
    for(const auto& u:units) {
        if(!fieldWorkshop(u) || u.deployment<1 || u.onPad || u.hp<=u.incoming || u.id==wreck.id ||
           credits[u.team]>=capacity[u.team]) continue;
        const float distance=gap(u.pos,wreck.pos);
        if(distance>best || (crane && distance==best && crane->id<u.id)) continue;
        best=distance;
        crane=&u;
    }
    if(!crane) return;
    const int t=crane->team;
    const bool yard=!lowPower(t) && std::any_of(buildings.begin(),buildings.end(),[&](const Building& b){
        return b.team==t && b.type==Structure::SalvageYard && b.progress==1 && !b.disabled && b.hp>b.incoming;
    });
    const int price=orderType(wreck.role,wreck.design).cost;
    const int value=std::min(capacity[t]-credits[t],price/(yard?4:8));
    if(!value) return;
    credits[t]+=value;
    stats[t].income+=value;
    Effect claim{Fx::Service,centerOfUnit(*crane),wreck.pos,t,0,.42f,Role::Custom};
    claim.phase=float(value);
    effects.push_back(claim);
}

bool Battle::toggleSiege(const std::vector<int>& ids) {
    if(winner>=0) return false;
    bool accepted=false;
    for(auto& u:units) if(canEntrench(u) && chosen(ids,u) && !u.onPad && u.repairPad<0 && u.refitPad<0) {
        const bool requested=!u.deploying;
        stop({u.id});
        u.deploying=requested;
        u.nextScan=ticks;
        accepted=true;
    }
    return accepted;
}

bool Battle::updateSiege(Unit& u) {
    if(!u.path.empty() || u.repairPad>=0 || u.refitPad>=0) u.deploying=false;
    const bool workshop=fieldWorkshop(u),walker=siegeWalker(u);
    if(autoplay[u.team] && workshop && u.repairPad<0 && u.refitPad<0 && (ticks+u.id)%24==0) {
        u.deploying=std::any_of(units.begin(),units.end(),[&](const Unit& other){
            return other.id!=u.id && other.team==u.team && other.hp>0 && other.hp<other.maxHp &&
                   !infantry(other.role) && !other.onPad && other.path.empty() &&
                   isLand(mobility(other)) && gap(u.pos,other.pos)<=36.f;
        });
        if(u.deploying) u.path.clear();
    }
    // Computer-controlled siege crews extend their outriggers against
    // distant contacts and retract them when rushed or out of targets.
    if(autoplay[u.team] && counterTruck(u.role) && u.repairPad<0 && u.refitPad<0 && u.path.empty() &&
       !u.deploying) positionSensor(u);
    if(autoplay[u.team] && !workshop && !counterTruck(u.role) && u.repairPad<0 && u.refitPad<0 && (ticks+u.id)%24==0) {
        bool near=false,far=false;
        const float reach=(walker?u.range+32.f:u.role==Role::AtlasLauncher?atlasRange:siegeRange)+sensorBonus(u.team);
        const auto observe=[&](float d) {
            near|=d<siegeMinimum+4;
            far|=d>=54.f && d<=reach;
        };
        for(const auto& v:units) {
            if(allied(u.team,v.team) || mobility(v)==Mobility::Air || !canSeeUnit(u.team,v)) continue;
            observe(gap(u.pos,v.pos));
        }
        if(ticks>=firstRaid(u.team)) for(const auto& b:buildings)
            if(!allied(u.team,b.team) && b.hp>0 && canSee(u.team,b.pos)) observe(gap(u.pos,b.pos));
        u.deploying=far && (walker || !near);
        if(u.deploying) u.path.clear();
    }
    const int progress=int(std::round(u.deployment*siegeTicks));
    if(progress==(u.deploying?siegeTicks:0)) return false;
    u.deployment=float(progress+(u.deploying?1:-1))/siegeTicks;
    u.velocity={};
    u.nextScan=ticks+1;
    return true;
}
} // namespace tc
