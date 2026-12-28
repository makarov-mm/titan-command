#include "developed.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool pass,const char* note) {
    if(!pass) { std::fprintf(stderr,"Production failure: %s\n",note);std::exit(1); }
}
void run(Battle& b,int n) {while(n-->0) b.step();}
Battle yard() {
    Battle b;
    developed(b,Arena::Pier);
    b.autoplay={};
    b.units.clear();
    b.credits[0]=3000;
    return b;
}
int add(Battle& b,Structure type) {
    if(type==Structure::Shipyard) {
        const auto sites=b.berths();
        if(!sites.empty() && b.build(type,sites.front())) return b.buildings.back().id;
    } else for(int r=0;r<=10;r++)for(int x=-r;x<=r;x++)for(int z=-r;z<=r;z++) {
        if(std::max(std::abs(x),std::abs(z))!=r) continue;
        if(b.build(type,b.bases[0]+Vec3{x*10.f,0,z*10.f})) return b.buildings.back().id;
    }
    std::fprintf(stderr,"Cannot place %s\n",spec(type).name);
    std::exit(1);
}
void blockedGate() {
    auto b=yard();
    auto& factory=b.buildings[3];
    check(factory.type==Structure::Factory && b.produce(Role::Tank),"order at gate");
    factory.queue.front().progress=1;
    const auto balance=b.credits[0];
    const auto exit=factory.pos+Vec3{0,0,factory.yaw>1.57f?21.f:-21.f};
    for(int z=-2;z<=2;++z) for(int x=-2;x<=2;++x) {
        Unit u;
        u.id=1000+int(b.units.size());
        u.pos=exit+Vec3{x*9.f,0,z*9.f};
        u.hp=u.maxHp=100;
        b.units.push_back(u);
    }
    b.step();
    check(b.pending(Role::Tank)==1 && b.credits[0]==balance,"crowded gate retains paid order");
    b.units.clear();
    b.step();
    check(!b.pending(Role::Tank) && b.units.size()==1 && b.credits[0]==balance,"launch once gate clears");
}
void parallel(Role role) {
    auto b=yard();
    const auto plant=producer(role);
    int first=-1;
    for(const auto& site:b.buildings) if(!site.team && site.type==plant) first=site.id;
    if(first<0) {
        first=add(b,plant);
        run(b,int(spec(plant).buildTime*tickRate));
    }
    int second=add(b,plant);
    run(b,int(spec(plant).buildTime*tickRate));
    const int baseline=b.count(0);
    check(baseline==(role==Role::Harvester?1:0),"only a refinery grants a vehicle");
    check(b.produce(role) && b.produce(role),"pair accepted");
    run(b,tickRate);
    auto a=b.building(first),c=b.building(second);
    check(a && c && a->queue.size()==1 && c->queue.size()==1 &&
          a->queue.front().progress>0 && a->queue.front().progress==c->queue.front().progress,
          "both lines progress on the same tick");
    run(b,int(spec(role).buildTime*tickRate)-tickRate+2);
    std::printf("%s units %d pending %d / energy %d %d / progress %.3f\n",spec(role).name,b.count(0),b.pending(role),b.power[0],b.demand[0],b.buildProgress(0));
    check(b.pending(role)==0 && b.count(0)==baseline+2,"both producers deploy simultaneously");
}
void reroute() {
    auto b=yard();
    const int first=add(b,Structure::Barracks);
    run(b,7*tickRate);
    const int second=add(b,Structure::Barracks);
    run(b,6*tickRate);
    check(b.produce(Role::Engineer) && b.produce(Role::Rifleman),"early batch");
    run(b,tickRate+2);
    check(b.building(first)->queue.front().role==Role::Engineer &&
          b.building(second)->queue.size()==1 && b.building(second)->queue.front().role==Role::Rifleman,
          "new line takes waiting order without resetting the first");
    check(b.cancelOrder(Role::Rifleman) && !b.cancelOrder(Role::Rifleman),"single refund for reassigned order");
}
void upgrades() {
    auto b=yard();
    check(footprint(Structure::Tech)==3 && !b.produce(Role::Bastion),"advanced tank locked");
    add(b,Structure::Radar);run(b,8*tickRate);
    const int tech=add(b,Structure::Tech);
    check(!b.produce(Role::Bastion),"unfinished lab");
    run(b,16*tickRate+1);
    check(b.produce(Role::Bastion),"finished lab");
    run(b,tickRate);
    const float progress=b.buildProgress(0);
    check(b.togglePower(tech) && !b.produce(Role::Bastion),"lab offline");
    run(b,tickRate);
    check(progress==b.buildProgress(0),"suspended job");
    check(b.togglePower(tech),"restore lab");
    run(b,tickRate);
    check(b.buildProgress(0)>progress,"job resumes");
    const int silo=add(b,Structure::Silo);
    run(b,5*tickRate);
    b.credits[0]=2750;
    check(b.siloFill(*b.building(silo))==.5f,"silo half full");
    b.credits[0]=6000;
    check(b.siloFill(*b.building(silo))==1.f,"silo display bounded");
    b.credits[0]=0;
    check(!b.togglePower(silo) && !b.siloFill(*b.building(silo)),"empty passive storage");
}
}
int main() {
    blockedGate();
    for(auto r:{Role::Rifleman,Role::APC,Role::Dropship,Role::LandingCraft,Role::Submarine,Role::Harvester})
        parallel(r);
    reroute();
    upgrades();
    std::puts("Parallel production, transfers, lab gating and storage passed.");
}
