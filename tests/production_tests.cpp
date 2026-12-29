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
int add(Battle& b,Structure type,int team=0) {
    if(type==Structure::Shipyard) {
        const auto sites=b.berths(team);
        if(!sites.empty() && b.build(type,sites.front(),team)) return b.buildings.back().id;
    } else for(int r=0;r<=10;r++)for(int x=-r;x<=r;x++)for(int z=-r;z<=r;z++) {
        if(std::max(std::abs(x),std::abs(z))!=r) continue;
        if(b.build(type,b.bases[team]+Vec3{x*10.f,0,z*10.f},team)) return b.buildings.back().id;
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
    check(baseline==0,"purchased units require explicit orders");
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
void plantChanges() {
    auto b=yard();
    const int first=b.buildings[3].id;
    const int second=add(b,Structure::Factory);
    run(b,13*tickRate);
    for(auto role:{Role::Tank,Role::Flanker,Role::Harvester,Role::Brawler,Role::Tank,Role::Flanker})
        check(b.produce(role),"prepaid mixed batch");
    const int paid=b.credits[0];
    run(b,2*tickRate);
    auto& a=b.building(first)->queue;
    auto& c=b.building(second)->queue;
    check(a.size()==3 && c.size()==3 && a.front().role==Role::Tank && c.front().role==Role::Flanker,
          "whole backlog splits across commissioned lines");
    const float tank=a.front().progress,flanker=c.front().progress;
    check(tank>0 && flanker>0 && b.togglePower(first) && a.empty() && c.size()==6,
          "power loss moves even active work");
    float furthest=0;
    check(b.pending(Role::Tank,{},{},&furthest)==2 && furthest==tank &&
          c.front().progress==flanker,"both jobs retain progress");
    check(b.togglePower(second) && b.togglePower(first) && a.size()==6 && c.empty() &&
          b.togglePower(second) && a.size()==3 && c.size()==3,"suspend and restore both lines");
    check(b.credits[0]==paid && b.queue[0].size()==6,"no duplicate jobs or payments");
    auto lost=b;
    lost.buildings[3].incoming=lost.buildings[3].maxHp;
    lost.step();
    check(!lost.building(first) && lost.building(second)->queue.size()==6 &&
          lost.pending(Role::Tank)==2 && lost.credits[0]==paid,"battle loss moves orders without refund");
    check(b.saleValue(first)==spec(Structure::Factory).cost/2 && b.sell(first) &&
          b.credits[0]==paid+spec(Structure::Factory).cost/2 &&
          b.building(second)->queue.size()==6,"selling a line transfers paid jobs");
    check(b.cancelOrder(Role::Tank) && b.pending(Role::Tank,{},{},&furthest)==1 &&
          furthest==tank,"cancel newest matching copy after reordering");
    check(b.sell(second) && b.queue[0].empty() && b.credits[0]==3000,
          "selling final line refunds each outstanding order once");
}
void capture() {
    auto b=yard();
    const int original=b.buildings[6].id;
    const int backup=add(b,Structure::Factory,1);
    run(b,14*tickRate);
    auto& engineer=b.units.emplace_back();
    engineer.id=1000;
    engineer.role=Role::Engineer;
    engineer.hp=engineer.maxHp=spec(Role::Engineer).hp;
    engineer.pos=b.building(original)->pos+Vec3{0,0,20};
    check(b.produce(Role::FlameTank,1) && b.produce(Role::Tank) && b.produce(Role::Harvester) &&
          b.repair({engineer.id},original),"capture with paid jobs on both sides");
    run(b,5*tickRate);
    const auto& lost=b.building(backup)->queue;
    const auto& gained=b.building(original)->queue;
    check(lost.size()==1 && lost.front().role==Role::FlameTank && lost.front().progress>.45f &&
          gained.size()==1 && gained.front().role==Role::Harvester && b.pending(Role::FlameTank)==0,
          "captured line takes our backlog while the opponent retains their unfinished work");
}
void harvesterSource() {
    auto b=yard();
    const int factory=b.buildings[3].id;
    const Design truck{3,1,0,0,0,true};
    check(b.togglePower(factory) && !b.produce(Role::Harvester) &&
          !b.produce(Role::Harvester,0,truck,"Skimmer"),"Refinery cannot sell trucks");
    check(b.togglePower(factory) && b.produce(Role::Harvester) &&
          b.produce(Role::Harvester,0,truck,"Skimmer") &&
          b.building(factory)->queue.size()==2,"both stock and saved trucks use the Factory");
}
void aircraftPrices() {
    auto b=yard();
    const int pad=add(b,Structure::Helipad);
    add(b,Structure::Power);
    add(b,Structure::Repair);
    add(b,Structure::Radar);
    run(b,11*tickRate);
    add(b,Structure::Tech);
    run(b,16*tickRate);
    check(b.carrierReady(0)==1,"one free carrier from the repair pad");
    auto purchase=[&](Role role,int cost,int seconds,Design design={}) {
        const auto card=design.platform?spec(design):spec(role);
        const auto name=design.platform?"Flight":"";
        check(card.cost==cost && card.buildTime==seconds,"aircraft price and production time");
        b.credits[0]=cost-1;
        check(!b.produce(role,0,design,name) && b.credits[0]==cost-1,"reject underfunded aircraft");
        b.credits[0]=cost;
        check(b.produce(role,0,design,name) && !b.credits[0],"pay exact aircraft price");
        check(b.saleValue(pad)==spec(Structure::Helipad).cost/2+cost,"helipad sale includes paid aircraft");
        check(b.cancelOrder(role,design,name) && b.credits[0]==cost,"refund exact aircraft price");
    };
    purchase(Role::Helicopter,310,9);
    purchase(Role::Bomber,600,16);
    purchase(Role::Dropship,460,14);
    purchase(Role::Carrier,520,15);
    constexpr int prices[2][3]={{310,400,470},{440,530,600}};
    for(int frame:{0,1}) for(int module:{0,1,2})
        purchase(Role::Helicopter,prices[frame][module],9+4*frame+(module?3:0),{frame,0,module,0,0,false,2});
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
    plantChanges();
    capture();
    harvesterSource();
    aircraftPrices();
    upgrades();
    std::puts("Parallel production, transfers, lab gating and storage passed.");
}
