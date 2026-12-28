#include "developed.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool pass,const char* why) {
    if(!pass) {
        std::fprintf(stderr,"Strategy check failed: %s\n",why);
        std::exit(EXIT_FAILURE);
    }
}
void run(Battle& b,int n) {
    for(int i=0;i<n;++i) b.step();
}
Battle idle() {
    Battle b;
    developed(b,Arena::Pier);
    b.autoplay={};
    b.units.resize(2);
    return b;
}
int add(Battle& b,Structure type) {
    for(int z=-45;z<=45;z+=10) for(int x=-85;x<=85;x+=10)
        if(b.build(type,b.bases[0]+Vec3{float(x),0,float(z)})) {
            const int id=b.buildings.back().id;
            run(b,int(spec(type).buildTime*tickRate));
            check(b.building(id) && b.building(id)->progress==1.f,"commission site");
            return id;
        }
    check(false,"place site");
    return -1;
}

void production() {
    auto b=idle();
    const Design other{1,1,0,0,0};
    check(b.produce(Role::Custom,0,other) && b.pending(Role::Custom,other)==1 &&
          !b.pending(Role::Custom,{}) && !b.cancelOrder(Role::Custom,{}) &&
          b.cancelOrder(Role::Custom,other),"unnamed orders distinguish kits");
    const int first=b.buildings[3].id;
    const int second=add(b,Structure::Factory);
    const int balance=b.credits[0];
    const Design scout{0,0,1,0,0};
    check(b.produce(Role::Brawler) && b.produce(Role::Brawler) &&
          b.produce(Role::Flanker) && b.produce(Role::Custom,0,scout,"Survey"),"mixed order");
    run(b,tickRate);
    const float progress=b.building(first)->queue.front().progress;
    check(b.pending(Role::Brawler)==2 && b.pending(Role::Custom,scout,"Survey")==1 &&
          !b.pending(Role::Custom,scout) && !b.pending(Role::Custom,{},"Survey"),"typed counts");
    check(b.cancelOrder(Role::Brawler) && b.pending(Role::Brawler)==1 &&
          b.building(first)->queue.front().progress==progress &&
          b.building(second)->queue.front().role==Role::Custom,"cancel newest matching job");
    check(b.cancelOrder(Role::Flanker) && b.cancelOrder(Role::Custom,scout,"Survey") &&
          b.cancelOrder(Role::Brawler) && !b.cancelOrder(Role::Brawler) &&
          b.credits[0]==balance && b.queue[0].empty(),"refund exactly once");
}

void lostRefitTechnology() {
    auto b=idle();
    b.credits[0]=2500;
    const int pad=add(b,Structure::Repair);
    add(b,Structure::Radar);
    const int id=b.units[0].id, next=b.units[1].id;
    const int initial=b.credits[0];
    check(!b.refit(id,{2,1,0,0,1},"Rack",pad),"refit with radar");
    for(int i=0;i<30*tickRate && b.find(id)->refitTicks<10;++i) b.step();
    check(b.find(id)->refitTicks==10,"refit started");
    b.units[1].hp-=100;
    check(!b.queueRepair({next},pad),"wait behind refit");
    const int radar=b.buildings.back().id;
    const int paid=initial-b.credits[0];
    check(paid>0 && b.togglePower(radar),"lose radar");
    for(int i=0;i<30*tickRate && !b.find(next)->onPad;++i) b.step();
    check(b.find(next)->onPad && b.find(id)->refitTicks==10,"paused refit yields bay to repairs");
    check(b.togglePower(radar),"recover radar during repair");
    run(b,20*tickRate);
    check(b.find(next)->hp==b.find(next)->maxHp && !b.repairQueue(pad) &&
          b.find(id)->design.roof==1 && b.credits[0]==initial-paid,"repair finishes and refit resumes once");
}

void refitOrders() {
    auto b=idle();
    const int id=b.units[0].id;
    const Design target{2,1,1,0,0};
    check(b.canRefit(id,target),"a pad is required");
    const int pad=add(b,Structure::Repair);
    check(b.canRefit(id,{1,1,1,0,0}) && b.canRefit(id,{2,0,1,0,0}) &&
          b.canRefit(id,{2,1,1,1,1}) && b.canRefit(id,b.find(id)->design),"chassis, technology and duplicate check");
    b.units[0].hp=795;
    const int initial=b.credits[0];
    check(!b.refit(id,target,"Jackal",pad) && b.credits[0]==initial-45,"order parts");
    check(b.refit(id,target,"Double") && b.credits[0]==initial-45,"no double charge");
    b.stop({id});
    check(b.find(id)->refitPad<0 && b.credits[0]==initial,"stop refunds");
    check(!b.refit(id,target,"Jackal"),"automatic pad selection");
    for(int i=0;i<30*tickRate && b.find(id)->refitTicks<50;++i) b.step();
    check(b.find(id)->refitTicks==50 && b.togglePower(pad),"reached pad");
    run(b,100);
    check(b.find(id)->refitTicks==50 && b.togglePower(pad),"power pauses service");
    run(b,6*tickRate-50);
    const auto* u=b.find(id);
    check(u && u->role==Role::Custom && u->design==target && u->refitPad<0 &&
          u->range==spec(target).range && u->kit==spec(target).kit &&
          u->planName=="Jackal" && u->hp==795 && u->maxHp==spec(Role::Brawler).hp &&
          b.credits[0]==initial-45,"preserve the existing machine and its damage");
    check(!b.sendToRepair(id),"damaged unit finds pad");
    run(b,tickRate);
    check(b.find(id)->hp>795,"repair at home");
    const int before=b.credits[0];
    check(!b.refit(id,{2,1,0,0,0},"Return"),"refit again");
    b.buildings.back().incoming=5000;
    run(b,2);
    check(!b.building(pad) && b.find(id)->refitPad<0 && b.credits[0]==before,"pad destruction refunds work");
}

