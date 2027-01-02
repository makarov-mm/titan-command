#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace tc {
namespace {
constexpr float pursuitLimit=32.f;
float distanceXZ(Vec3 a,Vec3 b) {
    return titan::syncmath::hypot(a.x-b.x,a.z-b.z);
}
}

bool Battle::setStance(const std::vector<int>& ids,Stance value) {
    if(winner>=0 || autoplay[0]) return false;
    bool changed=false;
    for(auto& u:units) {
        if(u.team || u.role==Role::Carrier || u.range<=0 ||
           std::find(ids.begin(),ids.end(),u.id)==ids.end()) continue;
        // A stance switch must not cancel a paid refit or a trip to a pad.
        if((value==Stance::Hold || u.pursuing) && u.repairPad<0 && u.refitPad<0 &&
           u.boarding<0 && !u.recall) stop({u.id});
        u.stance=value;
        if(value==Stance::Aggressive && !u.busy()) u.nextPath=ticks;
        u.nextScan=ticks;
        changed=true;
    }
    return changed;
}

void Battle::pursue(Unit& u,float reach) {
    // Look beyond weapon range only when no explicit job is in progress.
    if(u.busy() || u.patrolling || u.pursuing || !u.orders.empty() ||
       autoplay[u.team] || bomber(u)) return;
    if(ticks<u.nextPath) return;
    std::vector<std::pair<float,int>> contacts;
    for(const auto& v:units) {
        if(allied(u.team,v.team) || (mobility(v)==Mobility::Air && !canAttackAir(u))) continue;
        if(u.role==Role::Tempest && !validArcTarget(&v,ticks)) continue;
        const float distance=distanceXZ(u.pos,v.pos);
        if(distance<=reach || distance>=reach+pursuitLimit || !canSeeUnit(u.team,v)) continue;
        contacts.emplace_back(distance,v.id);
    }
    if(contacts.empty()) return;
    std::sort(contacts.begin(),contacts.end());
    // Try nearby alternatives before backing off. Ordinary in-range scans
    // and explicit attack orders remain available during this cooldown.
    const auto m=mobility(u);
    for(size_t i=0;i<contacts.size() && i<3;++i) {
        const auto& v=*find(contacts[i].second);
        if(m!=Mobility::Air) {
            const auto hit=centerOfUnit(v);
            if(m==Mobility::Water || (isLand(m) && titan::waterDepth(ground(),hit)>0))
                u.path=firingPosition(u,hit,v.id,reach);
            else u.path=route(u.pos,slot(hit,{},m),m);
            if(u.path.empty()) continue;
        }
        u.focus=u.target=v.id;
        u.pursuing=true;
        u.post=u.pos;
        u.nextPath=m==Mobility::Air?ticks:ticks+24;
        return;
    }
    u.nextPath=ticks+90;
}

void Battle::updateOrders(Unit& u) {
    if(u.pursuing) {
        const auto* enemy=find(u.focus);
        const auto reach=unitRange(u);
        if(enemy && !allied(u.team,enemy->team) && canSeeUnit(u.team,*enemy) &&
           distanceXZ(u.post,enemy->pos)<=reach+pursuitLimit &&
           distanceXZ(u.post,u.pos)<pursuitLimit && (u.nextPath<=ticks || !u.path.empty() ||
           distanceXZ(u.pos,enemy->pos)<=reach)) return;
        // Break contact at the edge of the leash or immediately on lost sight.
        u.pursuing=false;
        u.target=u.focus=-1;
        u.nextScan=ticks+10;
        u.path=route(u.pos,u.post,mobility(u));
        u.attackMove=true;
        return;
    }
    if(u.busy()) return;
    if(!u.orders.empty()) {
        // Normal commands replace the queue. Preserve the tail while using
        // their ordinary target, technology and route checks for this leg.
        auto tail=std::move(u.orders);
        auto next=tail.front();
        tail.erase(tail.begin());
        if(next.target>=0) attackFor(u.team,{u.id},next.target,false);
        else formation({&u},next.point,next.engage);
        u.orders=std::move(tail);
        return;
    }
    if(!u.patrolling) return;
    std::swap(u.patrolStart,u.patrolEnd);
    const auto m=mobility(u);
    u.path=route(u.pos,slot(u.patrolEnd,{},m),m);
    u.attackMove=true;
    if(u.path.empty()) u.patrolling=false;
}
} // namespace tc
