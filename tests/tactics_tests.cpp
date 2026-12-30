#include "client.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool ok,const char* why) {
    if(ok) return;
    std::fprintf(stderr,"Tactics: %s\n",why);
    std::exit(EXIT_FAILURE);
}
Unit make(Role role,int id,Vec3 p) {
    Unit u;
    const auto& bp=spec(role);
    u.id=id;
    u.role=role;
    u.design=bp.design;
    u.kit=bp.kit;
    u.speed=bp.speed;
    u.range=bp.range;
    u.hp=u.maxHp=bp.hp;
    u.pos=onGround(Arena::Pier,p);
    return u;
}
Vec3 openLane(const Battle& b) {
    for(float x=-250;x<200;x+=10) for(float z=-310;z<300;z+=20) {
        const Vec3 p{x,0,z};
        if(b.traversable(p+Vec3{0,0,20},p-Vec3{0,0,50}) &&
           b.traversable(p-Vec3{15,0,18},p+Vec3{15,0,-18})) return p;
    }
    check(false,"open lane");
    return {};
}
void ticks(Battle& b,int n) {while(n-->0) b.step();}

void routes(Client& c,Vec3 p) {
    auto& b=c.battle;
    const auto a=p+Vec3{0,0,10},z=p-Vec3{0,0,25};
    b.units={make(Role::Tank,501,p)};
    b.updateSight();
    c.selected={501};
    c.camera.center(p);
    auto point=[&](Vec3 target,bool shift,bool ctrl=false) {
        c.pointer(c.camera.screen(onGround(Arena::Pier,target)));
        c.press(1,shift,ctrl);
        c.release(1,shift);
    };
    point(a,false);
    point(z,true);
    point(p,true,true);
    const auto* u=b.find(501);
    check(u && !u->path.empty() && u->orders.size()==2 && u->orders[0].engage &&
          !u->orders[1].engage,"Shift appends distinct attack and move orders");
    bool first=false,second=false;
    for(int i=0;i<10*tickRate;++i) {
        b.step();
        const auto* v=b.find(501);
        if(v->pos.z>a.z-1) first=true;
        if(first && v->pos.z<z.z+1) second=true;
    }
    check(second && b.find(501)->orders.empty() && std::abs(b.find(501)->pos.z-p.z)<1,
          "three legs run in order without navigation smoothing skipping a waypoint");
    c.pointer(c.camera.screen(onGround(Arena::Pier,z)));
    c.key('P',false,false);
    check(b.find(501)->patrolling && b.find(501)->attackMove,"patrol from client");
    bool returned=false;
    for(int i=0;i<8*tickRate;++i) {
        b.step();
        const auto* v=b.find(501);
        if(v->velocity.z>0 && v->pos.z>z.z+10) returned=true;
    }
    check(returned && b.find(501)->patrolling,"patrol turns around and keeps moving");
    c.key('B',false,false);
    check(!b.find(501)->patrolling && b.find(501)->path.empty(),"stop ends patrol");
    b.move({501},a);
    for(unsigned i=0;i<fieldOrderLimit+3;++i) b.move({501},p,true,Formation::Box,March::Queue);
    check(b.find(501)->orders.size()==fieldOrderLimit,"bounded order queue");
    b.move({501},z);
    check(b.find(501)->orders.empty(),"replacement order clears future legs");
    b.stop({501});
}

void orders(Client& c,Vec3 p) {
    auto& b=c.battle;
    b.units={make(Role::Rifleman,501,p+Vec3{0,0,10}),make(Role::Engineer,502,p-Vec3{0,0,40})};
    b.units[1].team=1;
    b.updateSight();
    c.selected={501};
    check(!b.move({501},p) && b.attack({501},502,true),"queue a visible attack");
    check(b.find(501)->focus<0 && b.find(501)->orders.size()==1,"pending focus does not interrupt movement");
    ticks(b,2*tickRate);
    check(b.find(501)->focus==502 && b.find(501)->orders.empty(),"queued focus takes effect");
    c.key('K',false,false);
    check(b.find(501)->stance==Stance::Aggressive,"cycle to pursue");
    c.key('K',false,false);
    check(b.find(501)->stance==Stance::Hold && b.find(501)->path.empty(),"hold cancels march");
    b.units[0].pos=onGround(Arena::Pier,p);
    check(!b.attack({501},502),"hold does not chase a distant target");
    ticks(b,30);
    check(b.find(501)->path.empty(),"hold remains stationary");
    c.key('K',false,false);
    check(b.find(501)->stance==Stance::Defensive && b.attack({501},502),"defensive follows explicit focus");
    b.stop({501});
    c.key('K',false,false);
    ticks(b,2);
    check(b.find(501)->pursuing && b.find(501)->focus==502,"aggressive pursuit beyond firing range");
    b.units[1].pos=onGround(Arena::Pier,p+Vec3{120,0,0});
    b.step();
    check(!b.find(501)->pursuing && b.find(501)->focus<0,"pursuit leash releases distant contact");
    b.stop({501});
    b.units[1].pos=onGround(Arena::Pier,p-Vec3{0,0,40});
    b.units[0].pos=onGround(Arena::Pier,p);
    b.units[0].nextPath=b.ticks+90;
    b.units[0].nextScan=b.ticks;
    b.updateSight();
    ticks(b,20);
    check(!b.find(501)->pursuing && b.find(501)->nextPath>b.ticks,"failed pursuit respects path cooldown");
}