void depots() {
    for(int map=0;map<titan::arenaCount;++map) {
        Battle b;
        developed(b,Arena(map),preset(4,2));
        b.autoplay={};
        auto g=b.units[0], a=b.units[7], foe=b.units[14];
        g.role=a.role=foe.role=Role::RepairTruck;
        g.range=a.range=foe.range=0;
        b.units.clear();
        int count=0;
        for(int i=0;i<citySiteCount;++i) if(b.city[i].depot) {
            ++count;
            auto& site=b.city[i];
            const auto center=titan::coverFor(b.arena)[i].center;
            check(site.owner<0 && site.hp==1400,"neutral repair post");
            const auto position=[&](float start) {
                for(int j=0;j<64;++j) {
                    const float angle=start+6.283185f*j/64;
                    const auto p=onGround(b.arena,center+Vec3{27*std::cos(angle),0,27*std::sin(angle)});
                    if(!b.passable(p)) continue;
                    if(std::none_of(b.units.begin(),b.units.end(),[&](const Unit& u){return length(p-u.pos)<12;}))
                        return p;
                }
                check(false,"accessible capture area");
                return Vec3{};
            };
            g.pos=position(0);
            b.units.push_back(g);
            b.updateSight();
            check(!b.approachDepot({g.id},i),"move to capture");
            run(b,5*tickRate);
            check(site.owner==0 && b.canSee(1,center),"capture and share");
            a.pos=position(2);
            a.hp=320;
            b.units.push_back(a);
            run(b,tickRate);
            check(b.units[1].hp>389 && b.units[1].hp<391 && site.owner==0,"ally repairs in field");
            foe.pos=position(4);
            b.units.push_back(foe);
            const float hp=b.units[1].hp;
            run(b,2*tickRate);
            check(site.contested && b.units[1].hp==hp && site.owner==0,"contest suspends repairs");
            b.units={foe};
            run(b,5*tickRate);
            check(site.owner==2 && !site.contested,"enemy recapture");
            site.incoming=2000;
            b.step();
            check(site.hp<=0 && site.owner<0 && b.passable(center),"destruction clears site");
            b.units.clear();
        }
        check(count==2,"two forward repair posts per sector");
    }
}
Battle automated(Tactic tactic,Difficulty difficulty,int seconds) {
    Battle b;
    auto s=preset(2);
    s.tactic[1]=tactic;
    s.difficulty[1]=difficulty;
    b.reset(Arena::Pier,s);
    check(b.credits[0]==b.credits[1] && b.count(0)==b.count(1),"fair start");
    run(b,seconds*tickRate);
    return b;
}
void commanders() {
    auto s=preset(4,2);
    s.difficulty[3]=Difficulty::Count;
    check(!s.valid(),"reject bad skill");
    s.difficulty[3]=Difficulty::Normal;
    s.tactic[2]=Tactic::Count;
    check(!s.valid(),"reject bad tactic");
    // Both commanders must commission an income source and pay for a
    // factory before specializing. Allow several complete delivery cycles.
    auto fortress=automated(Tactic::Fortress,Difficulty::Normal,48);
    auto economy=automated(Tactic::Economy,Difficulty::Normal,55);
    auto hard=automated(Tactic::Rush,Difficulty::Hard,14);
    auto easy=automated(Tactic::Rush,Difficulty::Easy,14);
    auto built=[](const Battle& b,Structure type) {
        return std::any_of(b.buildings.begin(),b.buildings.end(),[&](const Building& x){
            return x.team==1 && x.type==type && x.progress==1.f;
        });
    };
    check(built(fortress,Structure::Turret) && built(fortress,Structure::Cannon),"fortress builds defenses");
    for(const auto& u:fortress.units)
        if(u.team && (isVehicle(u.role) || u.role==Role::Tank))
            check(length(u.pos-fortress.bases[1])<105,"home patrol");
    check(built(economy,Structure::Silo) && built(economy,Structure::Radar) &&
          std::count_if(economy.units.begin(),economy.units.end(),[](const Unit& u){
              return u.team && u.role==Role::Harvester;
          })==3,"economy invests in income");
    auto assault=[](const Battle& b){
        return std::count_if(b.units.begin(),b.units.end(),[](const Unit& u){return u.team==1 && u.lane==-2;});
    };
    check(assault(hard)>=5 && !assault(easy),"rush timing depends on difficulty");
}

void recoverIncome() {
    Battle b;
    developed(b);
    b.autoplay={};
    // A conventional factory plus truck costs more than the reserve.
    // The refinery order is still affordable and includes a replacement.
    for(auto& site:b.buildings)
        if(site.team==1 && site.type==Structure::Factory) site.incoming=site.hp;
    for(auto& unit:b.units)
        if(unit.team==1 && unit.role==Role::Harvester) unit.incoming=unit.hp;
    b.step();
    b.credits[1]=spec(Structure::Factory).cost;
    b.autoplay[1]=true;
    run(b,30*tickRate);
    check(std::any_of(b.units.begin(),b.units.end(),[](const Unit& u) {
        return u.team==1 && u.role==Role::Harvester;
    }),"restart mining after losing both truck and factory");
}
}

int main() {
    production();
    lostRefitTechnology();
    refitOrders();
    depots();
    commanders();
    recoverIncome();
    std::puts("Production orders, refits, field depots and AI policies passed.");
}
