#include "battle.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
namespace {
constexpr float dt=1.f/tickRate;
constexpr int replacementDelay=30*tickRate;
constexpr float approachRadius=20.f;
constexpr float deck=1.24f;
float distanceXZ(Vec3 a,Vec3 b) { return titan::syncmath::hypot(a.x-b.x,a.z-b.z); }
bool groundUnit(const Unit& u) {
    return isLand(mobility(u)) || mobility(u)==Mobility::Hover;
}
bool critical(const Unit& u) {
    return u.hp>0 && u.hp<=.30f*u.maxHp && u.hp!=u.rescueDeclinedAt && groundUnit(u) &&
           unitSize(u)>2 && u.repairPad<0 && u.refitPad<0;
}
bool padFor(const Building* b,int team) {
    return b && b->hp>0 && b->team==team && b->type==Structure::Repair && b->progress>=1;
}
Vec3 entryPoint(Vec3 pos,int compact) {
    const float edge=sectorLimit(compact)-6;
    if(std::abs(pos.x)>std::abs(pos.z)) pos.x=std::copysign(edge,pos.x);
    else pos.z=std::copysign(edge,pos.z);
    pos.y=32;
    return pos;
}
// The approach to the lift hook and the final roll across the workshop
// apron are scripted. Only the current customer can enter that footprint.
bool transit(Unit& u,Vec3 dest,float speed) {
    const Vec3 delta=dest-u.pos;
    const float span=length(delta);
    const Vec3 move=span<=speed*dt?delta:delta*(speed*dt/span);
    u.velocity=move*tickRate;
    u.pos+=move;
    if(titan::syncmath::hypot(move.x,move.z)>.002f) {
        const float target=titan::syncmath::atan2(move.x,-move.z);
        u.baseYaw+=std::clamp(titan::wrapAngle(target-u.baseYaw),-6.f*dt,6.f*dt);
        u.yaw=u.baseYaw;
        u.phase+=length(move)*.65f;
    }
    if(span>speed*dt) return false;
    u.pos=dest;
    u.velocity={};
    return true;
}
bool fly(Unit& u,Vec3 dest,float height) {
    // Stay above traffic and buildings until the last few metres.
    const float t=std::clamp(distanceXZ(u.pos,dest)/34.f,0.f,1.f);
    dest.y=height+(32-height)*t;
    return transit(u,dest,u.speed);
}
}

int Battle::carrierReady(int team) const {
    return team>=0 && team<settings.players && !defeated[team]?reserveCarriers[team]:0;
}
int Battle::carrierCount(int team) const {
    return carrierReady(team)+int(std::count_if(units.begin(),units.end(),[team](const Unit& u) {
        return u.team==team && u.role==Role::Carrier && u.hp>0 && !u.retiring;
    }));
}
const Unit* Battle::airlift(int carrierId) const {
    const auto* u=find(carrierId);
    return u && u->role==Role::Carrier && !u->passengers.empty()?&u->passengers.front():nullptr;
}
int Battle::repairQueue(int padId) const {
    if(padId<0) return 0;
    return int(std::count_if(units.begin(),units.end(),[padId](const Unit& u) {
        return u.hp>0 && (u.repairPad==padId || u.refitPad==padId);
    }));
}

bool Battle::parkingClear(const Unit& u,Vec3 point) const {
    return std::none_of(units.begin(),units.end(),[&](const Unit& other) {
        return other.id!=u.id && other.hp>0 && mobility(other)!=Mobility::Air &&
               distanceXZ(point,other.pos)<unitSize(u)+unitSize(other)+.5f;
    });
}

Vec3 Battle::parking(const Unit& u,Vec3 center) const {
    const auto m=mobility(u);
    // Favour a clear local exit. If a column fills the entire apron,
    // use a passable point and let normal collision separation resume.
    Vec3 fallback{};
    bool found=false;
    for(float radius:{15.f,18.f,20.f}) for(int i=0;i<32;++i) {
        const float a=2*titan::kPi<float>*i/32;
        Vec3 p=center+Vec3{titan::syncmath::sin(a)*radius,0,titan::syncmath::cos(a)*radius};
        if(!passable(p,m)) continue;
        p=onGround(ground(),p);
        if(!found) {fallback=p; found=true;}
        if(parkingClear(u,p)) return p;
    }
    return found?fallback:slot(center,{},m);
}

