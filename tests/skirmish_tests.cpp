#include "developed.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>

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
    std::fprintf(stderr,"Missing building %d for team %d at %.1f s on map %d\n",int(type),team,b.time,int(b.arena));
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
    invalid.victory=VictoryRule::Headquarters;
    check(!invalid.valid(),"skirmishes cannot opt into scripted HQ victory");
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
        check(b.credits[t]==1400-spec(Role::Flanker).cost && b.capacity[t]==3000,"independent economy");
    }
    check(!b.produce(Role::Flanker,8) && !b.produce(Role::Flanker,-1),"invalid slot");
    run(b,6*tickRate);
    for(int p=0;p<8;++p)check(b.count(p)==8 && b.queue[p].empty(),"eight factories");
}

void industrialApproaches() {
    constexpr auto arena=Arena::Industrial;
    auto map=stockMap(arena);
    Battle b;
    b.reset(arena,preset(2));
    float distances[2][drillCount]{};
    for(int pad=0;pad<2;++pad) {
        // Start between the two tanks. Approach the capture ring, not
        // the solid mast. The canal makes straight-line distances misleading.
        const float dz=pad?-1.f:1.f;
        const auto start=b.bases[pad]-Vec3{0,0,37*dz};
        for(int i=0;i<drillCount;++i) {
            const auto target=b.relays[i].pos+Vec3{0,0,13*dz};
            distances[pad][i]=BattleFixture::routeLength(b,start,target);
            check(distances[pad][i]>0,"reachable Industrial capture ring");
        }
        check(distances[pad][pad]<360 && distances[pad][1-pad]>600,
              "each bank has its own nearby drill");
    }
    for(int i=2;i<drillCount;++i)
        check(std::abs(distances[0][i]-distances[1][i])<35,"comparable inland approaches");
    // A receiving bay always faces +Z, even on the northern bank.
    auto haul=[&](int pad) {
        const auto bay=b.bases[pad]+Vec3{40,0,13};
        return length(map.ore[0][4+pad]-bay);
    };
    check(std::abs(haul(0)-haul(1))<25 && map.ore[0][5].x==b.bases[1].x+40,
          "comparable rear hauls and northern seam aligned with the bay");

    // A local map based on the previous stock layer must remain loadable.
    map.drills[1]={-62,0,-246};
    map.drills[3]={205,0,258};
    map.drills[4]={444,0,20};
    map.ore[0][5]={-290,0,-560};
    check(map.valid(),"legacy Industrial coordinates");
    b.reset(arena,preset(2),&map);
    check(b.relays[1].pos.x==-62 && b.relays[3].pos.z==258,"retain authored drill positions");
}

void duelHauls() {
    for(auto arena:{Arena::Pier,Arena::Breadbasket,Arena::Archipelago}) {
        const auto map=stockMap(arena);
        const auto shore=titan::coasts[int(arena)].side;
        const auto bay=map.starts[4]+Vec3{-40*shore,0,13};
        check(map.ore[0][5].x==bay.x && length(map.ore[0][5]-bay)<90,
              "north rear seam within one short haul of the refinery");
    }
}

