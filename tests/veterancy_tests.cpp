#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool ok,const char* why) {
    if(!ok) {
        std::fprintf(stderr,"Veterancy: %s\n",why);
        std::exit(EXIT_FAILURE);
    }
}
bool close(float a,float b) {return std::abs(a-b)<.002f;}
void run(Battle& b,int frames) {
    for(int i=0;i<frames;++i) b.step();
}
Battle setup() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    b.effects.clear();
    return b;
}
Vec3 lane(const Battle& b) {
    for(float x=-400;x<=200;x+=10) for(float z=-310;z<=350;z+=20) {
        const Vec3 p{x,0,z};
        if(b.traversable(p+Vec3{0,0,20},p-Vec3{0,0,110})) return p;
    }
    check(false,"open test lane");
    return {};
}
Unit make(Role role,int id,int team,Vec3 p) {
    const auto bp=spec(role);
    Unit u;
    u.id=id;
    u.role=role;
    u.team=team;
    u.pos=p;
    u.design=bp.design;
    u.kit=bp.kit;
    u.speed=bp.speed;
    u.range=bp.range;
    u.hp=u.maxHp=bp.hp;
    if(mobility(u)==Mobility::Air) u.pos.y=24.f;
    return u;
}

void actualLoss() {
    auto b=setup();
    const auto p=lane(b);
    b.units={make(Role::Minelayer,501,0,p),make(Role::Minelayer,502,0,p+Vec3{0,0,12}),
             make(Role::Minelayer,503,1,p-Vec3{0,0,28})};
    b.units.back().hp=200;
    b.dealDamage(501,0,503,300);
    b.dealDamage(502,0,503,100);
    b.dealDamage(-1,0,503,100);
    b.step();
    check(!b.find(503) && close(b.find(501)->damageDealt,120) &&
          close(b.find(502)->damageDealt,40),"simultaneous overkill shares actual HP with defensive fire");

    auto depot=std::find_if(b.city.begin(),b.city.end(),[](const CitySite& site){return site.depot;});
    check(depot!=b.city.end() && depot->owner==-1,"neutral depot");
    const int id=cityTargetBase+int(depot-b.city.begin());
    b.dealDamage(501,0,id,75);
    b.dealDamage(501,0,502,200);
    b.step();
    check(close(b.find(501)->damageDealt,120) && b.find(502)->hp==b.find(502)->maxHp &&
          depot->hp==depot->maxHp-75,"neutral collateral and friendlies earn nothing");
    depot->owner=1;
    b.dealDamage(501,0,id,80);
    b.step();
    check(close(b.find(501)->damageDealt,200),"hostile captured post counts as an enemy building");

    auto teams=setup();
    teams.reset(Arena::Pier,preset(4,2));
    teams.autoplay={};
    teams.units={make(Role::Tank,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,20})};
    teams.dealDamage(501,0,502,1000);
    teams.step();
    check(teams.find(501)->damageDealt==0 && teams.find(502)->hp==teams.find(502)->maxHp,"allied armies");
}

void ranks() {
    auto b=setup();
    const auto p=lane(b);
    const int hq=b.buildings[1].id;
    b.units={make(Role::Tank,501,0,p)};
    b.units[0].hp=625;
    auto hit=[&](float damage,int stars,float health) {
        b.dealDamage(501,0,hq,damage);
        b.step();
        const auto& u=*b.find(501);
        check(u.stars==stars && close(u.maxHp,health) && close(u.hp,health*.5f) &&
              close(firepower(u),1.f+.10f*stars),"rank bonuses preserve damage fraction and do not compound");
    };
    // Check both sides of each cumulative damage threshold.
    hit(1999,0,1250);
    hit(1,1,1375);
    hit(3999,1,1375);
    hit(1,2,1500);
    hit(5999,2,1500);
    hit(1,3,1625);
    hit(500,3,1625);
    b.units.push_back(make(Role::Minelayer,502,1,p-Vec3{0,0,30}));
    b.updateSight();
    check(b.attack({501},502),"veteran line tank attack");
    b.step();
    check(close(b.find(501)->damageDealt,12630) && close(b.find(502)->maxHp-b.find(502)->hp,130),
          "three-star cannon deals 130 actual damage");
    b.units.push_back(make(Role::GunnerBot,503,0,p+Vec3{0,0,16}));
    b.buildings[1].hp=b.buildings[1].maxHp;
    b.dealDamage(503,0,hq,4000);
    b.dealDamage(502,1,503,b.find(503)->maxHp);
    b.step();
    check(!b.find(503),"earning a promotion cannot cancel lethal incoming fire");
}