// Plan a replacement order from the same point where cancellation will
// put the vehicle. The entry may have filled up while the pad was busy.
Vec3 Battle::repairExit(const Unit& u) const {
    if(!u.onPad || !groundUnit(u)) return u.pos;
    const auto* pad=building(u.repairPad);
    if(!pad && passable(u.pos,mobility(u))) return onGround(ground(),u.pos);
    if(passable(u.padExit,mobility(u)) && parkingClear(u,u.padExit)) return u.padExit;
    return parking(u,pad?pad->pos:u.pos);
}

void Battle::cancelRepair(Unit& u) {
    if(u.repairPad<0 || u.role==Role::Carrier) return;
    if(u.onPad && groundUnit(u)) {
        u.pos=repairExit(u);
        u.velocity={};
    }
    // A player's stop or replacement order must not summon the aircraft
    // again immediately. A subsequent damage event makes it eligible again.
    u.rescueDeclinedAt=u.hp;
    u.repairPad=-1;
    u.onPad=u.leavingPad=false;
    u.path.clear();
}
const char* Battle::queueRepair(const std::vector<int>& ids,int padId) {
    return queueRepairFor(0,ids,padId);
}
const char* Battle::queueRepairFor(int team,const std::vector<int>& ids,int padId) {
    const auto* pad=building(padId);
    if(winner>=0 || !padFor(pad,team) || pad->disabled) return "No repair site";
    bool accepted=false,damaged=false;
    for(int id:ids) {
        const auto* ptr=find(id);
        if(!ptr || ptr->team!=team || ptr->role==Role::Carrier || unitSize(*ptr)<=2 || ptr->hp>=ptr->maxHp) continue;
        damaged=true;
        if(ptr->repairPad==padId) {accepted=true;continue;}
        const int ahead=repairQueue(padId);
        auto path=serviceRoute(*ptr,pad->pos,approachRadius);
        if(path.empty()) continue;
        // Keep the apron free until it is this unit's turn. A faster
        // follower must not overtake and pin the head against its bumper.
        if(ahead && groundUnit(*ptr)) {
            auto wait=serviceRoute(*ptr,pad->pos,32.f+10.f*((ahead-1)/5));
            if(!wait.empty()) path=std::move(wait);
        }
        Unit& u=units[ptr-units.data()];
        stopUnit(u);
        u.repairPad=padId;
        u.repairSequence=nextOrder++;
        u.deploying=false;
        u.path=std::move(path);
        u.retry=ticks+tickRate;
        accepted=true;
    }
    return accepted?nullptr:damaged?"No route":"Invalid order";
}

// Idle aircraft exist only in the reserve. A purchased craft increases the
// total, but replacement is based on the number of surviving repair pads.
void Battle::staffCarriers() {
    std::array<int,maxPlayers> pads{},active{};
    for(const auto& b:buildings) if(padFor(&b,b.team)) {
        ++pads[b.team];
        if(!b.disabled && power[b.team]>=demand[b.team]) ++active[b.team];
    }
    for(int t=0;t<settings.players;++t) {
        if(defeated[t]) {reserveCarriers[t]=fundedPads[t]=replacementAt[t]=0; continue;}
        if(!pads[t] && !fundedPads[t]) continue;
        auto& reserve=reserveCarriers[t];
        auto& due=replacementAt[t];
        const int change=pads[t]-fundedPads[t];
        fundedPads[t]=pads[t];
        if(change>0) reserve+=change;
        if(change<0) {
            // Decommission the withdrawn grant at the end of a flight
            // if there is no idle craft. Never discard an airborne patient.
            int remove=std::min(-change,std::max(0,carrierCount(t)-pads[t]));
            const int idle=std::min(remove,reserve);
            remove-=idle;
            reserve-=idle;
            for(auto& c:units) if(remove>0 && c.team==t && c.role==Role::Carrier && !c.retiring) {
                c.retiring=true;
                --remove;
            }
        }
        const int fleet=carrierCount(t);
        if(fleet>=pads[t]) due=0;
        else if(!due) due=ticks+replacementDelay;
        else if(ticks>=due) {
            ++reserve;
            due=fleet+1<pads[t]?ticks+replacementDelay:0;
        }
        if(!active[t]) continue;
        while(reserve>0) {
            const Unit* casualty=nullptr;
            for(const auto& u:units) if(u.team==t && critical(u)) {
                if(casualty && casualty->hp*u.maxHp<=u.hp*casualty->maxHp) continue;
                if(std::none_of(units.begin(),units.end(),[&](const Unit& c){
                    return c.role==Role::Carrier && c.rescueTarget==u.id;
                })) casualty=&u;
            }
            if(!casualty) break;
            // deploy may reallocate units. Copy the destination first.
            const int id=casualty->id;
            deploy(Role::Carrier,t,entryPoint(casualty->pos,settings.compact));
            auto& c=units.back();
            c.rescueTarget=id;
            c.pos.y=32;
            --reserve;
        }
    }
}

