#include "developed.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool ok,const char* why) {
    if (!ok) {
        std::fprintf(stderr,"Skirmish failure: %s\n",why);
        std::exit(EXIT_FAILURE);
    }
}
void run(Battle& b,int n) {
    for(int i=0;i<n;++i) b.step();
}
Battle idle(Skirmish s=preset(4,2)) {
    Battle b;
    developed(b,Arena::Pier,s);
    b.autoplay.fill(false);
    return b;
}
Building& site(Battle& b,int team,Structure type) {
    for(auto& x:b.buildings) if(x.team==team && x.type==type) return x;
    std::abort();
}
Unit member(const Battle& b,int owner,Role role) {
    for(auto& u:b.units) if(u.team==owner && u.role==role) return u;
    std::abort();
}
void rules() {
    check(!preset(1).valid() && !preset(9).valid() && !preset(4,4).valid(),"invalid rosters");
    auto s=preset(8,4);
    s.colors[0]=s.colors[5];
    check(!s.valid(),"unique colors required");
    s.colors[5]=0;
    check(s.valid(),"swapped palette");
    auto b=idle(s);
    check(b.allied(0,3) && !b.allied(2,7) && !b.allied(0,-1) && b.color(-1)==-1 &&
          b.color(5)==0 && b.color(0)==5,"palette independent of alliances");
    for(int t=0;t<8;++t) {
        check((site(b,t,Structure::Factory).yaw>1.f)==(b.bases[t].z<0),"producer faces front");
        check(b.produce(Role::Flanker,t) && b.queue[t].size()==1,"independent orders");
        check(b.credits[t]==1310 && b.capacity[t]==3000,"independent economy");
    }
    check(!b.produce(Role::Flanker,8) && !b.produce(Role::Flanker,-1),"invalid slot");
    run(b,6*tickRate);
    for(int p=0;p<8;++p)check(b.count(p)==8 && b.queue[p].empty(),"eight factories");
}

void automaticDeployment() {
    auto options=preset(8,4);
    for(int t=0;t<options.players;++t) {
        options.tactic[t]=Tactic(t%int(Tactic::Count));
        options.difficulty[t]=Difficulty(t%int(Difficulty::Count));
    }
    Battle b;
    b.reset(Arena::Wind,options);
    b.autoplay[0]=true;
    b.step();
    for(int t=0;t<options.players;++t) {
        check(b.credits[t]<=300 && b.credits[t]>=0,"each commander pays for its own expansion");
        check(b.count(t)==5,"no extra troops on the first AI order");
    }
    run(b,24*tickRate);
    for(int t=0;t<options.players;++t) {
        for(auto type:{Structure::Refinery,Structure::Factory,Structure::Power})
            check(site(b,t,type).progress==1.f,"commissioned AI infrastructure");
        check(std::any_of(b.units.begin(),b.units.end(),[&](const Unit& u) {
            return u.team==t && u.role==Role::Harvester && u.gathering;
        }),"each AI has a working harvester");
    }
}