void laserVolley() {
    for(float hp:{1250.f,25.f}) {
        auto b=setup();
        const auto p=lane(b);
        b.units={make(Role::Marksman,501,0,p),make(Role::Tank,502,1,p-Vec3{0,0,44})};
        b.units[0].ready[2]=1000;
        b.units[1].hp=hp;
        b.updateSight();
        check(b.attack({501},502),"twin laser attack");
        b.step();
        int beams=0,flashes=0;
        float loss=0;
        for(const auto& e:b.effects) if(e.kind==Fx::Laser && e.team==0) {
            check(e.shooter==502 && e.duration>e.laserBeamTime(),"impact outlasts its beam");
            ++beams;
            if(e.shotPower>0) ++flashes;
            loss+=e.shotPower;
        }
        check(beams==2 && flashes==1 && close(loss,std::min(hp,40.f)) &&
              close(loss,b.find(501)->damageDealt),"one laser flash reports actual HP lost, including overkill");
    }
}

void sharedLaserVolley() {
    // The same two players may fire together in a 2v2 or compete in an FFA.
    for(int allianceSize:{2,1}) {
        Battle b;
        b.reset(Arena::Pier,preset(4,allianceSize));
        b.autoplay={};
        b.effects.clear();
        const auto p=lane(b);
        b.units={make(Role::LaserBot,501,0,p),make(Role::LaserBot,502,1,p+Vec3{0,0,9}),
                 make(Role::Tank,503,2,p-Vec3{0,0,24})};
        for(int i=0;i<2;++i) b.units[i].focus=b.units[i].target=503;
        b.updateSight();
        b.step();
        int beams=0,flashes=0;
        float friendly=0;
        for(const auto& e:b.effects) if(e.kind==Fx::Laser && e.shooter==503) {
            ++beams;
            if(e.shotPower>0) ++flashes;
            if(b.allied(0,e.team)) friendly+=e.shotPower;
        }
        check(beams==2 && flashes==2/allianceSize && close(friendly,52.f*allianceSize),
              "one visible laser total per alliance without enemy damage");
        check(close(b.find(503)->maxHp-b.find(503)->hp,104.f) &&
              close(b.find(501)->damageDealt,52.f) && close(b.find(502)->damageDealt,52.f),
              "sharing a laser flash does not share individual experience");
    }
}

void wildlifeLaserVolley() {
    for(bool shell:{false,true}) {
        auto b=setup();
        const auto p=lane(b);
        b.units={make(Role::LaserBot,501,0,p),make(Role::LaserBot,502,0,p+Vec3{0,0,9})};
        Animal deer;
        deer.kind=AnimalKind::Deer;
        deer.hp=deer.stats().hp;
        deer.pos=deer.home=onGround(b.ground(),p-Vec3{0,0,24});
        b.wildlife={deer};
        b.updateSight();
        check(b.attack({501,502},animalTargetBase),"focus lasers on a deer");
        // Detonate above the surface. The 0.4 m falloff leaves 176 damage.
        if(shell) b.effects.push_back({Fx::Shell,p,deer.pos+Vec3{0,.4f,0},0,0,.01f,Role::Artillery});
        b.step();
        float loss=0;
        for(const auto& e:b.effects) if(e.kind==Fx::Laser && e.shooter==animalTargetBase)
            loss+=e.shotPower;
        const auto& a=b.wildlife.front();
        check(a.hp==0 && a.incoming==0 && a.deathTick==b.ticks && a.pos==deer.pos,
              "a fatal volley stops wildlife on the impact tick");
        check(close(loss,deer.hp*104.f/(104.f+(shell?176.f:0.f))) &&
              b.find(501)->damageDealt==0 && b.find(502)->damageDealt==0,
              "wildlife laser flash reports its share of actual HP lost without experience");
    }
}