void Battle::routeCarrier(Unit& c,std::vector<Unit>& arrivals) {
    if(c.stunned(ticks)) return;
    const int t=c.team;
    if(c.passengers.empty() && c.rescueTarget>=0) {
        const auto* candidate=find(c.rescueTarget);
        if(!candidate || !critical(*candidate) || !fundedPads[t] || candidate->team!=t) c.rescueTarget=-1;
        else {
            if(!fly(c,candidate->pos,candidate->pos.y+15.f)) return;
            auto& patient=units[candidate-units.data()];
            embarkUnit(patient,c.passengers);
            auto& load=c.passengers.front();
            load.clearOrders();
            load.triage=false;
            load.velocity={};
            load.path.clear();
            load.attackMove=load.servicing=load.deploying=false;
            // Keep the mining order through both a repair and an emergency drop.
            // A stopped truck stays parked. The old route is no longer valid.
            if(load.role==Role::Harvester) {
                load.field=-1;
                load.manualTravel=false;
                load.returning=load.cargo>0;
                load.retry=ticks;
            }
            load.deployment=0;
            load.focus=load.target=load.repairId=load.dock=load.boarding=-1;
            load.extraction=load.serviceTicks=0;
            load.serviceProgress=0;
        }
    }
    if(c.passengers.empty()) {
        if(fly(c,entryPoint(c.pos,settings.compact),32)) {
            if(!c.retiring && !defeated[t]) ++reserveCarriers[t];
            c.hp=0;
        }
        return;
    }

    // Prefer a free pad even if it is farther away. Keep a reservation if
    // another pad is equally busy, so two carriers never swap queues forever.
    const Building* chosen=nullptr;
    int best=0;
    float nearest=0;
    for(const auto& site:buildings) if(padFor(&site,t)) {
        const bool current=site.id==c.repairPad;
        const int load=repairQueue(site.id)-(current?1:0);
        const int score=(site.disabled?1000000:0)+load;
        const float d=current?-1.f:distanceXZ(site.pos,c.pos);
        if(!chosen || score<best || (score==best && d<nearest)) {
            chosen=&site;
            best=score;
            nearest=d;
        }
    }
    if(!chosen) {
        // The last pad fell during the return trip. Set the patient down
        // safely on the closest reachable surface instead of stranding it.
        auto& u=c.passengers.front();
        if(c.repairPad!=-2) {
            c.padExit=slot(c.pos,{},mobility(u));
            c.repairPad=-2;
        }
        if(!passable(c.padExit,mobility(u))) c.padExit=slot(c.pos,{},mobility(u));
        if(!fly(c,c.padExit,c.padExit.y+15.f)) return;
        u.pos=c.padExit;
        arrivals.push_back(std::move(u));
        c.passengers.clear();
        c.rescueTarget=c.repairPad=-1;
    } else if(c.repairPad!=chosen->id) {
        c.repairPad=chosen->id;
        c.repairSequence=nextOrder++;
    }
}

