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
    check(Skirmish{}.victory==VictoryRule::AllBases && preset(4).victory==VictoryRule::AllBases,
          "skirmish defaults to all bases");
    auto invalid=preset(2);
    invalid.victory=VictoryRule(2);
    check(!invalid.valid(),"unknown victory rule rejected");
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

void startingPositions() {
    auto options=preset(4,2);
    options.positions[0]=1;
    check(!options.valid(),"duplicate start");
    options.positions[0]=-1;
    check(!options.valid(),"negative start");
    options.positions[0]=8;
    check(!options.valid(),"out-of-roster start");
    options.positions={3,2,0,1,4,5,6,7};
    options.compact=2;
    check(!options.valid(),"four seats on a duel map");
    options.compact=0;
    std::swap(options.colors[0],options.colors[1]);
    check(options.valid(),"independent position and color");
    Battle b;
    b.reset(Arena::Wind,options);
    for(int p=0;p<options.players;++p) {
        const auto expected=startPoint(b.arena,4,options.positions[p]);
        check(b.color(p)==options.colors[p] && b.allied(0,p)==(p<2) &&
              lengthSq(b.startingPoint(p)-expected)<.01f && lengthSq(b.bases[p]-expected)<.01f,
              "pad choice changed color, alliance or HQ");
    }
    for(int cap:{2,4}) for(int count=2;count<=cap;++count) {
        auto rules=preset(count);
        rules.compact=cap;
        std::swap(rules.positions[0],rules.positions[count-1]);
        const auto map=stockMap(compactArena(cap),cap);
        b.reset(map.arena,rules);
        for(int p=0;p<count;++p) {
            const int pad=rules.startIndex(p);
            check(pad>=0 && map.hasPad(pad) && lengthSq(b.bases[p]-onGround(map.arena,map.starts[pad]))<.01f,
                  "inactive compact pad");
        }
    }
    // Every ordered pair of distinct pads is a legal duel. Only the
    // original diagonal gets the dedicated two-player resource layout.
    for(int cap:{0,2,4}) {
        const int limit=cap?cap:8;
        auto base=preset(2);
        base.compact=cap;
        for(int x=0;x<limit;++x) for(int y=0;y<limit;++y) if(x!=y) {
            auto rules=base;
            std::swap(rules.positions[0],rules.positions[x]);
            std::swap(rules.positions[1],rules.positions[y==0?x:y]);
            check(rules.valid() && rules.startIndex(0)==base.padAt(x) && rules.startIndex(1)==base.padAt(y),
                  "unavailable duel start");
            check(rules.oreLayer()==(!cap && (x>1 || y>1)),"duel ore supply");
            if(x==0 && y==1) continue;
            rules.setPlayers(limit);
            check(rules.valid() && rules.startIndex(0)==base.padAt(x) && rules.startIndex(1)==base.padAt(y),
                  "added armies moved existing starts");
        }
    }
    auto defaults=preset(2);
    defaults.setPlayers(4);
    check(defaults.startIndex(1)==1 && defaults.startIndex(2)==4,"default four-player formation");
    defaults.compact=4;
    std::swap(defaults.positions[0],defaults.positions[6]);
    check(!defaults.valid(),"compact game accepted a missing pad");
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
void destroyBases(Battle& b,int team) {
    for(auto& x:b.buildings) if(x.team==team && x.type<Structure::Turret) x.incoming=x.hp;
}
void allBases() {
    auto b=idle(preset(2));
    b.units.clear();
    const auto home=b.bases[0];
    const auto factory=site(b,0,Structure::Factory).id;
    check(b.togglePower(factory),"switch off survivor");
    for(auto& x:b.buildings) if(!x.team && x.id!=factory) x.incoming=x.hp;
    b.step();
    check(!b.defeated[0] && b.winner<0 && b.bases[0]==b.building(factory)->pos,
          "disabled factory remains a base after HQ destruction");
    check(!b.sell(factory),"cannot sell final qualifying site");
    check(b.build(Structure::HQ,home),"rebuild the headquarters from a surviving base");
    auto construction=b;
    site(construction,0,Structure::Factory).incoming=spec(Structure::Factory).hp;
    construction.step();
    check(!construction.defeated[0] && construction.winner<0,"a paid foundation counts in all-bases mode");
    run(b,23*tickRate);
    check(b.bases[0]==home && b.sell(factory),"new HQ takes over and unlocks sale of the old anchor");

    for(int i=0;i<int(Structure::Count);++i) {
        Building x;
        x.type=Structure(i);
        x.hp=x.progress=1;
        check(victoryTarget(x,VictoryRule::AllBases)==(x.type<=Structure::Jammer),
              "only base-tab buildings qualify");
        x.team=1;
        check(!victoryTarget(x,VictoryRule::AllBases),"captured sites do not qualify");
        x.team=0;
        check(victoryTarget(x,VictoryRule::AllBases)==(x.type<=Structure::Jammer),
              "the original builder can reclaim a site");
    }
    // Doors, posts and defensive structures are not fallback command centers.
    b=idle(preset(4));
    b.units.clear();
    for(auto& x:b.buildings) if(x.team==2 && x.type==Structure::Factory) x.type=Structure::Bunker;
    b.relays[1].owner=2;
    destroyBases(b,2);
    b.step();
    check(b.defeated[2] && b.winner<0 && b.relays[1].owner<0 &&
          std::none_of(b.buildings.begin(),b.buildings.end(),[](auto& x){return x.team==2;}),
          "a bunker and held drill do not prevent elimination in a free-for-all");
    destroyBases(b,1);
    destroyBases(b,3);
    b.step();
    check(b.winner==0,"all-bases free-for-all finishes on the last hostile slot");
}
void knockout() {
    for(auto s:{preset(4,2),preset(4),preset(8,4)}) {
        s.victory=VictoryRule::Headquarters;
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
    b.settings.victory=VictoryRule::Headquarters;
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
    destroyBases(b,0);
    b.step();
    check(b.winner>0 && !b.allied(0,b.winner),"one against three ends with solo loss");
}
void shelteredSurvivors() {
    auto b=idle();
    int lot=0;
    while(lot<citySiteCount && !b.seats(cityTargetBase+lot)) ++lot;
    check(lot<citySiteCount,"civilian shelter available");
    const auto home=onGround(b.arena,titan::coverFor(b.arena)[lot].center);
    b.city[lot].owner=3;
    auto& crew=b.garrisons[cityTargetBase+lot];
    crew={member(b,3,Role::Flanker),member(b,3,Role::Marksman)};
    for(auto& u:crew) { u.role=Role::Rifleman; u.pos=home; u.range=0; }

    auto carrier=member(b,2,Role::Brawler);
    carrier.role=Role::Carrier;
    const auto crash=carrier.pos;
    carrier.pos.y+=15;
    carrier.passengers={member(b,2,Role::Flanker)};
    auto& apc=carrier.passengers.front();
    apc.role=Role::APC;
    apc.passengers={member(b,2,Role::Marksman)};
    apc.passengers.front().role=Role::Rifleman;
    b.units={member(b,0,Role::Brawler),member(b,0,Role::Flanker),member(b,0,Role::Marksman),
             member(b,1,Role::Brawler),carrier};
    check(b.count(2)==3 && b.count(3)==2,"nested airlift and sheltered infantry count once");

    for(auto rule:{VictoryRule::AllBases,VictoryRule::Headquarters}) {
        auto match=b;
        match.settings.victory=rule;
        for(auto& site:match.buildings) if(victoryTarget(site,rule)) site.incoming=site.hp;
        match.step();
        check(match.winner==2,"three airlifted units plus two garrisoned soldiers beat four in the open");
    }
    for(bool directHit:{false,true}) {
        auto match=b;
        match.settings=preset(4);
        destroyBases(match,2);
        destroyBases(match,3);
        if(directHit) {
            match.units.back().incoming=carrier.hp;
            match.city[lot].incoming=match.city[lot].hp;
        }
        match.step();
        check(match.winner<0 && !match.count(2) && !match.count(3) && match.city[lot].owner<0,
              "eliminated crews cannot reappear during evacuation");
        int flight=0,shelter=0;
        for(const auto& e:match.effects) if(e.kind==Fx::Wreck && e.structure==Structure::Count) {
            if(e.team==2) {
                ++flight;
                check(length(e.from-(e.role==Role::Carrier?carrier.pos:crash))<.01f,
                      "passengers fall at the crash, away from their boarding positions");
            }
            if(e.team==3 && e.from==home) ++shelter;
        }
        check(flight==3 && shelter==2,"one wreck per lost crew member, even with simultaneous damage");
    }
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
        destroyBases(b,0);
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
    destroyBases(b,0);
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
    startingPositions();
    automaticDeployment();
    alliances();
    allBases();
    knockout();
    shelteredSurvivors();
    handoff();
    depotSuccession();
    tools();
    std::puts("Eight-player economy, alliances, elimination, repairs, power and sales passed.");
}