void aid(Battle& b,Vec3 p) {
    b.units={make(Role::RepairTruck,501,p),make(Role::Tank,502,p+Vec3{0,0,11}),
             make(Role::Rifleman,503,p-Vec3{0,0,11})};
    b.units[1].hp=400;
    b.units[2].hp=180;
    ticks(b,30);
    check(b.find(501)->triage && b.find(502)->hp>400 && b.find(503)->hp==180,
          "idle truck services a nearby vehicle without a move order");
    b.units[1].pos=onGround(Arena::Pier,p-Vec3{0,0,32});
    ticks(b,30);
    check(b.find(501)->repairId<0 && b.find(501)->path.empty(),"automatic service never chases");
    check(b.repair({501},502),"explicit service order");
    ticks(b,30);
    check(!b.find(501)->triage && !b.find(501)->path.empty(),"explicit job can pursue a moving tank");
}

void squadLayouts(Client& c,Vec3 p) {
    auto& b=c.battle;
    b.units.clear();
    c.selected.clear();
    for(int i=0;i<5;++i) {
        c.selected.push_back(600+i);
        b.units.push_back(make(Role::Helicopter,600+i,p+Vec3{0,0,30}));
    }
    const auto span=[&]() {
        float minX=1000,maxX=-1000,minZ=1000,maxZ=-1000;
        for(const auto& u:b.units) {
            check(!u.path.empty(),"formation slot assigned");
            const auto v=u.path.back();
            minX=std::min(minX,v.x);maxX=std::max(maxX,v.x);
            minZ=std::min(minZ,v.z);maxZ=std::max(maxZ,v.z);
        }
        return Vec2{maxX-minX,maxZ-minZ};
    };
    for(auto shape:{Formation::Line,Formation::Column,Formation::Wedge,Formation::Box}) {
        c.key('L',false,false);
        check(c.formationMode==shape && !b.move(c.selected,p,false,shape),"formation cycle");
        const auto d=span();
        if(shape==Formation::Line) check(d.x>40 && d.y<1,"line perpendicular to travel");
        if(shape==Formation::Column) check(d.y>40 && d.x<1,"column along travel");
        if(shape==Formation::Wedge) check(d.x>40 && d.y>20,"wedge flanks");
        if(shape==Formation::Box) check(d.x>20 && d.y>10 && d.x<35,"compact box");
    }
}
}
int main() {
    Client c;
    c.audio.mute(true);
    c.camera.width=1920;
    c.camera.height=1080;
    c.reset(Arena::Pier);
    c.staging=false;
    c.battle.autoplay.fill(false);
    const auto p=openLane(c.battle);
    routes(c,p);
    orders(c,p);
    aid(c.battle,p);
    squadLayouts(c,p);
    // When a guest's queued attack starts, simulation is in host order.
    auto& b=c.battle;
    b.units={make(Role::Tank,501,p),make(Role::Tank,502,p+Vec3{10,0,0})};
    b.units[1].team=1;
    b.units[1].orders.push_back({p,501,true});
    b.updateSight();
    check(!b.attack({502},501),"host ordered a guest unit");
    b.step();
    check(b.find(502) && b.find(502)->focus==501,"guest queued attack lost");
    // The original patrol point is now under a building. The returning
    // vehicle should use nearby open ground without losing the order.
    const auto blocked=b.buildings.front().pos;
    b.units={make(Role::Tank,501,blocked+Vec3{30,0,0})};
    b.units[0].patrolling=true;
    b.units[0].patrolStart=blocked;
    b.units[0].patrolEnd=b.units[0].pos;
    b.step();
    const auto& patrol=b.units[0];
    check(patrol.patrolling && !patrol.path.empty() && b.passable(patrol.path.back()) &&
          length(patrol.path.back()-blocked)<30,"patrol finds an open point around a blocked endpoint");
    std::puts("Tactical order checks passed.");
}
