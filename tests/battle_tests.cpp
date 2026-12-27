#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;

void check(bool condition,const char* message) {
    if (!condition) {
        std::fprintf(stderr,"FAIL: %s\n",message);
        std::exit(EXIT_FAILURE);
    }
}
void run(Battle& b,int seconds) {
    for (int i=0;i<seconds*tickRate && b.winner<0;++i) b.step();
}
void valid(const Battle& b) {
    int last=0;
    for (const Unit& u:b.units) {
        check(u.id>last && u.hp>0 && u.hp<=u.maxHp,"unique live IDs and health");
        if (u.role!=Role::Helicopter) {
            check(b.passable(u.pos,mobility(u)),"units clear of cover");
            check(std::abs(titan::groundHeight(b.arena,u.pos)-u.pos.y)<.001f,"ground contact");
        } else check(u.pos.y==24,"helicopter altitude");
        check(std::isfinite(u.phase) && std::isfinite(u.yaw),"finite animation");
        check(u.cargo>=0 && u.cargo<=cargoCapacity,"safe cargo bounds");
        last=u.id;
    }
    for (auto& f:b.fields) check(f.amount>=0 && f.amount<=f.initial,"finite minerals");
    for (int team:{0,1}) check(b.credits[team]>=0,"non-negative balance");
}
int site(const Battle& b,Structure type,int team=0) {
    for (auto& s:b.buildings) if (s.type==type && s.team==team && s.progress==1) return s.id;
    return -1;
}
void idle(Battle& b,Arena arena=Arena::Pier) {
    b.reset(arena);
    b.autoplay={false,false};
}
int construct(Battle& b,Structure type) {
    if(type==Structure::Shipyard) {
        for(auto p:b.berths()) if(b.build(type,p)) return b.buildings.back().id;
        return -1;
    }
    for (int z=60;z<=114;z+=2) for (int x=-95;x<=95;x+=2) {
        Vec3 pos{float(x),0,float(z)};
        if (b.build(type,pos)) return b.buildings.back().id;
    }
    return -1;
}
void openings(Arena arena) {
    Battle b;
    idle(b,arena);
    check(b.count(0)==7 && b.count(1)==7 && b.fields.size()==8,"opening assets");
    for (int t:{0,1}) {
        for (auto type:{Structure::HQ,Structure::Factory,Structure::Refinery,Structure::Power})
            check(site(b,type,t)>0,"opening infrastructure");
        check(b.power[t]==120 && b.demand[t]==55,"opening power");
    }
    valid(b);
    run(b,30);
    std::printf("  Opening minerals %d / %d\n",b.credits[0]-1400,b.credits[1]-1400);
    check(b.credits[0]>1400 && b.credits[1]>1400,"both harvesters deliver");
    valid(b);
    idle(b,arena);
    std::erase_if(b.units,[](const Unit& u){return u.team==1;});
    std::vector<int> attackers;
    for (const auto& u:b.units) if (isVehicle(u.role)) attackers.push_back(u.id);
    b.attack(attackers,site(b,Structure::HQ,1));
    run(b,90);
    check(b.winner==0,"player can path to and destroy unguarded HQ");
    const auto ticks=b.ticks;
    b.step();
    check(b.ticks==ticks && !b.produce(Role::Brawler),"victory freezes simulation");
    b.reset(arena);
    run(b,300);
    std::printf("  Idle: %.1f s winner %d, survivors %d / %d\n",b.time,b.winner,b.count(0),b.count(1));
    check(b.time>60 && b.winner==1,"unopposed AI destroys HQ after preparation");
    valid(b);
    b.reset(arena);
    b.autoplay[0]=true;
    bool sailed[2]{};
    for (int i=0;i<360*tickRate && b.winner<0;++i) {
        b.step();
        if (i%60==0) {
            valid(b);
            for(const auto& u:b.units) if(u.role==Role::Gunboat) sailed[u.team]=true;
        }
    }
    check(sailed[0] && sailed[1],"both AI commanders deployed their fleets");
    check(b.winner>=0,"autonomous match completes");
    std::printf("  Auto: %.1f s winner %d, survivors %d / %d\n",b.time,b.winner,b.count(0),b.count(1));
}
void construction() {
    for (int i=0;i<int(Structure::Count);++i) {
        Battle b;
        idle(b);
        const auto type=Structure(i);
        const auto& bp=spec(type);
        check(!b.build(type,{0,0,500}),"out-of-bounds construction");
        check(!b.build(type,b.bases[0]),"occupied site");
        const int id=construct(b,type);
        check(id>=0 && b.credits[0]==1400-bp.cost,"site reserved and paid");
        check(b.building(id)->progress==0,"construction pending");
        run(b,int(bp.buildTime));
        check(b.building(id)->progress==1,"building delivered");
        if (type==Structure::Silo) check(b.capacity[0]==5500,"silo capacity");
        if (type==Structure::Radar) check(b.radar[0],"radar online");
        if (type==Structure::Repair) {
            b.units.resize(1);
            b.units.front().hp-=500;
            b.move({b.units.front().id},b.building(id)->pos);
            run(b,20);
            check(b.units.front().hp==b.units.front().maxHp,"repair pad restores armor");
        }
        if (type==Structure::HQ) {
            b.buildings[0].incoming=10000;
            b.step();
            check(b.winner<0 && b.bases[0]==b.building(id)->pos,"reserve HQ takes command");
            b.buildings.back().incoming=10000;
            b.step();
            check(b.winner==1,"last completed HQ destroyed");
        }
        if (bp.range>0) {
            auto pos=b.building(id)->pos;
            b.units={b.units[7]};
            auto& target=b.units.front();
            bool found=false;
            for (float dx=-18;dx<=18 && !found;dx+=3) for (float dz=-18;dz<=18;dz+=3) {
                Vec3 p=pos+Vec3{dx,0,dz};
                if (b.passable(p)) {target.pos=p;found=true;break;}
            }
            run(b,1);
            check(found && b.units.front().hp<b.units.front().maxHp,"automatic defensive gunfire");
        }
    }
    Battle b;
    idle(b);
    check(!b.produce(Role::Engineer),"no barracks");
    check(construct(b,Structure::Radar)>0,"radar site");
    run(b,8);
    const int power=site(b,Structure::Power);
    for (auto& s:b.buildings) if (s.id==power) s.incoming=s.maxHp;
    b.step();
    check(!b.radar[0] && b.demand[0]>b.power[0],"brownout");
    check(b.produce(Role::Flanker),"low power production");
    run(b,6);
    check(b.buildProgress(0)>.34f && b.buildProgress(0)<.36f,"production slowed");
    check(construct(b,Structure::Power)>0,"replacement power");
    run(b,8);
    check(b.radar[0],"radar recovers");
}

