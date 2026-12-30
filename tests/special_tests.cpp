#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool good,const char* message) {
    if(!good) {
        std::fprintf(stderr,"Special units: %s\n",message);
        std::exit(EXIT_FAILURE);
    }
}
void run(Battle& b,int frames) {
    for(int i=0;i<frames;++i) b.step();
}
Unit make(Role role,int id,int team,Vec3 p) {
    Unit u;
    const auto bp=spec(role);
    u.role=role;
    u.id=id;
    u.team=team;
    u.design=bp.design;
    u.kit=bp.kit;
    u.speed=bp.speed;
    u.range=bp.range;
    u.hp=u.maxHp=bp.hp;
    u.pos=p;
    if(mobility(u)==Mobility::Air) u.pos.y=24.f;
    return u;
}
void clear(Battle& b) {
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    b.effects.clear();
}
Vec3 lane(Battle& b) {
    for(float x=-450;x<=200;x+=10) for(float z=-310;z<=350;z+=20) {
        const Vec3 p{x,0,z};
        if(b.traversable(p+Vec3{0,0,20},p-Vec3{0,0,135}) &&
           b.traversable(p-Vec3{18,0,0},p+Vec3{18,0,0})) return p;
    }
    return {};
}
void cloak() {
    Battle b;
    clear(b);
    const Vec3 water{540,0,0};
    const auto north=water-Vec3{0,0,44};
    check(b.traversable(water,north,Mobility::Water),"test shipping lane");
    b.units={make(Role::Gunboat,500,0,north),make(Role::Submarine,501,1,water)};
    b.units[1].range=0;
    b.updateSight();
    check(b.canSee(0,water) && !b.canSeeUnit(0,b.units[1]),"sight alone cannot reveal silent submarine");
    check(!b.attack({500},501),"reject attack on cloaked contact");
    run(b,60);
    check(b.units[0].target==-1 && b.units[1].hp==b.units[1].maxHp,"automatic fire respects silent running");
    b.units[1].range=spec(Role::Submarine).range;
    run(b,12);
    check(b.units[1].revealedUntil>b.ticks && b.units[0].hp<b.units[0].maxHp,"firing reveals submarine");
    check(b.canSeeUnit(0,b.units[1]) && b.attack({500},501),"returned fire accepted");
    run(b,97);
    check(b.units[1].hp<b.units[1].maxHp && b.units[1].revealedUntil>b.ticks+100,"second shot refreshes timer");
    b.units[1].ready[0]=100000;
    run(b,b.units[1].revealedUntil-b.ticks-1);
    check(b.canSeeUnit(0,b.units[1]),"last visible tick");
    b.step();
    check(!b.canSeeUnit(0,b.units[1]) && b.units[0].focus<0 && b.units[0].target<0,"drop both locks at dive");
    b.units.push_back(make(Role::Submarine,502,0,water+Vec3{0,0,78}));
    b.updateSight();
    check(b.canSeeUnit(0,b.units[1]) && b.attack({500},501),"friendly sonar cue");
    b.units.back().pos=water+Vec3{0,0,126};
    b.updateSight();
    check(!b.canSeeUnit(0,b.units[1]),"sonar contacts have finite range");
    Battle team;
    team.settings=preset(4,2);
    team.units={make(Role::Submarine,600,1,water),make(Role::Submarine,601,2,north)};
    team.updateSight();
    check(team.canSeeUnit(0,team.units[1]) && team.canSeeUnit(3,team.units[0]),"allied sonar is shared");
}
void coastalGuns() {
    Battle b;
    clear(b);
    auto& rig=b.relays.back();
    rig.owner=0;
    b.updateSight();
    bool placed=false;
    for(float z:{0.f,12.f,-12.f,25.f,-25.f}) for(float x:{22.f,17.f,11.f})
        if(!placed) placed=b.build(Structure::Cannon,rig.pos+Vec3{x,0,z});
    check(placed,"test coastal gun");
    run(b,10*tickRate);
    auto& gun=b.buildings.back();
    auto water=gun.pos;
    while(!b.passable(water,Mobility::Water) && water.x-gun.pos.x<50) water.x+=1;
    check(b.passable(water,Mobility::Water),"test coastal contact");
    b.units={make(Role::Submarine,500,1,water)};
    auto& sub=b.units.front();
    sub.range=0;
    b.updateSight();
    run(b,20);
    check(gun.target==-1 && sub.hp==sub.maxHp,"coastal guns ignore silent contacts");
    sub.revealedUntil=b.ticks+15;
    run(b,12);
    check(gun.target==500 && sub.hp<sub.maxHp,"coastal gun responds to exposed target");
    run(b,5);
    check(gun.target==-1,"gun releases lock when the submarine dives");
}
void coastalMissiles() {
    Battle b;
    clear(b);
    for(int team:{0,1}) {
        bool placed=false;
        for(float x:{-35.f,35.f,0.f}) for(float z:{0.f,30.f,-30.f})
            if(!placed) placed=b.build(Structure::Radar,b.bases[team]+Vec3{x,0,z},team);
        check(placed,"radar site for both fleets");
    }
    run(b,8*tickRate);
    auto& rig=b.relays.back();
    rig.owner=0;
    b.updateSight();
    bool placed=false;
    for(float z:{0.f,12.f,-12.f,25.f,-25.f}) for(float x:{22.f,17.f,11.f})
        if(!placed) placed=b.build(Structure::Missile,rig.pos+Vec3{x,0,z});
    check(placed,"coastal battery site");
    run(b,11*tickRate);
    auto& battery=b.buildings.back();
    check(!b.radar[0] && b.radar[1],"building the battery leaves only the fleet with powered radar");
    // At 45 degrees the gap between the battery center and the nearest
    // corner is largest. The ship is 85.91 m from that corner.
    const auto water=battery.pos+Vec3{64.75f,0,-64.75f};
    check(b.passable(water,Mobility::Water),"outer missile patrol lane");
    auto ship=make(Role::Corvette,500,1,water);
    ship.role=Role::Gunboat; // Deployed Corvettes use a gunboat with a missile deck.
    b.units={ship};
    b.updateSight();
    run(b,tickRate); // Allow the ship to turn its launcher before firing.
    check(battery.hp==battery.maxHp-178,"corvette can strike the nearest corner");
    check(battery.target<0 && b.units[0].hp==ship.hp,"an unpowered battery cannot retaliate");
    for(const auto& site:b.buildings) if(!site.team && site.type==Structure::Radar)
        check(b.togglePower(site.id),"switch off radar to power the battery");
    check(b.power[0]==b.demand[0],"coastal battery at exact power capacity");
    b.step();
    check(battery.target==ship.id && battery.reload>0 && b.units[0].hp==ship.hp,
          "battery launches immediately and damage waits for impact");
    run(b,tickRate);
    check(battery.target==ship.id && b.units[0].hp==ship.hp-210,
          "coastal battery returns fire at maximum corvette standoff");
}
void dropshipOverWater() {
    for(bool returns:{true,false}) {
        Battle b;
        clear(b);
        const auto p=lane(b);
        b.units={make(Role::Rifleman,1000,0,p),make(Role::Dropship,1001,0,p+Vec3{0,0,16})};
        check(b.embark({1000},1001),"reserve dropship seat");
        b.units[1].pos={540,24,0};
        run(b,tickRate);
        check(b.find(1000)->boarding==1001,"keep seat over temporary obstruction");
        if(returns) {
            b.units[1].pos=b.units.front().pos+Vec3{0,24,0};
            b.step();
            check(!b.find(1000) && passengerCount(*b.find(1001))==1,"board after flyover");
        } else {
            run(b,6*tickRate);
            check(b.find(1000)->boarding<0,"release seat when no landing is possible");
        }
    }
}
void transport(Role role) {
    Battle b;
    clear(b);
    const Vec3 p=lane(b);
    Vec3 craft=p,boarding=p+Vec3{0,0,16};
    if(role==Role::LandingCraft) {
        bool shore=false;
        for(float z=-540;z<540 && !shore;z+=10) for(float x=200;x<520;x+=3) {
            craft={x,0,z};
            boarding=craft-Vec3{14,0,0};
            if(b.passable(craft,Mobility::Water) && b.passable(boarding) &&
               b.traversable(craft,boarding,Mobility::Hover)) {shore=true;break;}
        }
        check(shore,"test landing beach");
    }
    auto rifle=make(Role::Rifleman,1000,0,boarding);
    rifle.hp=144;
    b.units={rifle,make(role,1001,0,craft),make(Role::Engineer,1002,0,boarding),
             make(Role::Rocketeer,1003,0,boarding)};
    b.updateSight();
    check(!b.embark({1001},1001),"no recursive embarkation");
    check(b.embark({1000,1002,1003},1001),"board mixed infantry");
    b.stop({1002});
    check(b.find(1002)->boarding<0 && b.embark({1002},1001),"interrupt walk to ramp");
    run(b,160);
    check(b.units.size()==1 && passengerCount(b.units.front())==3 && !b.find(1000),"no passenger on map");
    if(role!=Role::APC) {
        auto saved=b.units.front().pos;
        b.units.front().pos={540,saved.y,0};
        check(!b.unload({1001}) && passengerCount(b.units.front())==3,"no disembarkation at sea");
        b.units.front().pos=saved;
    } else {
        check(!b.move({1001},p-Vec3{0,0,48}),"drive with passengers");
        run(b,5*tickRate);
        check(length(b.units.front().pos-p)>30,"transport actually moved");
    }
    check(b.unload({1001}) && b.units.size()==4 && b.find(1000) && b.find(1000)->hp==144,"retain IDs and hit points");
    check(!b.unload({1001}) && b.find(1002) && b.find(1003),"no duplicate passengers");
    for(const auto& u:b.units) if(u.id!=1001) {
        check(b.passable(u.pos) && lengthSq(u.velocity)==0,"legal passenger landing");
    }
    check(b.embark({1000},1001),"board again");
    run(b,90);
    check(passengerCount(*b.find(1001))==1,"one soldier aboard");
    b.units[0].incoming=100000;
    b.step();
    check(!b.find(1000) && !b.find(1001) && b.units.size()==2,"destroyed transport loses its passengers");
}
void immediateUnload() {
    Battle b;
    clear(b);
    const Vec3 p=lane(b);
    b.units={make(Role::APC,300,0,p),make(Role::Rifleman,301,0,p+Vec3{0,0,6}),
             make(Role::APC,302,1,p-Vec3{0,0,18})};
    b.updateSight();
    for(int id:{300,301}) {
        const auto* target=b.find(id);
        check(b.canSeeUnit(1,*target),"missile has a visible target at launch");
        Effect shot{Fx::Rocket,p,target->pos,1,0,.03f,Role::Rocketeer,Structure::Missile};
        shot.shooter=id;
        shot.shotPower=100;
        b.effects.push_back(shot);
    }
    check(b.embark({301},300),"board under fire");
    b.step();
    check(!b.find(301) && b.unload({300}) && b.canSeeUnit(1,*b.find(301)),
          "unload in sight before the next missile update");
    b.step();
    check(b.find(301)->hp==spec(Role::Rifleman).hp && b.find(300)->hp==spec(Role::APC).hp-100,
          "only the passenger breaks missile lock, even on immediate unload");
}
void capacity() {
    Battle b;
    clear(b);
    const Vec3 p=lane(b);
    b.units.push_back(make(Role::APC,300,0,p));
    for(int i=1;i<=infantryCount;++i)
        b.units.push_back(make(infantryRoles[infantryCount-i],300+i,0,p+Vec3{0,0,6}));
    check(b.embark({301,302,303,304,305,306},300) && !b.embark({307},300),"seat reservations");
    b.step();
    check(passengerCount(*b.find(300))==6 && b.find(307),"capacity enforcement");
    check(b.unload({300}) && b.units.size()==1+infantryCount && passengerCount(*b.find(300))==0,"all seats empty after unload");
    for(int i=1;i<=infantryCount;++i)
        check(b.find(300+i) && b.find(300+i)->role==infantryRoles[infantryCount-i],"retain passenger roles");
}
void siege() {
    Battle b;
    clear(b);
    const Vec3 p=lane(b);
    const auto nearby=p-Vec3{0,0,22};
    const auto remote=p-Vec3{0,0,101};
    b.units={make(Role::Bastion,501,0,p),make(Role::APC,502,1,nearby),make(Role::APC,503,1,remote)};
    b.updateSight();
    check(!canAttackAir(b.units[0]) && b.unitRange(b.units[0])==64,"standard cannon");
    b.step();
    const float hp=b.units[1].hp;
    check(hp<b.units[1].maxHp,"close combat while mobile");
    check(b.toggleSiege({501}),"deploy siege tank");
    run(b,siegeTicks-1);
    check(b.units[0].deployment>0 && b.units[0].deployment<1 && b.units[1].hp==hp,"deployment locks weapons");
    b.step();
    check(b.unitRange(b.units[0])==siegeRange && !b.attack({501},502),"minimum range enforced");
    check(b.attack({501},503),"target beyond mobile range");
    run(b,135);
    check(b.units[1].hp==hp && b.units[2].maxHp-b.units[2].hp>350,"siege shell and dead zone");
    check(lengthSq(b.units[0].pos-p)<.01f,"anchored tank holds ground");
    check(!b.move({501},p-Vec3{0,0,50}),"movement orders retract outriggers");
    run(b,siegeTicks);
    check(b.units[0].deployment==0 && lengthSq(b.units[0].pos-p)<.01f,"cannot drive while folding");
    run(b,20);
    check(lengthSq(b.units[0].pos-p)>1,"movement resumes");
    clear(b);
    b.units={make(Role::Bastion,501,1,p),make(Role::APC,502,0,remote)};
    b.ticks=1;
    b.autoplay[1]=true;
    b.updateSight();
    run(b,2*24+siegeTicks);
    check(b.units[0].deployment==1 && b.units[0].ready[0]>b.ticks,"AI uses distant siege fire");
    b.units[1].pos=nearby;
    run(b,48);
    check(!b.units[0].deploying && b.units[0].deployment<1,"AI folds when rushed");
}
}
int main() {
    dropshipOverWater();
    cloak();
    coastalGuns();
    coastalMissiles();
    immediateUnload();
    capacity();
    for(const auto role:{Role::APC,Role::Dropship,Role::LandingCraft}) transport(role);
    siege();
    std::puts("Sonar, reveal timers, three troop transports, capacity, casualties and siege transitions passed.");
}