void compactOpenings() {
    for(int capacity:{2,4}) {
        auto rules=preset(2);
        rules.compact=capacity;
        rules.difficulty.fill(Difficulty::Hard);
        Battle b;
        b.reset(compactArena(capacity),rules);
        if(capacity==2) {
            float approach[2]{};
            for(int p=0;p<2;++p) {
                const float dz=p?-1.f:1.f;
                const auto from=b.bases[p]-Vec3{0,0,37*dz};
                const auto target=b.relays[2].pos+Vec3{0,0,13*dz};
                approach[p]=BattleFixture::routeLength(b,from,target);
            }
            check(approach[0]>0 && approach[1]>0 && std::abs(approach[0]-approach[1])<10,
                  "comparable land routes to the middle of Knife Pass");
        }
        b.autoplay[0]=b.autoplay[1]=true;
        run(b,30*tickRate);
        for(int p=0;p<2;++p) {
            check(b.stats[p].income>0,"both compact duel starts deliver ore");
            check(site(b,p,Structure::Refinery).progress==1.f,"compact refinery open");
        }
        if(capacity==4) {
            run(b,60*tickRate);
            for(int p=0;p<2;++p)
                check(site(b,p,Structure::Shipyard).progress==1.f,"both Fern Basin starts reach the shore");
        }
    }

    auto map=stockMap(Arena::Jungle,4);
    auto teams=preset(4,2);
    teams.compact=4;
    for(int p:{0,2})
        check(map.starts[teams.startIndex(p)].x>0 && map.starts[teams.startIndex(p+1)].x<0,
              "each Fern Basin team keeps a coastal and an inland yard");

    // Reconstruct the old marker order and seam positions in a local chart.
    std::swap(map.starts[4],map.starts[5]);
    std::swap(map.ore[0][1],map.ore[0][3]);
    std::swap(map.ore[0][5],map.ore[0][7]);
    map.ore[0][0]={100,0,330};
    map.ore[0][2]={-230,0,270};
    map.ore[0][3]={180,0,-300};
    check(map.valid(),"legacy Fern Basin coordinates");
    map.starts[4]={-390,0,-310};
    check(!map.valid(),"custom Fern Basin yard must still fit");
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
    for(auto& x:b.buildings) if(x.team==team) x.incoming=x.hp;
}
void reportHistory() {
    Battle b;
    auto rules=preset(8,2);
    std::swap(rules.colors[0],rules.colors[7]);
    b.reset(Arena::Blossom,rules);
    b.autoplay.fill(false);
    check(b.history.size()==1 && !b.history.front().tick && b.history.front().byColor[7].units==5 &&
          b.history.front().byColor[7].credits==1400,"record opening armies before orders");
    b.relays[0].owner=0;
    run(b,reportInterval);
    const auto& row=b.history.back().byColor[7];
    check(b.history.size()==2 && b.history.back().tick==reportInterval && row.totals.income==25 &&
          !row.totals.harvested && row.credits==1425,"separate drill income from harvest deliveries");
    for(int p=2;p<8;++p) destroyBases(b,p);
    b.step();
    check(b.winner==0 && b.history.size()==3 && b.history.back().tick==b.ticks &&
          b.history.back().byColor[0].totals.lost==b.stats[7].lost,"record the last partial interval");
    b.step();
    check(b.history.size()==3,"freeze completed report");
    b.reset(Arena::Pier,preset(2));
    b.autoplay.fill(false);
    check(b.history.size()==1 && !b.history.front().byColor[0].totals.income,"clear report on restart");
    for(int i=1;i<=reportLimit;++i) {
        b.ticks=i*reportInterval-1;
        b.step();
    }
    check(b.sampleInterval==2*reportInterval && b.history.size()==reportLimit/2+1 &&
          b.history.front().tick==0 && b.history[1].tick==2*reportInterval &&
          b.history.back().tick==b.ticks,"bounded history retains the full time span");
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
    const auto credits=b.credits[0];
    for(int i=0;i<int(Structure::Count);++i) {
        const auto type=Structure(i);
        if(type==Structure::FieldBunker) continue;
        const auto* issue=b.canBuild(type,home);
        check(issue && std::string_view(issue)=="Requires headquarters","construction needs a live HQ");
    }
    check(!b.build(Structure::HQ,home) && b.credits[0]==credits,"cannot buy back the last HQ");

    check(b.togglePower(factory) && b.produce(Role::Crawler),"a surviving factory can still make a crawler");
    run(b,82*tickRate);
    check(b.units.size()==1 && b.units.front().role==Role::Crawler,"crawler completed on backup power");
    const int crawler=b.units.front().id;
    b.units.front().pos=home;
    b.updateSight();
    check(!b.deployHQ(crawler) && !b.techIssue(Structure::Power),"crawler restores construction");
    check(b.bases[0]==home && b.sell(factory),"new HQ takes over and unlocks sale of the old anchor");

    for(int i=0;i<int(Structure::Count);++i) {
        Building x;
        x.type=Structure(i);
        x.hp=x.progress=1;
        check(victoryTarget(x,VictoryRule::AllBases),"every building counts");
        x.team=1;
        x.progress=.4f;
        check(victoryTarget(x,VictoryRule::AllBases),"captured and unfinished buildings count");
        x.hp=0;
        check(!victoryTarget(x,VictoryRule::AllBases),"destroyed buildings do not count");
    }
    b=idle(preset(4));
    b.units.clear();
    for(auto& x:b.buildings) if(x.team==2 && x.type==Structure::Factory) x.type=Structure::Bunker;
    b.relays[1].owner=2;
    for(auto& x:b.buildings) if(x.team==2 && x.type!=Structure::Bunker) x.incoming=x.hp;
    b.step();
    check(!b.defeated[2] && b.winner<0,"a bunker alone keeps its owner in play");
    destroyBases(b,2);
    b.step();
    check(b.defeated[2] && b.winner<0 && b.relays[1].owner<0 &&
          std::none_of(b.buildings.begin(),b.buildings.end(),[](auto& x){return x.team==2;}),
          "a held drill does not prevent elimination in a free-for-all");
    destroyBases(b,1);
    destroyBases(b,3);
    b.step();
    check(b.winner==0,"all-bases free-for-all finishes on the last hostile slot");
}
void strandedShipyard() {
    auto b=idle(preset(2));
    b.units.clear();
    const auto shore=b.berths(1);
    check(!shore.empty() && b.build(Structure::Shipyard,shore.front(),1),"construct a coastal yard");
    run(b,13*tickRate);
    check(b.produce(Role::Gunboat,1),"commission a patrol boat before losing the HQ");
    run(b,20*tickRate);
    check(b.queue[1].empty() && std::any_of(b.units.begin(),b.units.end(),[](const Unit& u) {
        return u.team==1 && u.role==Role::Gunboat;
    }),"patrol boat at sea");
    for(auto& site:b.buildings) if(site.team==1 && site.type!=Structure::Shipyard &&
                                  site.type!=Structure::Power) site.incoming=site.hp;
    b.step();
    std::erase_if(b.units,[](const Unit& u){return u.role==Role::Harvester;});
    for(const auto level:{Difficulty::Hard,Difficulty::VeryHard}) {
        auto match=b;
        match.ticks=120*tickRate-1;
        match.credits[1]=700;
        match.settings.difficulty[1]=level;
        match.autoplay[1]=true;
        match.step();
        check(match.queue[1].size()==1 && match.queue[1].front()==Role::Submarine &&
              match.credits[1]==700-spec(Role::Submarine).cost,"stranded shipyard pays for a submarine");
    }
}
void constructionControl() {
    for(const auto level:{Difficulty::Easy,Difficulty::Normal,Difficulty::Hard,Difficulty::VeryHard}) {
        auto b=idle(preset(2));
        b.units.clear();
        b.settings.difficulty[1]=level;
        for(auto& x:b.buildings) if(x.team==1 && x.type!=Structure::Factory) x.incoming=x.hp;
        b.step();
        const int restart=spec(Structure::Refinery).cost;
        b.credits[1]=spec(Role::Crawler).cost+restart;
        b.autoplay[1]=true;
        run(b,10*tickRate);
        check(!b.defeated[1] && std::count_if(b.buildings.begin(),b.buildings.end(),
              [](const Building& x){return x.team==1;})==1,"AI cannot rebuild directly from a surviving factory");
        check(b.queue[1].size()==1 && b.queue[1].front()==Role::Crawler && b.credits[1]==restart,
              "AI pays for exactly one recovery crawler");
        int crawler=-1;
        Vec3 start{};
        for(int i=0;i<120*tickRate && b.techIssue(Structure::Power,1);++i) {
            b.step();
            for(auto& u:b.units) if(u.team==1 && u.role==Role::Crawler) {
                if(crawler<0) {
                    crawler=u.id;
                    start=u.pos;
                    check(b.deployHQ(crawler),"local player cannot deploy another commander's crawler");
                    u.hp*=.75f;
                }
                check(u.id==crawler,"no duplicate recovery vehicles");
            }
        }
        check(crawler>=0 && !b.find(crawler) && !b.techIssue(Structure::Power,1),"AI deploys its own HQ");
        const auto& hq=site(b,1,Structure::HQ);
        check(hq.deployedFrom==crawler && hq.builder==1 && hq.progress==1 && hq.hp==.75f*hq.maxHp &&
              length(hq.pos-start)>buildCell,"crawler moves clear of the factory and carries its damage into the HQ");
        check(std::any_of(b.buildings.begin(),b.buildings.end(),[](const Building& x){
            return x.team==1 && x.type==Structure::Refinery;
        }),"AI can pay for a new refinery after restoring the HQ");
    }

    auto b=idle(preset(4,2));
    b.units.resize(1);
    const int engineer=b.units.front().id;
    b.units.front().role=Role::Engineer;
    b.units.front().range=0;
    b.units.front().pos=b.bases[2]+Vec3{0,0,20};
    b.updateSight();
    const auto lot=site(b,0,Structure::Refinery);
    check(b.sell(lot.id) && b.build(Structure::HQ,lot.pos),"start a second HQ before the first falls");
    const int pending=b.buildings.back().id;
    const auto first=site(b,0,Structure::Factory).pos;
    check(b.sell(site(b,0,Structure::Factory).id),"clear a plot for the wall");
    const auto end=first+Vec3{0,0,10};
    const int wall=b.extendWall(-1,first);
    check(wall>=0 && !b.wallPlan(wall,end).issue,"valid wall extension while the first HQ stands");
    run(b,tickRate);
    site(b,0,Structure::HQ).incoming=spec(Structure::HQ).hp;
    b.step();
    const float stopped=b.building(pending)->progress;
    const auto funds=b.credits[0];
    check(stopped>0 && b.techIssue(Structure::Power) && b.extendWall(wall,end)<0 && b.credits[0]==funds,
          "neither an allied nor an unfinished HQ authorizes construction or wall extensions");
    auto isolated=b;
    for(auto& x:isolated.buildings) if(!x.team && x.id!=pending) x.incoming=x.hp;
    run(isolated,tickRate);
    check(!isolated.defeated[0] && isolated.winner<0 && isolated.building(pending)->progress==stopped,
          "a paid foundation counts in all-bases mode but cannot complete itself");

    check(b.repair({engineer},site(b,2,Structure::HQ).id),"send an engineer to take a replacement HQ");
    run(b,5*tickRate-1);
    check(b.building(pending)->progress==stopped,"building waits until the takeover is complete");
    run(b,2);
    check(b.building(pending)->progress>stopped && !b.techIssue(Structure::Power) &&
          b.techIssue(Structure::Power,2),"captured HQ transfers construction rights and resumes work");
}
void recoveryOrders() {
    auto b=idle(preset(2));
    b.units.clear();
    b.settings.difficulty[1]=Difficulty::VeryHard;
    b.settings.tactic[1]=Tactic::Rush;
    for(auto& x:b.buildings) if(x.team==1 && x.type!=Structure::Factory) x.incoming=x.hp;
    b.step();
    b.credits[1]=spec(Role::Crawler).cost-25;
    b.relays.front().owner=1;
    b.autoplay[1]=true;
    run(b,2*tickRate);
    check(b.queue[1].empty(),"save drill income rather than buying a cheaper combat vehicle");
    run(b,5*tickRate);
    check(b.queue[1].size()==1 && b.queue[1].front()==Role::Crawler,"drill income funds recovery");

    b=idle(preset(2));
    b.units.clear();
    b.settings.difficulty[1]=Difficulty::VeryHard;
    b.credits[1]=3000;
    check(b.produce(Role::Tank,1),"start an earlier vehicle order");
    run(b,tickRate);
    check(b.produce(Role::Crawler,1),"queue a crawler before the attack");
    const auto balance=b.credits[1];
    site(b,1,Structure::HQ).incoming=spec(Structure::HQ).hp;
    b.step();
    b.autoplay[1]=true;
    run(b,tickRate);
    const auto& jobs=site(b,1,Structure::Factory).queue;
    check(jobs.size()>=2 && jobs[0].role==Role::Crawler && jobs[1].role==Role::Tank &&
          jobs[1].progress>0 && b.credits[1]>balance-spec(Role::Crawler).cost,
          "reuse a prepaid crawler without discarding the previous job's progress");
    b.autoplay[1]=false;
    run(b,29*tickRate);
    const int id=member(b,1,Role::Crawler).id;
    auto ambushed=b;
    ambushed.credits[1]=spec(Role::Crawler).cost;
    for(auto& u:ambushed.units) if(u.id==id) u.incoming=u.hp;
    ambushed.step();
    ambushed.autoplay[1]=true;
    run(ambushed,tickRate);
    check(!ambushed.find(id) && ambushed.credits[1]==0 &&
          std::count(ambushed.queue[1].begin(),ambushed.queue[1].end(),Role::Crawler)==1,
          "loss in transit requires another paid order");
    site(b,1,Structure::Factory).incoming=spec(Structure::Factory).hp;
    b.step();
    b.autoplay[1]=true;
    run(b,25*tickRate);
    check(!b.find(id) && !b.techIssue(Structure::Power,1) && site(b,1,Structure::HQ).deployedFrom==id,
          "a crawler in the field can recover even after its factory falls");
}
void knockout() {
    for(auto s:{preset(4,2),preset(4),preset(8,4)}) {
        auto b=idle(s);
        int start=s.alliance[1]==0?s.players/2:1;
        for(int p=start;p<s.players;++p) {
            destroyBases(b,p);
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
    const int repairs=b.stats[0].spent;
    check(repairs==150,"only paid repairs enter the report");
    check(b.produce(Role::Flanker) && b.stats[0].spent==repairs+spec(Role::Flanker).cost &&
          b.cancel(id) && b.stats[0].spent==repairs,"order and refund are counted exactly once");
    check(b.produce(Role::Flanker) && b.togglePower(id),"suspend producer");
    run(b,60);
    check(b.demand[0]==25 && !b.buildProgress(0) && !b.produce(Role::Flanker),"unpowered queue frozen");
    check(b.togglePower(id),"restore producer");
    run(b,60);
    check(b.demand[0]==55 && b.buildProgress(0)>.16f,"resumed order");
    const auto p=factory.pos;
    const int funds=b.credits[0];
    factory.hp*=.5f;
    const int refund=120+spec(Role::Flanker).cost;
    check(!b.passable(p) && b.saleValue(id)==refund && b.sell(id),"condition based refund");
    check(b.stats[0].spent==repairs,"queue refunds on sale do not undo other spending");
    check(b.passable(p) && !b.building(id) && b.queue[0].empty() && b.credits[0]==funds+refund &&
          !b.sell(id) && b.demand[0]==25,"sale clears path, orders and power");
}
}
int main() {
    rules();
    startingPositions();
    industrialApproaches();
    duelHauls();
    compactOpenings();
    automaticDeployment();
    alliances();
    reportHistory();
    allBases();
    strandedShipyard();
    constructionControl();
    recoveryOrders();
    knockout();
    shelteredSurvivors();
    handoff();
    depotSuccession();
    tools();
    std::puts("Eight-player economy, alliances, elimination, repairs, power and sales passed.");
}