void production() {
    Battle b;
    idle(b);
    const int factory=site(b,Structure::Factory);
    const Design d{3,1,1,0,1};
    check(!b.produce(Role::Custom,0,{5,0,0,0,0}),"bad design rejected");
    check(b.produce(Role::Custom,0,d),"custom production");
    check(b.produce(Role::Flanker) && b.cancel(factory),"cancel last job");
    check(b.credits[0]==1400-spec(d).cost && b.queue[0].size()==1,"full refund");
    run(b,int(spec(d).buildTime));
    check(b.units.back().design==d && b.units.back().kit==spec(d).kit,"custom rig");
    check(b.units.back().range==spec(d).range && b.units.back().hp==spec(d).hp,"custom stats");
    for (int k=0;k<64;++k) {
        Design combination{k&3,(k>>2)&1,(k>>3)&1,(k>>4)&1,(k>>5)&1};
        const auto bp=spec(combination);
        check(bp.design==combination && bp.speed>0 && bp.cost>0,"all combinations");
        check(bp.kit.left==combination.left && bp.kit.right==combination.right &&
              bp.kit.secondary==combination.roof,"mount identity");
        idle(b);
        check(b.produce(Role::Custom,0,combination,"Trial"),"factory accepts every design");
        check(b.credits[0]==1400-bp.cost,"design cost charged at order time");
        run(b,int(bp.buildTime));
        const auto& vehicle=b.units.back();
        check(b.queue[0].empty() && vehicle.role==Role::Custom && vehicle.design==combination &&
              vehicle.planName=="Trial" && vehicle.kit==bp.kit && vehicle.maxHp==bp.hp &&
              vehicle.range==bp.range && vehicle.speed==bp.speed,"delivered vehicle matches blueprint");
    }
    for (auto role:{Role::Rifleman,Role::Rocketeer,Role::Engineer,Role::Harvester,Role::Gunboat,Role::Helicopter}) {
        idle(b);
        const auto type=producer(role);
        if (type!=Structure::Refinery) {
            check(!b.produce(role),"producer required");
            check(construct(b,type)>0,"producer placement");
            run(b,int(spec(type).buildTime));
        }
        check(b.produce(role),"valid producer");
        run(b,int(spec(role).buildTime));
        check(b.units.back().role==role,"unit delivered");
        valid(b);
        if (role==Role::Engineer) {
            auto& hq=b.buildings[0];
            hq.hp-=1000;
            check(b.repair({b.units.back().id},hq.id),"engineer order");
            run(b,22);
            check(hq.hp>hq.maxHp-1000,"engineer repair");
        }
    }
    idle(b);
    check(construct(b,Structure::Barracks)>0,"barracks placement");
    run(b,7);
    b.credits[0]=3000;
    for (int i=0;i<60;++i) check(b.produce(Role::Rifleman),"uncapped queue");
    run(b,180);
    check(b.count(0)>=60 && b.queue[0].empty(),"uncapped army");
    valid(b);
}

