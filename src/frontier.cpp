#include "battle.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
namespace {
float planar(Vec3 a,Vec3 b) {
    return titan::syncmath::hypot(a.x-b.x,a.z-b.z);
}
bool inService(const Unit& u) {
    return u.onPad || u.leavingPad || u.repairPad>=0 || u.refitPad>=0;
}
}

const char* Battle::deployIssue(int id) const {
    return deployIssueFor(0,id);
}

const char* Battle::deployIssueFor(int team,int id) const {
    const auto* u=find(id);
    if(!u || u->hp<=0 || u->stunned(ticks) || u->team!=team || deploymentType(u->role)==Structure::Count || inService(*u))
        return "Invalid order";
    // Factory cost covers the site, but it still needs a clear footprint.
    return canPlace(deploymentType(u->role),u->pos,u->team,true,id);
}

const char* Battle::deployVehicle(int id) {
    return deployVehicleFor(0,id);
}

const char* Battle::deployVehicleFor(int team,int id) {
    if(const auto* issue=deployIssueFor(team,id)) return issue;
    const auto* crawler=find(id);
    const Vec3 p=crawler->pos;
    const auto type=deploymentType(crawler->role);
    const float health=crawler->hp/crawler->maxHp;
    std::erase_if(units,[id](const Unit& u){return u.id==id;});
    place(type,team,p,true);
    buildings.back().deployedFrom=id;
    buildings.back().hp*=health; // Deployment does not repair battle damage.
    buildGraph();
    refresh();
    updateSight();
    effects.push_back({Fx::Spawn,p,p,team,0,1.3f});
    return nullptr;
}

int Battle::wallAt(Vec3 p) const {
    for(const auto& b:buildings) if(!b.team && b.type==wallFor(settings.doctrine[0]) &&
        b.pos.x==p.x && b.pos.z==p.z && b.hp>0) return b.id;
    return -1;
}

int Battle::extendWallFrom(Vec3 from,Vec3 until) {
    // IDs assigned in a local preview can shift when another seat builds first.
    const int anchor=wallAt(from);
    return anchor<0?-1:extendWall(anchor,until);
}

WallPlan Battle::wallPlan(int anchor,Vec3 until) const {
    WallPlan plan{};
    if(!std::isfinite(until.x) || !std::isfinite(until.z)) {
        plan.issue="Invalid order";
        return plan;
    }
    const auto type=wallFor(settings.doctrine[0]);
    const auto* b=building(anchor);
    const auto end=snapBuild(type,until);
    if(!b || b->team || b->type!=type || b->hp<=0) {
        plan.cells[plan.count++]=end;
        plan.issue=canBuild(type,end);
        plan.blocked[0]=plan.issue!=nullptr;
    } else {
        const auto d=end-b->pos;
        const bool horizontal=std::abs(d.x)>std::abs(d.z);
        const float delta=horizontal?d.x:d.z;
        const Vec3 step=(horizontal?Vec3{1,0,0}:Vec3{0,0,1})*std::copysign(buildCell,delta);
        for(int i=1;i<=int(plan.cells.size()) && i*buildCell<=std::abs(delta);++i) {
            const Vec3 next=b->pos+step*float(i);
            plan.cells[plan.count++]=next;
            if(const auto* issue=canPlace(type,next,0,b->progress>=1,-1)) {
                if(!plan.issue) plan.issue=issue;
                plan.blocked[i-1]=true;
            }
        }
        if(!plan.count) plan.issue="Choose a site";
    }
    plan.cost=plan.count*spec(type).cost;
    if(!plan.issue && credits[0]<plan.cost) plan.issue="Insufficient credits";
    return plan;
}

int Battle::extendWall(int anchor,Vec3 until) {
    // Revalidate all segments before charging or changing navigation. The
    // anchor must be finished to extend beyond the normal construction radius.
    auto plan=wallPlan(anchor,until);
    if(plan.issue) return -1;
    credits[0]-=plan.cost;
    for(int i=0;i<plan.count;++i) place(wallFor(settings.doctrine[0]),0,plan.cells[i],false);
    buildGraph();
    return buildings.back().id;
}

const char* Battle::layMines(const std::vector<int>& ids) {
    if(winner>=0 || defeated[0]) return "Game over";
    const char* issue="Invalid order";
    bool placed=false;
    for(auto& u:units) {
        if(u.team || u.stunned(ticks) || u.role!=Role::Minelayer || u.hp<=0 || inService(u) ||
           std::find(ids.begin(),ids.end(),u.id)==ids.end()) continue;
        if(ticks<u.ready[0]) { issue="Reloading"; continue; }
        if(!passable(u.pos) || std::any_of(mines.begin(),mines.end(),[&](const Mine& m){
            return allied(m.team,u.team) && planar(m.pos,u.pos)<8.f;
        })) {issue="Site blocked"; continue;}
        mines.push_back({u.pos,u.team,u.id,ticks+2*tickRate,firepower(u)});
        u.ready[0]=ticks+mineReload;
        placed=true;
    }
    return placed?nullptr:issue;
}

void Battle::updateMines() {
    // Interleaved 10 Hz pressure checks suffice even at maximum road speed.
    // The field persists independently of its owner until triggered or defeated.
    std::erase_if(mines,[&](const Mine& m) {
        if(defeated[m.team]) return true;
        if(ticks<m.armedAt || (ticks-m.armedAt)%6) return false;
        const auto exposed=[&](const Unit& u,float radius) {
            return u.hp>0 && !allied(m.team,u.team) && !u.onPad &&
                isLand(mobility(u)) && planar(u.pos,m.pos)<=radius &&
                clearFire(m.pos+Vec3{0,1,0},centerOfUnit(u),-1,u.id);
        };
        if(std::none_of(units.begin(),units.end(),[&](const Unit& u){
            return exposed(u,unitSize(u)+2.f);
        })) return false;
        for(const auto& u:units) if(exposed(u,13.f)) {
            const float edge=std::max(0.f,planar(u.pos,m.pos)-6.f);
            dealDamage(m.source,m.team,u.id,900.f*m.power*(1.f-edge/7.f));
        }
        effects.push_back({Fx::Explosion,m.pos,m.pos,m.team,0,2.4f,Role::Minelayer});
        return true;
    });
}
} // namespace tc
