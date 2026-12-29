#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace tc {
namespace {
constexpr float pursuitLimit=32.f;
float distanceXZ(Vec3 a,Vec3 b) {
    return std::hypot(a.x-b.x,a.z-b.z);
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
        u.nextScan=ticks;
        changed=true;
    }
    return changed;
}

void Battle::pursue(Unit& u,float reach) {
    // Look beyond weapon range only when no explicit job is in progress.
    if(u.busy() || u.patrolling || u.pursuing || !u.orders.empty() ||
       autoplay[u.team] || bomber(u)) return;
    float best=reach+pursuitLimit;
    for(const auto& v:units) {
        if(allied(u.team,v.team) || (mobility(v)==Mobility::Air && !canAttackAir(u))) continue;
        const float distance=distanceXZ(u.pos,v.pos);
        if(distance<=reach || distance>=best || !canSeeUnit(u.team,v)) continue;
        best=distance;
        u.focus=u.target=v.id;
    }
    if(u.focus<0) return;
    u.pursuing=true;
    u.post=u.pos;
    u.nextPath=ticks;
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
    u.path=route(u.pos,u.patrolEnd,mobility(u));
    u.attackMove=true;
    if(u.path.empty()) u.patrolling=false;
}
} // namespace tc