void resources() {
    Battle b;
    idle(b);
    const int id=b.units[6].id;
    b.stop({id});
    run(b,10);
    check(b.credits[0]==1400 && b.find(id)->cargo==0,"no passive income");
    for (size_t i=0;i<b.fields.size();++i) b.fields[i].amount=i==0?123:0;
    check(b.harvest({id},b.fields[0].pos),"assign field");
    run(b,20);
    check(b.credits[0]==1523 && b.fields[0].amount==0 && !b.find(id)->cargo,"final partial delivery");
    idle(b);
    b.credits[0]=3000;
    run(b,15);
    check(b.find(id)->cargo==220 && b.credits[0]==3000,"wait at storage limit");
    check(b.produce(Role::Brawler),"spend credits");
    run(b,1);
    check(b.find(id)->cargo==100 && b.credits[0]==3000,"partial unload");
    idle(b);
    b.stop({id});
    b.move({id},b.find(id)->pos);
    run(b,15);
    check(b.credits[0]>1400,"resume mining after movement");
    idle(b);
    b.units={b.units[0],b.units[7]};
    b.units[0].pos=b.relays[1].pos+Vec3{0,0,12};
    run(b,6);
    check(b.relays[1].owner==0 && b.credits[0]>1400,"drill capture");
    b.units[1].pos=b.relays[1].pos-Vec3{0,0,12};
    int before=b.credits[0];
    run(b,1);
    check(b.relays[1].contested && b.credits[0]==before+5,"drill income while contested");
}

void orders() {
    Battle b;
    idle(b);
    check(!b.visible({-60,5,55},{-15,5,55}),"containers stop fire");
    check(b.visible({-60,15,55},{-15,15,55}),"fire clears low cover");
    b.units={b.units[3],b.units[7]};
    const int ally=b.units[0].id,enemy=b.units[1].id;
    b.units[0].pos={0,0,50};
    b.units[1].pos={0,0,20};
    const Vec3 point{11,0,50};
    b.move({ally,enemy},point,true);
    run(b,1);
    check(b.find(ally)->pos.x==0 && b.find(ally)->target==enemy,"attack-move pauses to engage");
    check(b.find(enemy)->path.empty(),"player cannot order opposing team");
    b.move({ally},point);
    run(b,2);
    check(length(b.find(ally)->pos-point)<.01f,"move under fire");
    b.units[0].pos={-61,0,55};
    b.units[1].pos={-13,0,55};
    b.attack({ally},enemy);
    b.step();
    check(b.find(ally)->path.size()>=2,"focus routes around cover");
    b.stop({ally});
    check(b.find(ally)->focus<0 && b.find(ally)->path.empty(),"stop");
    b.attack({ally},site(b,Structure::HQ,1));
    b.step();
    check(b.find(ally)->focus==site(b,Structure::HQ,1),"attack building");
    idle(b);
    b.units={b.units[3],b.units[10]};
    b.units[0].pos={0,0,50};
    b.units[1].pos={0,0,20};
    b.units[0].hp=b.units[1].hp=30;
    b.step();
    check(b.units.empty(),"simultaneous lethal hits");
    idle(b);
    b.units={b.units[4],b.units[7],b.units[9]};
    b.units[0].pos={0,0,80};
    b.units[1].pos={0,0,20};
    b.units[2].pos={11,0,20};
    run(b,1);
    check(b.units[1].hp==b.units[1].maxHp,"shell waits for impact");
    run(b,1);
    check(b.units[1].hp<b.units[2].hp && b.units[2].hp<b.units[2].maxHp,"shell splash falloff");
    b.reset(Arena::Jungle);
    check(!b.visible({9,2,15},{9,2,65}),"terrain blocks low fire");
}
}

int main() {
    production();
    construction();
    resources();
    orders();
    for (int i=0;i<titan::arenaCount;++i) {
        std::printf("%s\n",titan::arenaCodes[i].data());
        openings(Arena(i));
    }
    std::puts("Battle checks passed");
    return 0;
}
