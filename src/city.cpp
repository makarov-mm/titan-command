#include "battle.hpp"
#include "arena/district.hpp"
#include <limits>
#include <algorithm>
#include <cmath>

namespace tc {
namespace {
constexpr int buildTicks=8*tickRate;
constexpr float workDistance=8.f;
float wallDistance(Vec3 from,const titan::Cover& box) {
    return titan::syncmath::hypot(std::max(0.f,std::abs(from.x-box.center.x)-box.half.x),
                      std::max(0.f,std::abs(from.z-box.center.z)-box.half.z));
}
int peer(const titan::Cover& box,int i) {
    return box.kind==titan::CoverKind::NorthApproach?i+1:i-1;
}
}

void Battle::initCity() {
    city={};
    street.clear();
    for(const auto& prop:titan::streetPlan(ground())) {
        const auto covered=std::any_of(buildings.begin(),buildings.end(),[&](const Building& b){
            const auto lot=foundation(b);
            return std::abs(lot.center.x-prop.pos.x)<lot.half.x+prop.half.x &&
                   std::abs(lot.center.z-prop.pos.z)<lot.half.z+prop.half.z;
        });
        street.push_back({prop,(prop.omitted || covered)?0.f:prop.durability(),0.f,prop.omitted});
    }
    const auto& plots=titan::coverFor(this->ground());
    for(int i=0;i<citySiteCount;++i) {
        const auto& box=plots[i];
        if(box.kind==titan::CoverKind::Tenement) {
            const float floors=std::round((2*box.half.y-titan::groundHeight(this->ground(),box.center))/4);
            city[i].hp=city[i].maxHp=510+90*floors;
        } else if(box.kind!=titan::CoverKind::Local) {
            city[i].bridge=true;
            city[i].maxHp=crossingHealth;
        }
    }
}

int Battle::cityAt(Vec3 point) const {
    if(!std::isfinite(point.x) || !std::isfinite(point.z)) return -1;
    const auto& plots=titan::coverFor(this->ground());
    for(int i=0;i<citySiteCount;++i) {
        const auto& c=city[i];
        const auto& box=plots[i];
        if((c.bridge ? !c.open : c.hp>0) && wallDistance(point,box)<=.5f && cityVisible(0,i)) return i;
    }
    return -1;
}

bool Battle::cityContact(int team,int id) const {
    if(!cityHostile(team,id)) return false;
    if(const auto* a=animal(id)) return canSee(team,a->pos);
    return id>=streetTargetBase ? canSee(team,street[id-streetTargetBase].prop.pos) :
                                 cityVisible(team,id-cityTargetBase);
}

bool Battle::cityHostile(int team,int id) const {
    if(const auto* a=animal(id)) return a->hp>0;
    if(id>=streetTargetBase) return id-streetTargetBase<int(street.size()) && street[id-streetTargetBase].hp>0;
    if(id<cityTargetBase || id>=cityTargetBase+citySiteCount) return false;
    const auto& c=city[id-cityTargetBase];
    return c.hp>0 && !allied(team,c.owner);
}

// Aim just inside the near face. A wall counts as within reach before its
// center does, particularly for bombers directly over broad apartment blocks.
Vec3 Battle::cityAim(int index,Vec3 from) const {
    if(index>=animalTargetBase-cityTargetBase) {
        const auto* a=animal(index+cityTargetBase);
        return a?a->aim():from;
    }
    if(index>=citySiteCount) {
        const auto& p=street[index-citySiteCount].prop;
        return p.pos+Vec3{0,p.half.y,0};
    }
    const auto& box=obstacles[index];
    Vec3 point=box.center;
    for(int axis:{0,2}) point[axis]+=std::clamp(from[axis]-box.center[axis],
                                             1.f-box.half[axis],box.half[axis]-1.f);
    const auto ground=titan::groundHeight(this->ground(),point);
    point.y=city[index].bridge?ground+.45f:std::max(ground+1.5f,ground+(2*box.half.y-ground)*.58f);
    return point;
}

bool Battle::cityOrder(const std::vector<int>& ids,int index) {
    if(index<0 || index>=citySiteCount || winner>=0) return false;
    const auto& c=city[index];
    const auto& box=titan::coverFor(this->ground())[index];
    if(!cityVisible(0,index)) return false;
    if(!c.bridge) {
        if(!c.depot && (c.owner<0 || c.owner==0)) return enter(ids,cityTargetBase+index);
        return attack(ids,cityTargetBase+index);
    }
    if(c.open) return false;
    const auto& opposite=titan::coverFor(this->ground())[peer(box,index)];
    Unit* worker=nullptr;
    auto best=std::numeric_limits<float>::max();
    for(auto& u:units) {
        if(u.team || u.role!=Role::Engineer || u.hp<=0 ||
            std::find(ids.begin(),ids.end(),u.id)==ids.end()) continue;
        const float gap=std::min(wallDistance(u.pos,box),wallDistance(u.pos,opposite));
        if(gap<best) {worker=&u;best=gap;}
    }
    if(!worker) return false;
    // Both abutments show the same work order. Selecting the far ramp
    // must not restart it.
    if(worker->crossing==index || worker->crossing==peer(box,index)) return true;
    std::vector<Vec3> path;
    if(best>workDistance) {
        float nearest=std::numeric_limits<float>::max();
        // A click on either fragment is one repair order. Reach the
        // closest bank first instead of marching around the entire cut.
        const auto middle=titan::crossing::center(box);
        for(float sign:{-1.f,1.f}) for(float corner:{0.f,-.62f,.62f}) {
            const auto end=middle+Vec3{corner*box.half.x,0,sign*(titan::crossing::halfSpan+5.5f)};
            float gap=length(end-worker->pos);
            if(gap>=nearest || !passable(end)) continue;
            auto trial=route(worker->pos,end);
            if(!trial.empty()) {nearest=gap;path=std::move(trial);}
        }
        if(path.empty()) return false;
    }
    stop({worker->id});
    worker->path=std::move(path);
    worker->crossing=index;
    return true;
}

void Battle::blastCity(Vec3 point,float radius,float damage,int team,int source,int origin) {
    for(int i=0;i<int(street.size());++i) {
        const auto& s=street[i];
        if(s.hp<=0) continue;
        const auto& p=s.prop;
        const auto delta=point-p.pos;
        const Vec3 nearest=p.pos+Vec3{std::clamp(delta.x,-p.half.x,p.half.x),
                    std::clamp(delta.y,.25f,p.half.y*2),std::clamp(delta.z,-p.half.z,p.half.z)};
        const float gap=length(nearest-point);
        if(gap<radius && clearFire(point,nearest,origin,streetTargetBase+i))
            dealDamage(source,team,streetTargetBase+i,damage*(1-gap/radius));
    }
    for(int i=0;i<citySiteCount;++i) {
        auto& c=city[i];
        if(c.hp<=0 || allied(team,c.owner)) continue;
        const auto& box=obstacles[i];
        float dist=wallDistance(point,box);
        if(dist>=radius) continue;
        dist=titan::syncmath::hypot(dist,std::max(0.f,point.y-2*box.half.y));
        if(dist<radius && clearFire(point,cityAim(i,point),origin,cityTargetBase+i))
            dealDamage(source,team,cityTargetBase+i,damage*(1-dist/radius));
    }
}

// The repaired plates share the road. Clear only the space reclaimed by
// the two fallen ramps. Active ground routes are checked again by advance().
void Battle::rerouteCrossings() {
    const auto& plots=titan::coverFor(this->ground());
    std::vector<Vec3> taken;
    for(const auto& u:units) if(mobility(u)!=Mobility::Air) taken.push_back(u.pos);
    for(auto& u:units) {
        const auto m=mobility(u);
        if(m!=Mobility::Hover && !isLand(m)) continue;
        if(passable(u.pos,m)) continue;
        for(int i=0;i<citySiteCount;++i) {
            const auto& c=city[i];
            const auto& ramp=plots[i];
            if(!c.bridge || c.open || c.lastThreat!=ticks ||
               std::abs(u.pos.x-ramp.center.x)>ramp.half.x+unitRadius ||
               std::abs(u.pos.z-ramp.center.z)>ramp.half.z+unitRadius) continue;
            const auto p=slot(u.pos,taken,m);
            u.pos=u.waypoint=p;
            u.velocity={};
            u.stalledAt=ticks;
            taken.push_back(p);
            if(!u.path.empty()) u.path=route(p,slot(u.path.back(),{},m),m);
            break;
        }
    }
}

void Battle::updateCity() {
    const auto& plots=titan::coverFor(this->ground());
    bool changed=false,closed=false;
    for(auto& s:street) {
        if(s.incoming>0 && s.hp>0) {
            s.hp=std::max(0.f,s.hp-s.incoming);
            if(!s.hp) {
                const auto p=s.prop.pos;
                Effect blast{Fx::Explosion,p,p+Vec3{0,1,0},-1,0,1.9f};
                blast.phase=1;
                blast.extent=s.prop.kind==titan::StreetKind::Car?Vec3{4,2,4}:Vec3{2,2,2};
                effects.push_back(blast);
            }
        }
        s.incoming=0;
        if(!s.hp && !s.knownGone && canSee(0,s.prop.pos)) s.knownGone=true;
    }
    for(int i=0;i<citySiteCount;++i) {
        auto& site=city[i];
        if(site.bridge) {
            if(!site.open || plots[i].kind!=titan::CoverKind::NorthApproach) continue;
            auto& other=city[i+1];
            const float damage=site.incoming+other.incoming;
            site.incoming=other.incoming=0;
            if(damage<=0) continue;
            site.hp=other.hp=std::max(0.f,site.hp-damage);
            if(site.hp>0) continue;
            for(int j:{i,i+1}) {
                auto& ramp=city[j];
                ramp.open=false;
                ramp.progress=0;
                ramp.lastThreat=ticks;
                {
                    const auto p=onGround(this->ground(),plots[j].center);
                    Effect blast{Fx::Explosion,p,p+Vec3{0,1,0},-1,0,3.8f};
                    blast.phase=3;
                    blast.extent={plots[j].half.x,2.f,plots[j].half.z};
                    effects.push_back(blast);
                }
            }
            changed=closed=true;
            continue;
        }
        if(site.incoming<=0) continue;
        site.lastThreat=ticks;
        const auto old=site.stage();
        site.hp=std::max(0.f,site.hp-site.incoming);
        site.incoming=0;
        const auto stage=site.stage();
        if(old==stage) continue;
        const auto& plot=plots[i];
        const auto base=onGround(this->ground(),plot.center);
        const float height=std::max(4.f,plot.half.y*2-base.y);
        // Step in canonical seat order. Each client filters neutral debris
        // and collapse audio after restoring its own view.
        {
            const Vec3 origin=base+Vec3{0,height*(.76f-.19f*stage),0};
            Effect blast{Fx::Explosion,base,origin,-1,0,stage==3?4.2f:3.f};
            blast.phase=float(stage);
            blast.extent=plot.half;
            effects.push_back(blast);
        }
        if(stage==3) changed=true;
        else obstacles[i]=titan::damagedPlot(ground(),plot,stage,site.depot);
    }
    // A work order belongs to one Engineer. Its partner ramp shares the same
    // progress. Death or an explicit order to leave breaks the operation.
    for(int i=0;i<citySiteCount;++i) {
        auto& north=city[i];
        if(!north.bridge || north.open || plots[i].kind!=titan::CoverKind::NorthApproach) continue;
        auto& south=city[peer(plots[i],i)];
        Unit* worker=nullptr;
        for(auto& u:units) {
            if(u.crossing!=i && u.crossing!=i+1) continue;
            if(u.hp<=0 || u.role!=Role::Engineer ||
               std::min(wallDistance(u.pos,plots[i]),wallDistance(u.pos,plots[i+1]))>workDistance) continue;
            if(!worker || u.id==north.worker) worker=&u;
        }
        const int id=worker?worker->id:-1;
        if(id!=north.worker || !worker) north.progress=0;
        north.worker=south.worker=id;
        north.contested=false;
        if(worker) {
            worker->path.clear();
            for(auto& other:units) {
                if(other.hp>0 && !allied(worker->team,other.team) && mobility(other)!=Mobility::Air &&
                   (other.role!=Role::Submarine || canSeeUnit(worker->team,other)) &&
                   (wallDistance(other.pos,plots[i])<=12.f || wallDistance(other.pos,plots[i+1])<=12.f)) {
                    north.contested=true;
                    break;
                }
            }
            if(north.contested || worker->hurt>0) north.progress=0;
            else north.progress=std::min(1.f,north.progress+1.f/buildTicks);
            if(north.progress>.99999f) {
                north.progress=1;
                north.open=south.open=true;
                north.hp=south.hp=crossingHealth;
                north.worker=south.worker=-1;
                for(auto& u:units) if(u.crossing==i || u.crossing==i+1) {
                    u.crossing=-1;
                    u.path.clear();
                }
                changed=true;
            }
        }
        south.contested=north.contested;
        south.progress=north.progress;
    }
    if(changed) {
        buildGraph();
        if(closed) rerouteCrossings();
        for(int i=0;i<citySiteCount;++i)
            if(city[i].hp<=0 && occupants(cityTargetBase+i)) releaseCrew(cityTargetBase+i,plots[i],true);
    }
    for(int i=0;i<citySiteCount;++i) {
        auto& site=city[i];
        if(site.knownStage!=site.stage() && cityVisible(0,i)) site.knownStage=site.stage();
    }
}
} // namespace tc
