#include "developed.hpp"
#include "battery.hpp"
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
        if (u.role==Role::Carrier) {
            check(mobility(u)==Mobility::Air && b.passable(u.pos,Mobility::Air) &&
                  u.pos.y>8 && u.pos.y<50,"carrier flight envelope");
        } else if (u.onPad) {
            const auto* pad=b.building(u.repairPad);
            check(pad && pad->type==Structure::Repair && pad->progress==1 && pad->team==u.team &&
                  std::hypot(pad->pos.x-u.pos.x,pad->pos.z-u.pos.z)<21,"unit in assigned workshop");
        } else if (mobility(u)!=Mobility::Air) {
            check(b.passable(u.pos,mobility(u)),"units clear of cover");
            check(std::abs(titan::groundHeight(b.arena,u.pos)-u.pos.y)<.001f,"ground contact");
        } else check(u.pos.y==24,"aircraft altitude");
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
    developed(b,arena);
    b.autoplay={false,false};
}
int construct(Battle& b,Structure type) {
    if(type==Structure::Shipyard) {
        for(auto p:b.berths()) if(b.build(type,p)) return b.buildings.back().id;
        return -1;
    }
    for (int z=-44;z<=24;z+=2) for (int x=-90;x<=90;x+=2) {
        Vec3 pos=b.bases[0]+Vec3{float(x),0,float(z)};
        if (b.build(type,pos)) return b.buildings.back().id;
    }
    return -1;
}
int complete(Battle& b,Structure type) {
    const int id=construct(b,type);
    check(id>=0,"prerequisite site");
    run(b,int(spec(type).buildTime));
    check(b.building(id) && b.building(id)->progress==1.f,"prerequisite ready");
    return id;
}
void openings(Arena arena) {
    Battle b;
    idle(b,arena);
    check(b.count(0)==7 && b.count(1)==7 && b.fields.size()==24*40,"developed yard assets");
    check(titan::kLimit==600 && length(b.bases[1]-b.bases[0])>900,"large battlefield and base separation");
    check(titan::layoutFor(arena).size()==144,"cover across all sectors");
    for(const auto& f:b.fields)
        check(b.passable(f.pos,Mobility::Land),"all mineral fields have a dry collection point");
    check(b.relays.size()==5 && b.relays.back().pos.x-b.relays.front().pos.x>600,"inland and coastal drills");
    for(const auto& r:b.relays) {
        // The mast occupies the center. Check both landward capture positions.
        for(float dz:{-12.f,12.f})
            check(b.passable(r.pos+Vec3{0,0,dz},Mobility::Land),"every drill has a dry approach");
    }
    for (int t:{0,1}) {
        for (auto type:{Structure::HQ,Structure::Factory,Structure::Refinery,Structure::Power})
            check(site(b,type,t)>0,"developed yard infrastructure");
        check(b.power[t]==120 && b.demand[t]==55,"developed yard power");
    }
    valid(b);
    run(b,30);
    std::printf("  Yard minerals %d / %d\n",b.credits[0]-1400,b.credits[1]-1400);
    check(b.credits[0]>1400 && b.credits[1]>1400,"both harvesters deliver");
    valid(b);
    idle(b,arena);
    b.settings.victory=VictoryRule::Headquarters;
    std::erase_if(b.units,[](const Unit& u){return u.team==1;});
    std::vector<int> attackers;
    for (const auto& u:b.units) if (isVehicle(u.role)) attackers.push_back(u.id);
    check(!b.attack(attackers,site(b,Structure::HQ,1)),"no attack order on unexplored HQ");
    check(!b.move(attackers,b.bases[1],true),"scout the enemy starting site");
    run(b,240);
    check(b.winner==0,"player can path to and destroy unguarded HQ");
    const auto ticks=b.ticks;
    b.step();
    check(b.ticks==ticks && !b.produce(Role::Brawler),"victory freezes simulation");
    b.reset(arena);
    run(b,450);
    std::printf("  Idle: %.1f s winner %d, survivors %d / %d\n",b.time,b.winner,b.count(0),b.count(1));
    check(b.time>60 && b.winner==1,"unopposed AI destroys HQ after preparation");
    valid(b);
    // Both sides use the full production and naval strategy.
    auto options=preset(2);
    options.difficulty.fill(Difficulty::Hard);
    b.reset(arena,options);
    b.autoplay[0]=true;
    bool sailed[2]{};
    // An active mirror siege can run past 25 minutes. Require recent
    // combat at that checkpoint and still require an outright win by 30.
    int kills=0;
    for (int i=0;i<1800*tickRate && b.winner<0;++i) {
        b.step();
        if(i==1380*tickRate) kills=b.stats[0].kills+b.stats[1].kills;
        if(i==1500*tickRate && b.winner<0)
            check(b.stats[0].kills+b.stats[1].kills>kills,"late assault stalled before 25 minutes");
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
    constexpr int health[]={13000,3600,5400,3200,6200,2500,2600,3500,4900,3800,4600,7100,3500,
                            1350,1750,1500,1450,1800,4200,2600,2900,4700,3700,2100,1150,1700,900,6300,2100,1550};
    static_assert(std::size(health)==int(Structure::Count));
    for (int i=0;i<int(Structure::Count);++i) {
        Battle b;
        idle(b);
        const auto type=Structure(i);
        for(auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan})
            if(availableTo(side,type)) {b.settings.doctrine[0]=side;break;}
        if(type==Structure::LaserTower) complete(b,Structure::RelayPost);
        if(type==Structure::FieldBunker) {
            check(b.canBuild(type,b.bases[0]+Vec3{30,0,0})!=nullptr,"field bunkers require a truck");
            continue;
        }
        if(b.techIssue(type)) complete(b,Structure::Radar);
        if(b.techIssue(type)) complete(b,Structure::Tech);
        b.credits[0]=1400;
        const auto& bp=spec(type);
        check(!b.build(type,{0,0,titan::kLimit+10}),"out-of-bounds construction");
        check(!b.build(type,b.bases[0]),"occupied site");
        const int id=construct(b,type);
        check(id>=0 && b.credits[0]==1400-bp.cost,"site reserved and paid");
        check(b.building(id)->progress==0 && b.building(id)->maxHp==health[i] &&
              b.building(id)->hp==.2f*health[i],"construction starts at 20% of nominal health");
        run(b,int(bp.buildTime));
        check(b.building(id)->progress==1 && b.building(id)->hp==health[i],"building delivered at full health");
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
            b.settings.victory=VictoryRule::Headquarters;
            b.buildings[0].incoming=b.buildings[0].maxHp;
            b.step();
            check(b.winner<0 && b.bases[0]==b.building(id)->pos,"reserve HQ takes command");
            b.buildings.back().incoming=b.buildings.back().maxHp;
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
            // The flak gun can miss on its first shot.
            run(b,type==Structure::Flak?5:1);
            if(!found || b.units.empty() || b.units.front().hp==b.units.front().maxHp)
                std::fprintf(stderr,"Defense %s, power %d/%d, target %d\n",bp.name,b.demand[0],b.power[0],b.building(id)->target);
            check(found && !b.units.empty() && b.units.front().hp<b.units.front().maxHp,"automatic defensive gunfire");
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

void defenses(Arena arena) {
    for (auto type:{Structure::Turret,Structure::Cannon,Structure::Missile,Structure::FlameTurret}) {
        Battle b;
        idle(b,arena);
        auto enemy=b.units[13]; // A stationary, unarmed enemy Harvester.
        enemy.gathering=false;
        b.units.clear();
        const int radar=type==Structure::Missile?complete(b,Structure::Radar):-1;
        b.relays[1].owner=0;
        b.updateSight();
        // The eastern flank of Industrial B is a cliff. Exercise the
        // same build and firing distances on its open western flank.
        const float side=arena==Arena::Industrial?-18.f:18.f;
        const auto origin=snapBuild(Structure::Turret,b.relays[1].pos+Vec3{side,0,0});
        check(b.build(type,origin),"forward defense site");
        run(b,int(spec(type).buildTime));
        const int id=b.buildings.back().id;
        if(radar>=0) check(b.sell(radar),"completed batteries remain after Radar loss");
        const int damage=type==Structure::Cannon?180:type==Structure::Missile?210:type==Structure::FlameTurret?39:14;
        const Fx kind=type==Structure::Cannon?Fx::Cannon:type==Structure::Missile?Fx::Rocket:type==Structure::FlameTurret?Fx::Flame:Fx::Bullet;
        check(b.defenseRange(type)==spec(type).range && !b.defenseRange(Structure::HQ),"defense range");
        enemy.pos=titan::onGround(arena,origin+Vec3{0,0,22});
        check(b.passable(enemy.pos),"clear target site");
        {
            Battle powered=b;
            powered.units.push_back(enemy);
            powered.step();
            const auto* gun=powered.building(id);
            check(gun->target==enemy.id && gun->recoil==1,"acquire enemy without an order");
            check(powered.units.front().hp==enemy.hp-(type==Structure::Missile?0:damage),"first defensive hit or guided launch");
            auto pose=*gun;
            pose.recoil=0;
            const auto& shot=powered.effects.back();
            check(shot.kind==kind && length(shot.from-batteryMuzzle(pose,powered.ticks))<.001f &&
                  length(shot.to-centerOfUnit(enemy))<.001f,"shot connects actual muzzle and target");
            const float yaw=gun->yaw;
            powered.units.front().pos=titan::onGround(arena,origin+Vec3{3,0,22});
            powered.step();
            if(type==Structure::Missile) {
                check(powered.units.front().hp==enemy.hp && powered.effects.front().kind==Fx::Rocket &&
                      length(powered.effects.front().to-centerOfUnit(powered.units.front()))<.001f,
                      "missile follows the moving target before delivering damage");
                run(powered,1);
            }
            check(gun->yaw!=yaw && powered.units.front().hp==enemy.hp-damage,"tracking during reload");
        }
        {
            Battle backup=b;
            for(auto& s:backup.buildings) if(!s.team && s.type==Structure::Power) s.incoming=s.maxHp;
            backup.step();
            check(backup.power[0]<backup.demand[0],"defensive power deficit");
            backup.units.push_back(enemy);
            run(backup,4);
            check(backup.units.front().hp==enemy.hp && backup.building(id)->target<0,
                  "no target acquisition or fire on backup power");
            const int factory=site(backup,Structure::Factory);
            check(backup.togglePower(factory) && backup.togglePower(site(backup,Structure::Refinery)) &&
                  !backup.lowPower(),"shedding loads restores defenses");
            backup.step();
            const auto* gun=backup.building(id);
            check(gun->target==enemy.id && backup.units.front().hp==enemy.hp-(type==Structure::Missile?0:damage),
                  "defense resumes on the first powered tick");
            const float cooldown=gun->reload;
            check(backup.togglePower(factory) && backup.lowPower(),"cut power mid-reload");
            run(backup,4);
            check(backup.building(id)->target<0 && backup.building(id)->reload==cooldown &&
                  backup.units.front().hp==enemy.hp-damage,"power loss releases lock and pauses reload");
        }
        {
            Battle siege=b;
            siege.relays[1].owner=1;
            siege.updateSight();
            bool built=false;
            for(float z:{15.f,-15.f,25.f,-25.f}) for(float x:{-5.f,5.f,-15.f,15.f})
                if(!built) built=siege.build(Structure::Barracks,origin+Vec3{x,0,z},1);
            check(built,"hostile outpost");
            const auto target=siege.buildings.back().id;
            run(siege,8);
            check(siege.building(id)->target==target && siege.building(target)->hp<siege.building(target)->maxHp,
                  "defense attacks hostile structures when no unit is present");
        }
        if(arena!=Arena::Canyon) continue;
        {
            Battle air=b;
            Unit helicopter=enemy;
            helicopter.role=Role::Helicopter;
            helicopter.pos.y=24;
            air.units.push_back(helicopter);
            air.step();
            if(type==Structure::Missile) run(air,1);
            const int antiAir=type==Structure::Missile?390:0;
            check(air.units.front().hp==helicopter.hp-antiAir,"air target rules");
        }
        {
            Battle boundary=b;
            enemy.pos=origin+Vec3{0,0,spec(type).range};
            check(boundary.passable(enemy.pos),"open range boundary");
            boundary.units.push_back(enemy);
            boundary.step();
            if(type==Structure::Missile) run(boundary,1);
            check(boundary.units.front().hp==enemy.hp-damage,"inclusive weapon range");
        }
        {
            check(b.build(Structure::Radar,origin+Vec3{0,0,-20}),"build radar near defense");
            run(b,8);
            check(b.defenseRange(type)==spec(type).range+8,"powered defense range");
            enemy.pos=origin+Vec3{0,0,b.defenseRange(type)+1};
            b.units.push_back(enemy);
            run(b,1);
            check(b.units.front().hp==enemy.hp,"no shooting beyond radar range");
            b.units.front().pos.z-=1;
            run(b,1);
            check(b.units.front().hp<enemy.hp,"radar extends engagement range");
        }
    }
}

void alternateTarget() {
    Battle b;
    idle(b,Arena::Canyon);
    auto hidden=b.units[7],infantry=b.units[13];
    b.units.clear();
    b.relays[1].owner=0;
    b.updateSight();
    const auto origin=snapBuild(Structure::Turret,b.relays[1].pos+Vec3{18,0,0});
    check(b.build(Structure::Turret,origin),"machine gun emplacement");
    const int id=b.buildings.back().id;
    check(b.build(Structure::Power,origin+Vec3{0,0,20}),"power plant blocks sight");
    run(b,8);
    hidden.pos=origin+Vec3{0,0,40};
    infantry.pos=origin+Vec3{42,0,0};
    infantry.role=Role::Rifleman;
    infantry.gathering=false;
    check(b.passable(hidden.pos) && b.passable(infantry.pos),"alternate target locations");
    b.units={hidden,infantry};
    run(b,1);
    check(b.units[0].hp==hidden.hp && b.units[1].hp==infantry.hp-8*30 &&
          b.building(id)->target==infantry.id,"nearer blocked target does not prevent visible infantry fire");
}

void production() {
    Battle b;
    idle(b);
    const int factory=site(b,Structure::Factory);
    complete(b,Structure::Radar);
    complete(b,Structure::Tech);
    b.credits[0]=114;
    check(!b.produce(Role::Flanker) && b.credits[0]==114 && b.queue[0].empty(),"Flanker requires 115 credits");
    b.credits[0]=115;
    check(b.produce(Role::Flanker) && b.credits[0]==0 && b.cancel(factory) && b.credits[0]==115,
          "charge and refund the full Flanker price");
    b.credits[0]=1400;
    const auto armed=b;
    const Design d{3,1,1,0,1};
    check(!b.produce(Role::Custom,0,{5,0,0,0,0}),"bad design rejected");
    check(b.produce(Role::Custom,0,d),"custom production");
    check(b.produce(Role::Flanker) && b.cancel(factory),"cancel last job");
    check(b.credits[0]==1400-spec(d).cost && b.queue[0].size()==1,"full refund");
    run(b,int(spec(d).buildTime));
    check(b.units.back().design==d && b.units.back().kit==spec(d).kit,"custom rig");
    check(b.units.back().range==spec(d).range && b.units.back().hp==spec(d).hp,"custom stats");
    for (int k=0;k<96;++k) {
        Design combination{k&3,(k>>2)&1,(k>>3)&1,(k>>4)&1,k>>5};
        const auto bp=spec(combination);
        check(bp.design==combination && bp.speed>0 && bp.cost>0,"all combinations");
        check(bp.kit.left==combination.left && bp.kit.right==combination.right &&
              bp.kit.secondary==(combination.roof==1),"mount identity");
        b=armed;
        check(b.produce(Role::Custom,0,combination,"Trial"),"factory accepts every design");
        check(b.credits[0]==1400-bp.cost,"design cost charged at order time");
        run(b,int(bp.buildTime));
        const auto& vehicle=b.units.back();
        check(b.queue[0].empty() && vehicle.role==Role::Custom && vehicle.design==combination &&
              vehicle.planName=="Trial" && vehicle.kit==bp.kit && vehicle.maxHp==bp.hp &&
              vehicle.range==bp.range && vehicle.speed==bp.speed,"delivered vehicle matches blueprint");
    }
    for (auto role:{Role::Rifleman,Role::Rocketeer,Role::Engineer,Role::Medic,Role::GunnerBot,
                    Role::FlameBot,Role::LaserBot,Role::Grenadier,Role::Harvester,Role::Gunboat,Role::Helicopter}) {
        idle(b);
        for(auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan})
            if(availableTo(side,role)) {b.settings.doctrine[0]=side;break;}
        const auto type=producer(role);
        if (type!=Structure::Factory) {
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
    for (int batch=0;batch<2;++batch) {
        for(int i=0;i<30;++i) check(b.produce(Role::Rifleman),"train another platoon");
        run(b,90);
    }
    check(b.count(0)>=60 && b.queue[0].empty(),"uncapped army");
    valid(b);
}

void technology() {
    Battle b;
    idle(b);
    b.units.clear();
    b.credits[0]=3000;
    const Design mobile{1,1,1,0,2};
    check(footprint(Structure::Reactor)==3 && b.techIssue(Structure::Reactor) &&
          b.techIssue(Structure::Jammer) && b.techIssue(Structure::Tech) &&
          b.techIssue(Structure::Missile) && b.techIssue(Role::Artillery) &&
          b.techIssue(Role::Marksman) && b.techIssue(Role::Strider) && b.partIssue(mobile),
          "technology unavailable at deployment");
    check(!b.techIssue(Role::Flanker) && !b.techIssue(Role::Brawler) &&
          !b.partIssue(Design{3,1,1,0,0}) && !b.produce(Role::Custom,0,mobile),
          "basic parts usable and restricted orders rejected");
    const int radar=construct(b,Structure::Radar);
    run(b,5);
    check(radar>=0 && b.techIssue(Structure::Tech),"unfinished radar grants no access");
    run(b,3);
    check(!b.techIssue(Structure::Tech) && !b.techIssue(Structure::Missile) &&
          !b.techIssue(Role::Artillery) && !b.techIssue(Role::Marksman) &&
          b.techIssue(Role::Strider) && b.partIssue(mobile) && b.techIssue(Role::Artillery,1),
          "owned radar unlocks only first tier");
    complete(b,Structure::Tech);
    check(!b.techIssue(Role::Strider) && !b.partIssue(mobile) && !b.techIssue(Structure::Jammer) &&
          !b.techIssue(Structure::Reactor),"advanced unlocks");
    check(b.produce(Role::Custom,0,mobile,"Quiet") && b.produce(Role::Strider),"advanced jobs");
    const auto reactor=construct(b,Structure::Reactor);
    check(reactor>=0,"start advanced construction");
    const int funds=b.credits[0];
    run(b,2);
    const auto construction=b.building(reactor)->progress;
    const auto fraction=b.buildProgress(0);
    check(fraction>0 && b.togglePower(radar) && b.techIssue(Role::Custom,0,mobile),
          "disabled radar locks dependent plans");
    run(b,3);
    check(b.buildProgress(0)==fraction && b.credits[0]==funds &&
          b.building(reactor)->progress==construction,"no progress or double charge while locked");
    check(b.togglePower(radar),"restore radar");
    for(auto& site:b.buildings) if(site.type==Structure::Tech) site.incoming=site.hp;
    b.step();
    const float paused=b.buildProgress(0);
    run(b,17);
    check(b.techIssue(Structure::Reactor) && b.techIssue(Role::Strider) &&
          b.buildProgress(0)==paused && b.units.empty(),"destroyed center freezes queue");
    b.credits[0]=3000;
    complete(b,Structure::Tech);
    run(b,45);
    check(b.building(reactor)->progress==1 && b.power[0]==120+spec(Structure::Reactor).power,
          "reactor construction resumes and delivers power");
    check(b.queue[0].empty() && b.units.size()==2 && b.units[0].design==mobile &&
          b.units[0].planName=="Quiet" && b.units[1].role==Role::Strider &&
          b.units[1].hp>2*spec(Role::Brawler).hp,"queued orders survive prerequisite interruption");
}

void platforms() {
    Battle b;
    idle(b);
    b.units.clear();
    b.credits[0]=3000;
    complete(b,Structure::Shipyard);
    complete(b,Structure::Helipad);
    complete(b,Structure::Power);
    complete(b,Structure::Radar);
    complete(b,Structure::Tech);
    const auto yard=site(b,Structure::Shipyard);
    const auto pad=site(b,Structure::Helipad);
    b.credits[0]=3000;
    for(int platform:{1,2}) for(int frame:{0,1}) for(int module:{0,1,2}) {
        const Design d{frame,0,module,0,0,false,platform};
        const auto family=platform==1?Role::Gunboat:Role::Helicopter;
        const auto id=platform==1?yard:pad;
        auto sortie=b;
        check(!sortie.produce(Role::Custom,0,d) &&
              !sortie.produce(platform==1?Role::Helicopter:Role::Gunboat,0,d),
              "platform cannot bypass producer");
        const auto stats=spec(d);
        check(sortie.produce(family,0,d,"Atlas") && sortie.credits[0]==3000-stats.cost &&
              sortie.building(id)->queue.front().design==d,"modular production queue");
        check(sortie.saleValue(id)==spec(sortie.building(id)->type).cost/2+stats.cost,
              "sale includes custom platform cost");
        check(sortie.cancel(id) && sortie.credits[0]==3000,"platform order refund");
        check(sortie.produce(family,0,d,"Atlas"),"replace canceled job");
        run(sortie,int(stats.buildTime));
        check(sortie.units.size()==1,"platform delivery time");
        const auto& u=sortie.units[0];
        check(u.role==family && u.design==d && u.planName=="Atlas" && u.hp==stats.hp &&
              u.speed==stats.speed && u.range==stats.range &&
              mobility(u)==(platform==1?Mobility::Water:Mobility::Air) &&
              (u.bombs==3)==(platform==2 && module==2),"modular vehicle delivered as designed");
    }
    check(!validDesign({2,0,0,0,0,false,1}) && !validDesign({1,1,0,0,0,false,2}) &&
          !validDesign({0,0,5,0,0,false,1}) && !validDesign({0,0,2,0,0,true,2}),
          "reject illegal deck and airframe combinations");
    check(b.produce(Role::Corvette) && b.produce(Role::Bomber),"presets accepted");
    run(b,16);
    const auto ship=std::find_if(b.units.begin(),b.units.end(),[](const auto& u){return u.role==Role::Gunboat;});
    const auto plane=std::find_if(b.units.begin(),b.units.end(),bomber);
    check(ship!=b.units.end() && ship->design==spec(Role::Corvette).design && ship->range==78 &&
          plane!=b.units.end() && plane->role==Role::Helicopter &&
          plane->design==spec(Role::Bomber).design && !canAttackAir(*plane),
          "naval and aerial presets use their platform families");
    const auto target=site(b,Structure::HQ,1), id=plane->id;
    const auto enemy=b.building(target)->pos;
    plane->pos=enemy+Vec3{0,24,7};
    b.updateSight();
    check(b.attack({id},target),"bomber attack");
    run(b,2);
    const auto first=b.building(target)->hp;
    check(plane->recall && !plane->bombs && plane->returnTarget==target &&
          first==spec(Structure::HQ).hp-735,"three-bomb salvo then auto recall");
    auto lost=b;
    check(lost.togglePower(pad),"disable empty bomber's target pad");
    run(lost,2);
    check(lost.find(id)->recall && !lost.find(id)->bombs && lost.find(id)->path.empty(),
          "cannot rearm in mid-air at a disabled site");
    check(lost.togglePower(pad),"restore pad");
    lost.stop({id});
    run(lost,1);
    check(lost.find(id)->returnTarget==-1,"stop cancels bombing order");
    auto aborted=b;
    const int alternate=site(aborted,Structure::Refinery,1);
    check(aborted.attack({id},alternate) && aborted.find(id)->returnTarget==alternate,
          "new orders during recall change the next sortie");
    for(auto& site:aborted.buildings) if(site.id==alternate) site.incoming=site.hp;
    for(int i=0;i<70*tickRate && aborted.find(id)->recall;++i) aborted.step();
    check(aborted.find(id)->bombs==3 && aborted.find(id)->path.empty() &&
          aborted.find(id)->returnTarget<0 && aborted.find(id)->focus<0,
          "cancel the return sortie if the target has been destroyed");
    bool loaded=false;
    for(int i=0;i<136*tickRate && b.building(target)->hp==first;++i) {
        b.step();
        if(b.find(id)->bombs==3) {
            Vec3 delta=b.find(id)->pos-b.building(pad)->pos;
            delta.y=0;
            if(length(delta)<=12.1f) loaded=true;
        }
    }
    check(loaded && b.building(target)->hp<first,"rearm at helipad and resume attack through fog");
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
    const auto outpost=b.relays[1].pos+Vec3{18,0,0};
    check(b.canBuild(Structure::Barracks,outpost)!=nullptr,"no remote construction at neutral drill");
    b.units[0].pos=b.relays[1].pos+Vec3{0,0,12};
    run(b,6);
    check(b.relays[1].owner==0 && b.credits[0]>1400,"drill capture");
    check(!b.canBuild(Structure::Barracks,outpost),"held drill enables forward base");
    b.units[1].pos=b.relays[1].pos-Vec3{0,0,12};
    int before=b.credits[0];
    run(b,1);
    check(b.relays[1].contested && b.credits[0]==before+5,"drill income while contested");
    check(b.canBuild(Structure::Barracks,outpost)!=nullptr,"contest blocks new foothold");
    b.units.pop_back();
    run(b,1);
    check(b.build(Structure::Barracks,outpost),"deploy near captured site");
    run(b,8);
    b.relays[1].owner=1;
    b.updateSight();
    check(!b.canBuild(Structure::Silo,outpost+Vec3{18,0,0}),"completed outpost survives lost drill");
}

void recovery() {
    Battle b;
    idle(b);
    b.settings.difficulty[0]=Difficulty::Hard;
    for (auto& site:b.buildings) if (!site.team && site.type==Structure::Power) site.incoming=site.hp;
    b.step();
    b.autoplay[0]=true;
    run(b,8);
    int pending=0;
    for (const auto& site:b.buildings)
        if (!site.team && site.type==Structure::Power && site.progress<1) ++pending;
    check(pending==1 && b.power[0]==20,"AI pays once while replacement power is pending");
    run(b,2);
    check(b.power[0]==120,"generator supply only after completion");

    // The inflated HQ and Factory bounds leave 2.2 m of steering space.
    // One rifleman is pinned. The other has room for only half a step.
    idle(b);
    b.units.resize(2);
    for(auto& u:b.units) u.role=Role::Rifleman;
    b.units[0].pos=b.bases[0]+Vec3{18.95f,0,0};
    b.units[1].pos=b.bases[0]+Vec3{20.15f,0,0};
    b.step();
    check(b.units[1].pos.x>b.bases[0].x+21 && b.passable(b.units[1].pos),"keep a legal partial separation");

    idle(b);
    b.units={b.units[0],b.units[7]};
    const Vec3 edge{titan::kLimit-unitRadius-.05f,24,0};
    for (auto& u:b.units) {
        u.role=Role::Helicopter;
        u.pos=edge;
    }
    b.units[1].pos.z-=24;
    b.units[0].path={edge+Vec3{1,0,0}};
    b.updateSight();
    b.step();
    check(b.units[0].pos==edge && b.units[0].path.empty() && b.units[1].hp<b.units[1].maxHp,
          "rejected step still allows fire on the same tick");
}

void weaponObstacles() {
    Battle b;
    developed(b);
    const auto home=b.bases[0];
    b.units={b.units[0],b.units[7]};
    b.units[0].pos=home+Vec3{0,0,25};
    b.units[1].pos=home+Vec3{0,0,-25};
    BattleFixture::blockedShot(b);
    check(b.effects.empty() && !b.units[1].incoming,"blocked shot does no damage");
    check(!b.units[0].ready[0] && !b.units[0].ready[1] && !b.units[0].ready[2],
          "blocked guns and rack stay ready");
}
void buildingBlast() {
    for(Role role:{Role::Artillery,Role::Bastion,Role::Helicopter}) {
        Battle b;
        developed(b);
        const auto p=b.buildings[1].pos;
        b.units={b.units[7],b.units[8]};
        b.units[0].pos=p+Vec3{0,0,12};
        b.units[1].pos=p+Vec3{0,0,22};
        BattleFixture::impact(b,p+Vec3{0,6,0},role);
        check(b.buildings[1].incoming>0 && b.units[0].incoming>0 && !b.units[1].incoming,
              "building impact reaches nearby units with radial falloff");
    }
}
void artillery() {
    Battle b;
    idle(b);
    auto ground=b.units[7],flyer=b.units[8];
    flyer.role=Role::Helicopter;
    ground.pos={0,0,20};
    flyer.pos=ground.pos+Vec3{0,24,0};
    b.units={ground,flyer};
    const auto aim=centerOfUnit(flyer);
    b.effects.push_back({Fx::Shell,aim,aim,0,0,.01f});
    const auto* base=b.building(site(b,Structure::HQ,1));
    const auto above=base->pos+Vec3{0,32,0};
    b.effects.push_back({Fx::Shell,above,above,0,0,.01f});
    b.step();
    check(b.units[0].hp==ground.hp && b.units[1].hp<flyer.hp && base->hp==base->maxHp,
          "airburst respects vertical distance to vehicles and structures");

    auto sideHit=[&](int lasers,bool radar,float distance,bool building) {
        idle(b);
        const auto cannon=b.units[4],truck=b.units[13];
        b.units={cannon,truck};
        auto& gun=b.units.front();
        gun.kit.left=lasers>0;
        gun.kit.right=lasers>1;
        gun.ready[2]=tickRate;
        b.radar[0]=radar;
        const auto* hq=b.building(site(b,Structure::HQ,1));
        auto& victim=b.units.back();
        victim.gathering=false;
        victim.pos={0,0,20};
        const auto pos=building ? hq->pos+Vec3{0,0,spec(hq->type).half.z} : victim.pos;
        gun.pos=pos+Vec3{0,0,distance};
        check(!b.unitRange(victim) && b.unitRange(gun)==94+(radar?8:0),"only armed units gain Radar range");
        b.updateSight();
        check(b.attack({gun.id},building?hq->id:victim.id),"artillery attack accepted");
        b.step();
        return building ? hq->hp<hq->maxHp : victim.hp<truck.hp;
    };
    check(sideHit(0,false,39,true),"howitzer side weapons measure to the wall");
    check(!sideHit(0,false,46,false) && sideHit(0,true,46,false),"Radar reaches side guns");
    check(sideHit(1,false,47,false) && !sideHit(1,false,51,false) && sideHit(2,false,66,false),
          "artillery side range follows fitted weapons");

    idle(b);
    b.units={b.units[4],b.units[13]};
    b.units[0].pos=b.bases[0]+Vec3{0,0,75};
    b.units[1].pos=b.bases[0]-Vec3{0,0,19};
    b.units[1].gathering=false;
    b.updateSight();
    check(b.attack({b.units[0].id},b.units[1].id),"fire across HQ roof");
    b.step();
    const auto& shell=b.effects.back();
    const float flight=.8f+94.f/105.f;
    check(shell.kind==Fx::Shell && shell.duration<flight && shell.duration>0.f &&
          std::abs(shell.to.y-12.f)<.03f,"roof clips descending shell before its scheduled impact");
    Effect clear{Fx::Shell,shell.from,b.units[1].pos+Vec3{0,.4f,0},0,0,flight};
    check(length(clear.trajectory(.5f*shell.duration/flight)-shell.trajectory(.5f))<.001f,
          "obstructed flight keeps the original arc and speed");
}

void airDefense() {
    Battle b;
    idle(b);
    const auto ally=b.units[0],foe=b.units[7];
    auto duel=[&](Role role,Design d,bool allowed,Fx kind) {
        b.units={ally,foe};
        b.effects.clear();
        auto& gun=b.units[0];
        auto& drone=b.units[1];
        const auto bp=orderType(role,d);
        gun.role=role;
        gun.kit=bp.kit;
        gun.design=bp.design;
        gun.range=bp.range;
        gun.pos={0,role==Role::Helicopter?24.f:0.f,40};
        drone.role=Role::Helicopter; drone.range=0;
        drone.pos={0,24,20};
        b.updateSight();
        check(canAttackAir(gun)==allowed && b.attack({gun.id},drone.id)==allowed,
              "manual aircraft targeting by fitted weapon");
        // Even a stale lock must be revalidated after a loadout change.
        if(!allowed) gun.target=gun.focus=drone.id;
        b.step();
        check((drone.hp<foe.hp)==allowed && (gun.target==drone.id)==allowed,"automatic drone fire rules");
        for(const auto& e:b.effects)
            check(allowed && e.kind==kind,"no side guns, beams or shells against aircraft from land");
        if(isVehicle(role) && allowed)
            check(b.effects.size()==4 && drone.hp==foe.hp-124,"only the roof salvo fires at a drone");
    };
    for(auto role:{Role::Rifleman,Role::GunnerBot,Role::FlameBot,Role::LaserBot,
                   Role::FlameTank,Role::Gunboat,Role::Strider,Role::Artillery})
        duel(role,{},false,Fx::Bullet);
    for(auto role:{Role::Rocketeer,Role::Brawler,Role::Marksman,Role::Flanker})
        duel(role,{},true,Fx::Rocket);
    for(int deck:{0,1}) for(int payload:{0,1,2}) {
        duel(Role::Gunboat,{deck,0,payload,0,0,false,1},payload==1,Fx::Rocket);
        duel(Role::Helicopter,{deck,0,payload,0,0,false,2},payload!=2,payload?Fx::Laser:Fx::Bullet);
        duel(Role::Custom,{2,deck,1,1,payload},payload==0,Fx::Rocket);
    }
}
void orders() {
    Battle b;
    idle(b);
    check(!b.attack({b.units[6].id},b.units[7].id),"unarmed units reject an attack");
    b.units[7].role=Role::Helicopter;
    b.units[0].role=Role::FlameTank;
    b.units[7].pos=b.units[0].pos+Vec3{0,24,0};
    b.updateSight();
    check(!b.attack({b.units[0].id},b.units[7].id) &&
          b.attack({b.units[0].id,b.units[1].id},b.units[7].id),"only eligible units accept an air target");
    idle(b);
    check(!b.visible({-60,5,55},{-15,5,55}),"containers stop fire");
    check(b.visible({-60,15,55},{-15,15,55}),"fire clears low cover");
    b.units={b.units[3],b.units[7]};
    const int ally=b.units[0].id,enemy=b.units[1].id;
    b.units[0].pos={0,0,50};
    b.units[1].pos={0,0,20};
    b.updateSight();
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
    b.updateSight();
    b.attack({ally},enemy);
    b.step();
    check(b.find(ally)->path.size()>=2,"focus routes around cover");
    b.stop({ally});
    check(b.find(ally)->focus<0 && b.find(ally)->path.empty(),"stop");
    b.units[0].pos=b.bases[1]+Vec3{0,0,45};
    b.updateSight();
    b.attack({ally},site(b,Structure::HQ,1));
    b.step();
    check(b.find(ally)->focus==site(b,Structure::HQ,1),"attack building");
    idle(b);
    b.units={b.units[3],b.units[10]};
    b.units[0].pos={0,0,50};
    b.units[1].pos={0,0,20};
    b.units[0].hp=b.units[1].hp=30;
    b.updateSight();
    b.step();
    check(b.units.empty(),"simultaneous lethal hits");
    idle(b);
    b.units={b.units[4],b.units[7],b.units[9]};
    b.units[0].pos={0,0,80};
    b.units[1].pos={0,0,20};
    b.units[2].pos={11,0,20};
    b.updateSight();
    run(b,1);
    check(b.units[1].hp==b.units[1].maxHp,"shell waits for impact");
    run(b,1);
    check(b.units[1].hp<b.units[2].hp && b.units[2].hp<b.units[2].maxHp,"shell splash falloff");
    b.reset(Arena::Jungle);
    check(!b.visible({9,2,15},{9,2,65}),"terrain blocks low fire");
}
}

int main() {
    weaponObstacles();
    buildingBlast();
    for(int i=0;i<titan::arenaCount;++i) defenses(Arena(i));
    alternateTarget();
    technology();
    platforms();
    production();
    construction();
    resources();
    recovery();
    artillery();
    airDefense();
    orders();
    for (int i=0;i<titan::arenaCount;++i) {
        std::printf("%s\n",titan::arenaCodes[i].data());
        openings(Arena(i));
    }
    std::puts("Battle checks passed");
    return 0;
}