void alliances() {
    auto b=idle();
    auto mine=member(b,0,Role::Marksman),ally=member(b,1,Role::Brawler),
         foe=member(b,3,Role::Harvester);
    mine.pos={0,0,50};ally.pos={0,0,32};foe.pos={0,0,15};
    foe.gathering=false;
    ally.range=0;
    b.units={mine,ally,foe};
    std::sort(b.units.begin(),b.units.end(),[](auto& a,auto& q){return a.id<q.id;});
    b.attack({mine.id},ally.id);
    check(b.find(mine.id)->focus<0,"no force fire on ally");
    run(b,30);
    check(b.find(mine.id)->target==foe.id && b.find(foe.id)->hp<foe.hp &&
          b.find(ally.id)->hp==ally.hp,"nearest ally skipped");
    b.effects.push_back({Fx::Shell,ally.pos,ally.pos+Vec3{0,.4f,0},0,0,.01f});
    b.step();
    check(b.find(ally.id)->hp==ally.hp,"allied shell splash immunity");
    auto& rig=b.relays[1];
    b.units={mine,ally};
    b.units[0].range=0;
    b.units[0].pos=rig.pos+Vec3{0,0,12};
    b.units[1].pos=rig.pos-Vec3{0,0,12};
    run(b,6*tickRate);
    check(rig.owner==0 && !rig.contested,"allies take rig together");
    b.units.erase(b.units.begin());
    run(b,6*tickRate);
    check(rig.owner==0 && !rig.contested,"ally cannot steal a rig");
    foe.pos=rig.pos+Vec3{0,0,12};
    b.units.push_back(foe);
    b.step();
    check(rig.contested,"third-party contest");
    auto& hq=site(b,1,Structure::HQ);
    b.units={mine};
    b.units[0].role=Role::Engineer;
    check(!b.repair({mine.id},hq.id) && !b.sell(hq.id),"allied HQ protected");
    b.attack({mine.id},hq.id);
    check(b.units[0].focus<0,"allied buildings protected");
}
void knockout() {
    for(auto s:{preset(4,2),preset(4),preset(8,4)}) {
        auto b=idle(s);
        int start=s.alliance[1]==0?s.players/2:1;
        for(int p=start;p<s.players;++p) {
            site(b,p,Structure::HQ).incoming=spec(Structure::HQ).hp;
            b.step();
            if(p<s.players-1) {
                check(b.winner<0 && b.defeated[p] && !b.count(p) && !b.produce(Role::Flanker,p),
                      "elimination does not end a multi-sided match");
            }
        }
        check(b.winner==0,"last alliance wins");
    }
    auto b=idle();
    const auto force=b.count(0);
    const auto factory=site(b,0,Structure::Factory).pos;
    site(b,0,Structure::HQ).incoming=spec(Structure::HQ).hp;
    b.step();
    check(b.winner<0 && b.defeated[0] && b.count(0)==0,"eliminated observer");
    int machines=0,factories=0,headquarters=0;
    for(const auto& e:b.effects) if(e.kind==Fx::Wreck && e.team==0) {
        machines+=e.structure==Structure::Count;
        factories+=e.structure==Structure::Factory;
        headquarters+=e.structure==Structure::HQ;
    }
    check(machines==force && factories==1 && headquarters==1,"one wreck per lost asset");
    check(std::any_of(b.scars.begin(),b.scars.end(),[&](const Scar& s) {
        return s.foundation && length(s.pos-factory)<1;
    }),"defeated factory leaves a foundation");
    for(int i:{2,3}) site(b,i,Structure::HQ).incoming=spec(Structure::HQ).hp;
    b.step();
    check(b.winner==1 && b.allied(0,b.winner),"ally can finish a win");
    auto solo=preset(4);
    solo.alliance={0,1,1,1};
    b=idle(solo);
    site(b,0,Structure::HQ).incoming=spec(Structure::HQ).hp;
    b.step();
    check(b.winner>0 && !b.allied(0,b.winner),"one against three ends with solo loss");
}
void depotSuccession() {
    for(const int replacement:{-1,1,2}) {
        auto b=idle();
        int i=0;
        while(i<citySiteCount && !b.city[i].depot) ++i;
        check(i<citySiteCount,"depot available");
        auto& yard=b.city[i];
        yard.capturing=0;
        yard.progress=.8f;
        if(replacement<0) b.units.clear();
        else {
            auto claimant=member(b,replacement,Role::Brawler);
            claimant.pos=BattleFixture::slot(b,titan::coverFor(b.arena)[i].center+Vec3{26,0,0});
            b.units={claimant};
        }
        site(b,0,Structure::HQ).incoming=spec(Structure::HQ).hp;
        b.step();
        check(yard.capturing==replacement,"depot releases defeated claimant immediately");
        if(replacement<0) check(yard.progress==0,"unattended depot resets");
        if(replacement==1) check(yard.progress>.8f,"present ally retains depot progress");
        if(replacement==2) check(yard.progress>0 && yard.progress<.01f,"opponent starts fresh in same tick");
    }
}
void handoff() {
    auto b=idle();
    auto& rig=b.relays[1];
    rig.capturing=0;
    rig.progress=.8f;
    b.units={member(b,1,Role::Brawler)};
    b.units.front().pos=rig.pos;
    site(b,0,Structure::HQ).incoming=spec(Structure::HQ).hp;
    b.step();
    check(b.defeated[0] && rig.capturing==1 && rig.progress>.8f,"ally holds capture through elimination");
    run(b,tickRate+1);
    check(rig.owner==1,"ally finishes capture");

    auto bot=idle();
    check(bot.togglePower(site(bot,0,Structure::Refinery).id) &&
          bot.togglePower(site(bot,0,Structure::Factory).id),"suspend both producers");
    bot.autoplay[0]=true;
    bot.step();
    check(!site(bot,0,Structure::Refinery).disabled && !site(bot,0,Structure::Factory).disabled &&
          bot.demand[0]==55 && bot.produce(Role::Brawler),"autopilot restores idle producers");
}

void tools() {
    auto b=idle();
    b.units.clear();
    auto& factory=site(b,0,Structure::Factory);
    auto& hq=site(b,0,Structure::HQ);
    const int id=factory.id, other=site(b,1,Structure::Factory).id;
    check(!b.togglePower(hq.id) && !b.sell(hq.id) && !b.toggleRepair(id) &&
          !b.togglePower(other) && !b.sell(other),"command restrictions");
    factory.hp-=300;
    check(b.toggleRepair(id),"toggle repair");
    run(b,60);
    check(factory.hp==factory.maxHp-200 && b.credits[0]==1350 && b.credits[1]==1400,"paid repair rate");
    check(b.toggleRepair(id),"stop repairs");
    run(b,12);
    check(factory.hp==factory.maxHp-200,"no repair after cancellation");
    b.credits[0]=2;
    b.toggleRepair(id);
    run(b,12);
    check(!b.credits[0] && factory.hp==factory.maxHp-196 && factory.repairing,"suspend without debt");
    b.credits[0]=1000;
    run(b,120);
    check(factory.hp==factory.maxHp && !factory.repairing && b.credits[0]==902,"finish and stop billing");
    check(b.produce(Role::Flanker) && b.togglePower(id),"suspend producer");
    run(b,60);
    check(b.demand[0]==25 && !b.buildProgress(0) && !b.produce(Role::Flanker),"unpowered queue frozen");
    check(b.togglePower(id),"restore producer");
    run(b,60);
    check(b.demand[0]==55 && b.buildProgress(0)>.16f,"resumed order");
    const auto p=factory.pos;
    const int funds=b.credits[0];
    factory.hp*=.5f;
    check(!b.passable(p) && b.saleValue(id)==120+90 && b.sell(id),"condition based refund");
    check(b.passable(p) && !b.building(id) && b.queue[0].empty() && b.credits[0]==funds+210 &&
          !b.sell(id) && b.demand[0]==25,"sale clears path, orders and power");
}
}
int main() {
    rules();
    automaticDeployment();
    alliances();
    knockout();
    handoff();
    depotSuccession();
    tools();
    std::puts("Eight-player economy, alliances, elimination, repairs, power and sales passed.");
}
