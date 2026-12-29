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
    return std::hypot(std::max(0.f,std::abs(from.x-box.center.x)-box.half.x),
                      std::max(0.f,std::abs(from.z-box.center.z)-box.half.z));
}
int peer(const titan::Cover& box,int i) {
    return box.kind==titan::CoverKind::WestApproach?i+1:i-1;
}
}

void Battle::initCity() {
    city={};
    const auto& plots=titan::coverFor(arena);
    for(int i=0;i<citySiteCount;++i) {
        const auto& box=plots[i];
        if(box.kind==titan::CoverKind::Tenement) {
            const float floors=std::round((2*box.half.y-titan::groundHeight(arena,box.center))/4);
            city[i].hp=city[i].maxHp=510+90*floors;
        } else if(box.kind!=titan::CoverKind::Local) city[i].bridge=true;
    }
}

int Battle::cityAt(Vec3 point) const {
    if(!std::isfinite(point.x) || !std::isfinite(point.z)) return -1;
    const auto& plots=titan::coverFor(arena);
    for(int i=0;i<citySiteCount;++i) {
        const auto& c=city[i];
        const auto& box=plots[i];
        if((c.bridge ? !c.open : c.hp>0) && wallDistance(point,box)<=.5f && cityVisible(0,i)) return i;
    }
    return -1;
}

bool Battle::cityHostile(int team,int id) const {
    if(id<cityTargetBase || id>=cityTargetBase+citySiteCount) return false;
    const auto& c=city[id-cityTargetBase];
    return c.hp>0 && !allied(team,c.owner);
}

// Aim just inside the near face. A wall counts as within reach before its
// center does, particularly for bombers directly over broad apartment blocks.
Vec3 Battle::cityAim(int index,Vec3 from) const {
    const auto& box=obstacles[index];
    Vec3 point=box.center;
    for(int axis:{0,2}) point[axis]+=std::clamp(from[axis]-box.center[axis],
                                             1.f-box.half[axis],box.half[axis]-1.f);
    const auto ground=titan::groundHeight(arena,point);
    point.y=std::max(ground+1.5f,ground+(2*box.half.y-ground)*.58f);
    return point;
}

bool Battle::cityOrder(const std::vector<int>& ids,int index) {
    if(index<0 || index>=citySiteCount || winner>=0) return false;
    const auto& c=city[index];
    const auto& box=titan::coverFor(arena)[index];
    if(!cityVisible(0,index)) return false;
    if(!c.bridge) {
        if(!c.depot && (c.owner<0 || c.owner==0)) return enter(ids,cityTargetBase+index);
        return attack(ids,cityTargetBase+index);
    }
    if(c.open) return false;
    Unit* worker=nullptr;
    auto best=std::numeric_limits<float>::max();
    for(auto& u:units) {
        if(u.team || u.role!=Role::Engineer || u.hp<=0 ||
            std::find(ids.begin(),ids.end(),u.id)==ids.end()) continue;
        const float gap=wallDistance(u.pos,box);
        if(gap<best) {worker=&u;best=gap;}
    }
    if(!worker) return false;
    // Both abutments show the same work order. Selecting the far ramp
    // must not restart it.
    if(worker->crossing==index || worker->crossing==peer(box,index)) return true;
    std::vector<Vec3> path;
    if(best>workDistance) {
        float nearest=std::numeric_limits<float>::max();
        // Keep the worker outside the expanded footprint until construction ends.
        for(int axis:{0,2}) for(float sign:{-1.f,1.f}) for(float corner:{-.7f,0.f,.7f}) {
            auto end=box.center;
            end[axis]+=sign*(box.half[axis]+5.5f);
            end[2-axis]+=corner*box.half[2-axis];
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
    for(int i=0;i<citySiteCount;++i) {
        auto& c=city[i];
        if(c.hp<=0 || allied(team,c.owner)) continue;
        const auto& box=obstacles[i];
        float dist=wallDistance(point,box);
        if(dist>=radius) continue;
        dist=std::hypot(dist,std::max(0.f,point.y-2*box.half.y));
        if(dist<radius && clearFire(point,cityAim(i,point),origin,cityTargetBase+i))
            dealDamage(source,team,cityTargetBase+i,damage*(1-dist/radius));
    }
}

void Battle::updateCity() {
    const auto& plots=titan::coverFor(arena);
    bool changed=false;
    for(int i=0;i<citySiteCount;++i) {
        auto& site=city[i];
        if(site.incoming<=0) continue;
        site.lastThreat=ticks;
        const auto old=site.stage();
        site.hp=std::max(0.f,site.hp-site.incoming);
        site.incoming=0;
        const auto stage=site.stage();
        if(old==stage) continue;
        const auto& plot=plots[i];
        const auto base=onGround(arena,plot.center);
        const float height=std::max(4.f,plot.half.y*2-base.y);
        // Keep collateral damage audible and visible only inside allied sight.
        if(cityVisible(0,i)) {
            const Vec3 origin=base+Vec3{0,height*(.76f-.19f*stage),0};
            Effect blast{Fx::Explosion,base,origin,0,0,stage==3?4.2f:3.f};
            blast.phase=float(stage);
            blast.extent=plot.half;
            effects.push_back(blast);
        }
        if(stage==3) changed=true;
        else obstacles[i]=titan::damagedPlot(arena,plot,stage,site.depot);
    }
    // A work order belongs to one Engineer. Its partner ramp shares the same
    // progress. Death or an explicit order to leave breaks the operation.
    for(int i=0;i<citySiteCount;++i) {
        auto& west=city[i];
        if(!west.bridge || west.open || plots[i].kind!=titan::CoverKind::WestApproach) continue;
        auto& east=city[peer(plots[i],i)];
        Unit* worker=nullptr;
        for(auto& u:units) {
            if(u.crossing!=i && u.crossing!=i+1) continue;
            if(u.hp<=0 || u.role!=Role::Engineer || wallDistance(u.pos,plots[u.crossing])>workDistance) continue;
            if(!worker || u.id==west.worker) worker=&u;
        }
        const int id=worker?worker->id:-1;
        if(id!=west.worker || !worker) west.progress=0;
        west.worker=east.worker=id;
        west.contested=false;
        if(worker) {
            worker->path.clear();
            for(auto& other:units) {
                if(other.hp>0 && !allied(worker->team,other.team) && mobility(other)!=Mobility::Air &&
                   (other.role!=Role::Submarine || canSeeUnit(worker->team,other)) &&
                   (wallDistance(other.pos,plots[i])<=12.f || wallDistance(other.pos,plots[i+1])<=12.f)) {
                    west.contested=true;
                    break;
                }
            }
            if(west.contested || worker->hurt>0) west.progress=0;
            else west.progress=std::min(1.f,west.progress+1.f/buildTicks);
            if(west.progress>.99999f) {
                west.progress=1;
                west.open=east.open=true;
                west.worker=east.worker=-1;
                for(auto& u:units) if(u.crossing==i || u.crossing==i+1) {
                    u.crossing=-1;
                    u.path.clear();
                }
                changed=true;
            }
        }
        east.contested=west.contested;
        east.progress=west.progress;
    }
    if(changed) {
        buildGraph();
        for(int i=0;i<citySiteCount;++i)
            if(city[i].hp<=0 && occupants(cityTargetBase+i)) releaseCrew(cityTargetBase+i,plots[i],true);
    }
    for(int i=0;i<citySiteCount;++i) {
        auto& site=city[i];
        if(site.knownStage!=site.stage() && cityVisible(0,i)) site.knownStage=site.stage();
    }
}
} // namespace tc