void weapons() {
    constexpr struct {Role role; Fx effect; int cooldown; float damage,wallDamage;} shots[]={
        {Role::Tank,Fx::Cannon,65,100.f,100.f},
        {Role::Rifleman,Fx::Bullet,12,9.f,1.35f},
        {Role::Rocketeer,Fx::Rocket,90,108.f,108.f},
        {Role::GunnerBot,Fx::Bullet,15,22.f,3.3f},
        {Role::LaserBot,Fx::Laser,36,52.f,52.f}
    };
    for(auto [role,effect,cooldown,damage,wallDamage]:shots) {
        auto b=setup();
        const Vec3 p=lane(b);
        b.units={make(role,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,36})};
        b.updateSight();
        check(canAttackAir(b.units[0])==(role==Role::Rocketeer) && b.attack({501},502),
              "only the rocketeer has anti-air capability in this group");
        b.step();
        check(!b.effects.empty() && b.effects.front().kind==effect,"direct fire effect matches weapon");
        run(b,cooldown-1);
        check(close(b.find(501)->damageDealt,damage),"base shot damage and cooldown");
        b.step();
        check(close(b.find(501)->damageDealt,2.f*damage),"second shot at expected tick");

        // Build a real wall, then stage it and the shooter on the test lane.
        bool placed=false;
        for(int z=-40;z<=40 && !placed;z+=10) for(int x=-40;x<=40 && !placed;x+=10)
            placed=b.build(Structure::Wall,b.bases[1]+Vec3{float(x),0,float(z)},1);
        check(placed,"enemy wall construction");
        auto& wall=b.buildings.back();
        check(wall.team==1,"wall ownership");
        wall.progress=1;
        wall.pos=p-Vec3{0,0,32};
        wall.hp=wall.maxHp=spec(Structure::Wall).hp;
        b.units={make(role,501,0,p)};
        b.updateSight();
        check(b.attack({501},wall.id),"attack wall");
        b.step();
        check(close(wall.maxHp-wall.hp,wallDamage) && close(b.find(501)->damageDealt,wallDamage),
              "walls resist bullets and award only effective damage");
    }
}