void Battle::workPad(const Building& pad,std::vector<Unit>& arrivals) {
    Unit* first=nullptr;
    bool refitting=false;
    Unit* airborne=nullptr;
    Unit* served=nullptr;
    for(auto& u:units) {
        if(u.hp<=0 || u.team!=pad.team) continue;
        if(u.refitPad==pad.id && u.refitTicks>0 && distanceXZ(u.pos,pad.pos)<=20.f &&
           !partIssue(u.refitDesign,u.team)) refitting=true;
        if(u.repairPad!=pad.id) continue;
        if(u.onPad) served=&u;
        if(!first || u.repairSequence<first->repairSequence) first=&u;
        if(u.role==Role::Carrier && !u.passengers.empty() &&
           (!airborne || u.repairSequence<airborne->repairSequence)) airborne=&u;
    }
    if(!first) return;
    // Repairs follow the order queue. A tank still crossing the map is the
    // exception. It does not keep a loaded Carrier circling over a free deck.
    if(served) first=served;
    else if(airborne && first->role!=Role::Carrier && distanceXZ(first->pos,pad.pos)>60.f) first=airborne;
    const bool running=!pad.disabled && power[pad.team]>=demand[pad.team] && !refitting;
    const auto center=pad.pos+Vec3{0,deck,0};
    int waiting=0;
    for(auto& c:units) if(c.hp>0 && !c.stunned(ticks) && c.role==Role::Carrier && c.repairPad==pad.id &&
                            (&c!=first || !running)) {
        // Different holding points keep loaded craft individually targetable.
        const float a=2.4f*waiting;
        const float r=13.f+3.f*std::sqrt(float(waiting));
        const float edge=sectorLimit(settings.compact)-6;
        auto p=center+Vec3{titan::syncmath::sin(a)*r,0,titan::syncmath::cos(a)*r};
        p.x=std::clamp(p.x,-edge,edge);
        p.z=std::clamp(p.z,-edge,edge);
        fly(c,p,27.f);
        ++waiting;
    }
    auto& u=*first;
    if(u.stunned(ticks)) return;
    if(u.role==Role::Carrier) {
        if(!running || !fly(u,center,center.y+15.f)) return;
        auto& patient=u.passengers.front();
        patient.repairPad=pad.id;
        patient.repairSequence=u.repairSequence;
        patient.onPad=true;
        patient.pos=center;
        patient.padExit=parking(patient,center);
        arrivals.push_back(std::move(patient));
        u.passengers.clear();
        u.repairPad=u.rescueTarget=-1;
        return;
    }

    if(!u.onPad) {
        if(u.hp>=u.maxHp) {cancelRepair(u);return;}
        if(distanceXZ(u.pos,pad.pos)>approachRadius+.5f) {
            if(ticks>=u.retry && (u.path.empty() || distanceXZ(u.pos,pad.pos)<38.f)) {
                auto path=serviceRoute(u,pad.pos,approachRadius);
                if(!path.empty()) u.path=std::move(path);
                u.retry=ticks+2*tickRate;
                if(u.path.empty()) cancelRepair(u);
            }
            return;
        }
        if(!running || u.deployment>0) return;
        u.padExit=u.pos;
        u.onPad=true;
        u.path.clear();
        u.velocity={};
        u.target=u.focus=-1;
    }
    if(u.leavingPad) {
        if(!passable(u.padExit,mobility(u)) || !parkingClear(u,u.padExit)) u.padExit=parking(u,center);
        if(transit(u,u.padExit,24.f)) cancelRepair(u);
        return;
    }
    // A resumed refit waits for the vehicle already on the deck.
    if(pad.disabled || power[pad.team]<demand[pad.team]) {u.velocity={}; return;}
    // Ships at a coastal pad and aircraft remain alongside the workshop.
    if(groundUnit(u) && !transit(u,center,24.f)) return;
    u.hp=std::min(u.maxHp,u.hp+85.f*dt);
    if(u.hp>=u.maxHp) {
        if(groundUnit(u)) {
            u.padExit=parking(u,center);
            u.leavingPad=true;
        } else cancelRepair(u);
    }
}

void Battle::updateRescue() {
    staffCarriers();
    std::vector<Unit> arrivals;
    bool flights=false;
    for(auto& u:units) {
        if(u.role==Role::Carrier) {
            flights=true;
            routeCarrier(u,arrivals);
        } else if(u.repairPad>=0 && !padFor(building(u.repairPad),u.team)) {
            cancelRepair(u);
            u.rescueDeclinedAt=0;
        }
    }
    for(const auto& b:buildings) if(padFor(&b,b.team)) workPad(b,arrivals);
    if(!flights) return;

    // No mutation of the world vector while orders hold references. Restore
    // the original IDs in sorted order for find(), groups and queued jobs.
    std::erase_if(units,[](const Unit& u){return u.hp<=0;});
    for(auto& u:arrivals) {
        const auto pos=std::lower_bound(units.begin(),units.end(),u.id,
            [](const Unit& a,int id){return a.id<id;});
        units.insert(pos,std::move(u));
    }
}
} // namespace tc
