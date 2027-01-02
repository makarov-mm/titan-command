#include "battle.hpp"
#include "arena/district.hpp"

#include <algorithm>
#include <cmath>

namespace tc {
namespace {
constexpr float doorReach=7.6f;
constexpr float tau=2*titan::kPi<float>;
float distance(Vec3 a,Vec3 b) { return titan::syncmath::hypot(a.x-b.x,a.z-b.z); }
Vec3 face(const titan::Cover& box,Vec3 p) {
    auto q=box.center;
    for(int k:{0,2}) q[k]+=std::clamp(p[k]-q[k],-box.half[k],box.half[k]);
    return q;
}
Vec3 perimeter(const titan::Cover& box,float angle,float gap) {
    const Vec3 v{titan::syncmath::sin(angle),0,titan::syncmath::cos(angle)};
    return box.center+v/std::max(std::abs(v.x)/(box.half.x+gap),std::abs(v.z)/(box.half.z+gap));
}
bool plot(int id) { return id>=cityTargetBase && id-cityTargetBase<citySiteCount; }
}

int Battle::seats(int id) const {
    if(plot(id)) {
        const auto i=id-cityTargetBase;
        const auto& c=city[i];
        if(c.bridge || c.depot || c.hp<=0) return 0;
        const auto& lot=titan::coverFor(ground())[i];
        // Damage never evicts occupants before the final collapse.
        return std::clamp(2+titan::blockLevels(ground(),lot,0).floors/2+
                          int(lot.half.x*lot.half.z/85),4,10);
    }
    const auto* site=building(id);
    return site && site->progress>=1 && bunker(site->type) ? 5 : 0;
}

int Battle::shelterOwner(int id) const {
    if(plot(id)) return city[id-cityTargetBase].owner;
    const auto* site=building(id);
    return site && bunker(site->type)?site->team:-1;
}

titan::Cover Battle::shelterBox(int id) const {
    if(plot(id)) return obstacles[id-cityTargetBase];
    const auto* site=building(id);
    return site?foundation(*site):titan::Cover{};
}

bool Battle::enter(const std::vector<int>& ids,int id,int team) {
    int available=seats(id)-occupants(id);
    if(winner>=0 || team<0 || team>=settings.players || defeated[team] || available<=0 ||
       (shelterOwner(id)>=0 && shelterOwner(id)!=team)) return false;
    const auto box=shelterBox(id);
    if(plot(id) ? !cityVisible(team,id-cityTargetBase) : !canSee(team,box.center)) return false;
    bool accepted=false;
    std::vector<std::pair<float,int>> candidates;
    for(const auto& u:units) {
        if(u.team!=team || u.hp<=0 || !infantry(u.role)) continue;
        if(u.boarding==id) --available;
        if(std::find(ids.begin(),ids.end(),u.id)==ids.end()) continue;
        if(u.boarding==id) accepted=true;
        else candidates.emplace_back(distance(u.pos,face(box,u.pos)),u.id);
    }
    // A neutral building has no owner until a soldier actually reaches a door.
    // Two opposing squads can race for it, but never share it.
    std::sort(candidates.begin(),candidates.end());
    for(const auto& [gap,soldier]:candidates) {
        if(available<=0) break;
        auto& u=units[find(soldier)-units.data()];
        std::vector<Vec3> path;
        if(gap>doorReach) {
            std::vector<Vec3> doors;
            for(int i=0;i<32;++i) {
                const auto p=onGround(ground(),perimeter(box,tau*i/32,5.25f));
                if(passable(p)) doors.push_back(p);
            }
            std::sort(doors.begin(),doors.end(),[&](Vec3 a,Vec3 b){
                const auto da=distance(u.pos,a),db=distance(u.pos,b);
                if(da!=db) return da<db;
                return a.x!=b.x?a.x<b.x:a.z<b.z;
            });
            for(auto p:doors) {
                path=route(u.pos,p);
                if(!path.empty()) break;
            }
            if(path.empty()) continue;
        }
        u.clearOrders();
        u.path=std::move(path);
        u.crossing=u.repairId=u.focus=u.target=u.lane=-1;
        u.servicing=u.capturing=u.triage=u.attackMove=false;
        u.serviceTicks=0;
        u.serviceProgress=0;
        u.boarding=id;
        --available;
        accepted=true;
    }
    return accepted;
}

void Battle::updateGarrisons() {
    bool changed=false;
    for(auto& u:units) {
        const int id=u.boarding;
        if(id<0 || u.stunned(ticks) || !infantry(u.role) || (!plot(id) && !building(id))) continue;
        const int owner=shelterOwner(id);
        if(occupants(id)>=seats(id) || (owner>=0 && owner!=u.team)) {
            u.boarding=-1;
            u.path.clear();
            continue;
        }
        const auto box=shelterBox(id);
        if(distance(u.pos,face(box,u.pos))>doorReach) {
            if(u.path.empty()) u.boarding=-1;
            continue;
        }
        if(plot(id)) {
            auto& site=city[id-cityTargetBase];
            site.owner=u.team;
            site.lastThreat=ticks;
        }
        u.boarding=u.target=u.focus=-1;
        u.path.clear();
        u.velocity={};
        u.pos=onGround(ground(),box.center);
        u.nextScan=ticks;
        embarkUnit(u,garrisons[id]);
        changed=true;
    }
    if(changed) std::erase_if(units,[](const Unit& u){return u.hp<=0;});
}

void Battle::redeployGarrisons(int team) {
    // Called only on an active AI's decision tick, before iterating units.
    // Walk the city, not the crew map: an exit may erase its own entry.
    if(garrisons.empty()) return;
    for(int i=0;i<citySiteCount;++i) {
        auto& site=city[i];
        const int id=cityTargetBase+i;
        if(site.owner!=team || site.depot || !occupants(id)) continue;
        const auto box=shelterBox(id);
        const bool threatened=std::any_of(units.begin(),units.end(),[&](const Unit& u) {
            if(allied(team,u.team) || u.range<=0 || !canSeeUnit(team,u)) return false;
            return distance(u.pos,face(box,u.pos))<=std::max(72.f,unitRange(u)+8.f);
        });
        if(threatened) site.lastThreat=ticks;
        // Keep cover through brief lulls, then return the survivors to
        // normal orders. A blocked exit will be retried next decision.
        if(ticks-site.lastThreat>=15*tickRate) releaseCrew(id,box,false);
    }
}

bool Battle::evacuate(int id) {
    if(winner>=0 || shelterOwner(id)!=0 || !occupants(id)) return false;
    if(!releaseCrew(id,shelterBox(id),false)) return false;
    updateSight();
    return true;
}

bool Battle::releaseCrew(int id,const titan::Cover& box,bool collapse) {
    const auto it=garrisons.find(id);
    if(it==garrisons.end()) return false;
    auto& crew=it->second;
    const int count=int(crew.size());
    // Start each survivor on a different bearing. Use successive rings
    // around the footprint when adjacent streets are full or flooded.
    for(int i=0;i<count;++i) {
        Vec3 dest{};
        bool found=false;
        for(int ring=0;ring<(collapse?12:2) && !found;++ring) for(int j=0;j<40;++j) {
            const float a=tau*(float(i)/count+((j+1)/2)*(j%2?1.f:-1.f)/40.f);
            const auto p=onGround(ground(),perimeter(box,a,5.25f+ring*3.5f));
            if(!passable(p) || (!collapse && distance(p,face(box,p))>doorReach)) continue;
            if(std::any_of(units.begin(),units.end(),[&](const Unit& other){
                return other.hp>0 && mobility(other)!=Mobility::Air && distance(p,other.pos)<1.55f+unitSize(other);
            })) continue;
            dest=p;
            found=true;
            break;
        }
        if(!found && !collapse) break;
        if(!found) {
            // Every nearby exit is blocked. Reserve ground positions, including
            // those of survivors already placed during this collapse.
            std::vector<Vec3> taken;
            for(const auto& other:units)
                if(other.hp>0 && mobility(other)!=Mobility::Air) taken.push_back(other.pos);
            dest=slot(box.center,taken);
        }
        auto& u=units.emplace_back(std::move(crew.back()));
        crew.pop_back();
        u.pos=u.waypoint=dest;
        u.stalledAt=u.nextScan=ticks;
        u.yaw=u.baseYaw=titan::syncmath::atan2(dest.x-box.center.x,box.center.z-dest.z);
        u.target=u.focus=-1;
        u.hurt=collapse?1.f:0.f;
        if(collapse) u.hp=std::max(1.f,.85f*u.hp);
    }
    if(int(crew.size())==count) return false;
    // Restore binary-search order after returning the original unit IDs.
    std::sort(units.begin(),units.end(),[](const Unit& a,const Unit& b){return a.id<b.id;});
    for(auto& u:units) if(u.boarding==id) {u.boarding=-1;u.path.clear();}
    if(crew.empty()) {
        garrisons.erase(it);
        if(plot(id)) city[id-cityTargetBase].owner=-1;
    }
    return true;
}

void Battle::defendShelters() {
    for(auto& [id,crew]:garrisons) {
        const auto box=shelterBox(id);
        const auto* fort=building(id);
        if(!fort && !plot(id)) continue;
        const auto levels=fort?titan::BlockLevels{}:titan::blockLevels(ground(),
            titan::coverFor(ground())[id-cityTargetBase],city[id-cityTargetBase].stage());
        for(auto& u:crew) {
            if(u.range<=0 || u.ready[0]>ticks || u.nextScan>ticks) continue;
            u.nextScan=ticks+6;
            float best=unitRange(u)+.001f;
            int target=-1;
            Vec3 muzzle{},hit{};
            auto consider=[&](int other,Vec3 aim,Vec3 half=Vec3{}) {
                auto p=face(box,aim);
                const auto d=distance(p,face({aim,half},p));
                if(d>=best) return;
                p.y=fort ? fort->pos.y+(spec(fort->type).half.y*2.f-.35f)
                         : levels.podium+levels.rise*(.58f+u.id%std::min(3,levels.floors));
                if(u.role==Role::Grenadier ? !grenadePath(p,aim,id,other) : !clearFire(p,aim,id,other)) return;
                best=d;
                muzzle=p;
                hit=aim;
                target=other;
            };
            for(const auto& v:units) if(!allied(u.team,v.team) && v.hp>0 &&
                (mobility(v)!=Mobility::Air || canAttackAir(u)) && canSeeUnit(u.team,v))
                consider(v.id,centerOfUnit(v));
            if(target<0) {
                for(const auto& site:buildings) if(!allied(u.team,site.team) && canSee(u.team,site.pos)) {
                    const auto half=spec(site.type).half;
                    consider(site.id,site.pos+Vec3{0,half.y,0},half);
                }
                for(const auto& [other,group]:garrisons) if(plot(other) && !allied(u.team,group.front().team) &&
                    cityVisible(u.team,other-cityTargetBase))
                    consider(other,cityAim(other-cityTargetBase,box.center));
            }
            if(target<0) continue;
            if(plot(id)) city[id-cityTargetBase].lastThreat=ticks;
            fire(u,hit,target,best,id,muzzle);
        }
    }
}
} // namespace tc