void sonicColumn() {
    auto b=setup();
    const auto p=lane(b);
    b.units={make(Role::Resonator,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,20}),
             make(Role::Minelayer,503,1,p-Vec3{0,0,33}),make(Role::Minelayer,504,1,p-Vec3{0,0,46}),
             make(Role::Minelayer,505,1,p-Vec3{0,0,59}),make(Role::Minelayer,506,0,p-Vec3{0,0,11}),
             make(Role::Helicopter,507,1,p-Vec3{0,0,28}),make(Role::Minelayer,508,1,p-Vec3{13,0,39})};
    for(auto& u:b.units) if(u.id!=501) u.range=0;
    b.updateSight();
    check(b.attack({501},502),"sonic attack order");
    run(b,10);
    check(close(b.find(501)->damageDealt,0) && b.find(501)->ready[0]>175,"charge before first hit");
    run(b,8);
    check(close(b.find(501)->damageDealt,210) && close(b.find(503)->hp,b.find(503)->maxHp),"sonic travel time");
    run(b,50);
    for(int id=502;id<=508;++id) {
        const auto* v=b.find(id);
        check(v && close(v->maxHp-v->hp,id<=504?sonicDamage[id-502]:0.f),"attenuation, cap and exclusions");
    }
    check(close(b.find(501)->damageDealt,450),"one damage credit per sonic contact");
    // A unit which leaves the lane after release must be able to dodge.
    b=setup();
    b.units={make(Role::Resonator,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,37})};
    b.updateSight();
    check(b.attack({501},502),"aim at mobile target");
    run(b,10);
    b.units[1].pos.x+=14;
    run(b,45);
    check(close(b.find(502)->hp,b.find(502)->maxHp),"sonic front must not home");
    b=setup();
    b.units={make(Role::Resonator,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,20})};
    b.units[1].hp=50;
    b.updateSight();
    check(b.attack({501},502),"aim at damaged target");
    run(b,20);
    const auto hit=std::find_if(b.effects.begin(),b.effects.end(),[](auto& e){return e.kind==Fx::Resonance;});
    check(hit!=b.effects.end() && hit->shooter==502 && close(hit->shotPower,50) &&
          close(b.find(501)->damageDealt,50),"show actual sonic damage without overkill");
}
void specialists() {
    auto b=setup();
    const auto p=lane(b);
    for(auto role:{Role::Rifleman,Role::Rocketeer,Role::Engineer,Role::Medic,Role::Grenadier}) {
        auto v=make(role,502,1,p);
        check(!validArcTarget(&v,b.ticks),"all human infantry are immune");
    }
    for(auto role:{Role::Tank,Role::GunnerBot,Role::FlameBot,Role::LaserBot,Role::Helicopter,Role::Gunboat}) {
        b=setup();
        b.units={make(Role::Tempest,501,0,p),make(role,502,1,p-Vec3{0,0,35}),
                 make(Role::Rifleman,503,1,p-Vec3{0,0,15})};
        b.units[2].range=0;
        b.units[1].ready.fill(40);
        b.updateSight();
        check(!b.attack({501},503) && b.attack({501},502),"arc excludes humans, accepts machines");
        run(b,20);
        auto& v=b.units[1];
        const int end=v.stunnedUntil;
        check(v.stunned(b.ticks) && close(v.maxHp-v.hp,65) && !b.units[2].stunned(b.ticks),"arc stuns one machine");
        const auto start=v.pos;
        v.path={start-Vec3{0,0,11}};
        v.waypoint=start;
        v.yaw=3.14159265f;
        run(b,end-b.ticks-1);
        check(v.pos==start && close(b.units[0].hp,b.units[0].maxHp),"no driving or firing while stunned");
        check(!b.attack({501},502),"no stacked shock");
        b.step();
        check(!v.stunned(b.ticks) && v.insulated(b.ticks) && !b.attack({501},502),"recovery window");
        check(!v.insulated(end+recoveryTicks),"recovery expires");
        if(role==Role::Tank) {
            run(b,10);
            check(v.pos!=start,"resume previous route");
        }
    }
    b=setup();
    b.units={make(Role::Crucible,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,49}),
             make(Role::Minelayer,503,0,p-Vec3{0,0,38}),make(Role::Helicopter,504,1,p-Vec3{0,0,49})};
    b.units.back().range=0;
    b.updateSight();
    check(b.attack({501},502),"crucible attack");
    run(b,20);
    check(close(b.units[1].hp,b.units[1].maxHp),"no damage during flight");
    run(b,70);
    const float hp=b.units[1].hp;
    check(close(hp,b.units[1].maxHp-165),"crucible impact");
    auto escaped=b;
    escaped.units[1].pos=p-Vec3{0,0,71};
    run(escaped,180);
    check(close(escaped.units[1].hp,hp),"leaving the melt stops further damage");
    run(b,180);
    check(close(hp-b.units[1].hp,6*32.f),"six thermal pulses");
    check(close(b.units[2].hp,b.units[2].maxHp) && close(b.units[3].hp,b.units[3].maxHp),"no allied or air burns");
    check(std::none_of(b.effects.begin(),b.effects.end(),[](auto& e){return e.kind==Fx::Slag;}),"slag cooled");
    b=setup();
    Vec3 water{};
    for(int x=-400;x<=400 && waterDepth(b.ground(),water)<=0;x+=10) water.x=float(x);
    check(waterDepth(b.ground(),water)>0,"open water for quenching test");
    b.effects={{Fx::Shell,water+Vec3{0,1,0},water,0,0,.01f,Role::Crucible}};
    b.step();
    check(!b.effects.empty() && b.effects.front().kind==Fx::Explosion,"no burning field on water");
}
void areaWeapons() {
    auto b=setup();
    const auto p=lane(b);
    b.units={make(Role::FlameTank,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,26}),
             make(Role::Rifleman,503,1,p-Vec3{0,0,16})};
    b.units[2].range=0;
    b.updateSight();
    check(b.attack({501},502),"flame attack");
    b.step();
    check(close(b.find(501)->damageDealt,81) && close(b.find(502)->maxHp-b.find(502)->hp,39) &&
          close(b.find(503)->maxHp-b.find(503)->hp,42),"flame jet and incidental burn both credited");

    b.units={make(Role::FlameBot,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,22}),
             make(Role::Rifleman,503,1,p-Vec3{0,0,14})};
    b.units[2].range=0;
    b.effects.clear();
    b.updateSight();
    check(b.attack({501},502),"flame bot attack");
    b.step();
    check(!b.effects.empty() && b.effects.front().kind==Fx::Flame,"flame bot projects a fire jet");
    run(b,23);
    check(close(b.find(501)->damageDealt,81),"flame bot cone and cooldown");
    b.step();
    check(close(b.find(501)->damageDealt,162),"flame bot repeats at 24 ticks");

    b.units={make(Role::Artillery,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,73}),
             make(Role::Minelayer,503,1,p-Vec3{0,0,85})};
    b.effects.clear();
    b.updateSight();
    check(b.attack({501},502),"artillery attack");
    b.step();
    check(b.effects.size()==1 && b.effects[0].kind==Fx::Shell && b.effects[0].shooter==501 &&
          b.find(501)->damageDealt==0,"launch alone earns nothing");
    b.dealDamage(501,0,b.buildings[1].id,2000);
    run(b,120);
    const float direct=b.find(502)->maxHp-b.find(502)->hp;
    const float splash=b.find(503)->maxHp-b.find(503)->hp;
    check(b.find(501)->stars==1 && close(direct,176.f) && splash>0 &&
          close(b.find(501)->damageDealt,2000+direct+splash),
          "launch power survives promotion in flight and every enemy splash counts");

    b.units={make(Role::Helicopter,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,10})};
    b.effects.clear();
    auto& aircraft=b.units[0];
    aircraft.design.left=2;
    aircraft.bombs=1;
    aircraft.range=13;
    b.updateSight();
    check(b.attack({501},502),"bombing order");
    run(b,40);
    check(b.find(501)->damageDealt>200 &&
          close(b.find(501)->damageDealt,b.find(502)->maxHp-b.find(502)->hp),"delayed bomb credit");
}

void mineCredit() {
    auto b=setup();
    const auto p=lane(b);
    b.units={make(Role::Minelayer,501,0,p)};
    check(!b.layMines({501}),"arm mine");
    b.units[0].pos=p-Vec3{0,0,45};
    b.units.push_back(make(Role::Minelayer,502,1,p));
    // The first mine was planted before promotion. The second earns star two.
    b.dealDamage(501,0,b.buildings[1].id,4110);
    run(b,2*tickRate);
    check(b.mines.empty() && b.find(501)->stars==1 && close(b.find(501)->damageDealt,5010.f) &&
          close(b.find(502)->maxHp-b.find(502)->hp,900),"mine uses firepower at planting");
    run(b,mineReload);
    b.units[0].pos=p-Vec3{0,0,28};
    check(!b.layMines({501}),"new veteran mine");
    b.units[0].pos=p;
    b.units[1].pos=p-Vec3{0,0,28};
    b.units[1].hp=b.units[1].maxHp;
    run(b,2*tickRate);
    check(close(b.find(501)->damageDealt,6000.f) && b.find(501)->stars==2 &&
          close(b.find(502)->maxHp-b.find(502)->hp,990),"mine damage contributes to next rank");
}

void storedVeteran() {
    auto b=setup();
    const auto p=lane(b);
    b.units={make(Role::APC,501,0,p),make(Role::Minelayer,502,1,p-Vec3{0,0,60})};
    auto& craft=b.units[0];
    // Hold a rocketeer in a transport when a delayed attack
    // lands. Its experience belongs to the original ID, not to the carrier.
    craft.passengers.push_back(make(Role::Rocketeer,503,0,p));
    craft.passengers.front().damageDealt=1400;
    b.dealDamage(503,0,502,600);
    b.step();
    check(b.find(501)->damageDealt==0 && !b.find(503) && b.find(501)->passengers.front().stars==1 &&
          close(b.find(501)->passengers.front().damageDealt,2000),"airborne or embarked source keeps credit");

    b=setup();
    b.units.push_back(make(Role::Brawler,501,0,b.bases[0]-Vec3{0,0,35}));
    b.dealDamage(501,0,b.buildings[1].id,12100);
    b.step();
    bool placed=false;
    for(int z=-45;z<=45 && !placed;z+=10) for(int x=-85;x<=85 && !placed;x+=10)
        placed=b.build(Structure::Repair,b.bases[0]+Vec3{float(x),0,float(z)});
    check(placed,"place refit workshop");
    run(b,8*tickRate);
    const auto health=b.find(501)->maxHp;
    check(!b.refit(501,{2,1,1,0,0},"Veteran"),"start refit");
    run(b,35*tickRate);
    const auto* u=b.find(501);
    check(u && u->role==Role::Custom && u->stars==3 && close(u->damageDealt,12100) &&
          close(health,u->maxHp) && close(health,spec(Role::Brawler).hp*1.3f),"refit preserves all three stars");
}
}
int main() {
    actualLoss();
    ranks();
    laserVolley();
    sharedLaserVolley();
    wildlifeLaserVolley();
    weapons();
    sonicColumn();
    specialists();
    areaWeapons();
    mineCredit();
    storedVeteran();
    std::puts("Veterancy, real damage, indirect weapons, wall armor and refit continuity passed.");
}
