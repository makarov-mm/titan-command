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
void wildlife() {
    Battle b;
    auto settings=preset(4);
    settings.wildlifeSeed=0xceb71011u;
    for(int m=0;m<titan::arenaCount;++m) {
        b.reset(Arena(m),settings);
        check(!b.wildlife.empty() && b.wildlife.size()<=wildlifeLimit,"bounded wildlife deployment");
        b.autoplay={};
        run(b,30);
        for(const auto& a:b.wildlife) {
            check(b.passable(a.pos,a.aquatic()?Mobility::Water:Mobility::Land),"species stays in habitat");
            if(a.predator()) for(int t=0;t<settings.players;++t)
                check(length(a.pos-b.bases[t])>80,"opening yards safe from wildlife");
        }
    }
    b.reset(Arena::Timberland,settings);
    const auto first=b.wildlife.front().pos;
    b.reset(Arena::Timberland,settings);
    check(first==b.wildlife.front().pos,"repeatable wildlife seed");
    ++settings.wildlifeSeed;
    b.reset(Arena::Timberland,settings);
    check(first!=b.wildlife.front().pos,"independent wildlife rolls");
    b.autoplay={};
    const auto tank=b.units[0];
    auto infantry=b.units[2];
    infantry.role=Role::Engineer;
    infantry.range=0;
    b.units={infantry};
    auto setAnimal=[&](AnimalKind kind,Vec3 p) {
        Animal a;
        a.kind=kind;
        a.hp=a.stats().hp;
        a.pos=a.home=onGround(b.ground(),p);
        a.decision=5000;
        b.wildlife={a};
        b.updateSight();
    };
    setAnimal(AnimalKind::Deer,infantry.pos-Vec3{0,0,6});
    const auto initial=length(b.wildlife.front().pos-infantry.pos);
    run(b,24);
    check(length(b.wildlife.front().pos-infantry.pos)>initial+1,"deer bolts from infantry");
    setAnimal(AnimalKind::Bear,infantry.pos-Vec3{0,0,3});
    run(b,5*tickRate);
    check(!b.find(infantry.id) && b.stats[0].lost==1 && !b.stats[1].kills,"bear can kill a lone soldier");
    b.units={tank};
    setAnimal(AnimalKind::PolarBear,tank.pos-Vec3{0,0,14});
    run(b,tickRate);
    check(b.wildlife.front().threat<0 && b.units[0].target<0,"wildlife and armor ignore each other");
    check(b.attack({tank.id},animalTargetBase),"explicit fire at wildlife");
    run(b,7*tickRate);
    check(b.wildlife.front().deathTick>0 && !b.attack({tank.id},animalTargetBase) &&
          b.units.front().damageDealt==0 && !b.stats[0].kills,"dead animal, no veteran farming");
    check(!b.attack({tank.id},animalTargetBase+wildlifeLimit),"reject invalid wildlife slot");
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

void factionOrders() {
    int valid=0;
    for(int drive=0;drive<7;++drive) for(int roof=0;roof<6;++roof)
        for(int bits=0;bits<8;++bits) {
            Design d{drive,bits&1,(bits>>1)&1,bits>>2,roof};
            check(validDesign(d)==(drive<4 || roof<3 || drive-4==roof-3),"cross-faction combination");
            if(!validDesign(d)) continue;
            const auto bp=spec(d);
            check(bp.design==d && bp.hp>0 && bp.cost>0 && bp.kit.drive<3,"design round trip");
            ++valid;
        }
    check(valid==288 && !validDesign({5,0,0,0,0,true}),"combat chassis catalog");
    for(auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        auto b=idle();
        b.settings.doctrine[0]=side;
        b.credits[0]=3000;
        const auto kit=signature(side);
        Unit bare;
        bare.design=kit;
        bare.design.roof=0;
        check(spec(bare.design).cost+refitCost(bare,kit)==spec(kit).cost+20,
              "signature roof costs its factory price plus labor");
        const auto type=factionBuilding(side);
        const auto other=Doctrine((int(side)+1)%3);
        check(!b.techIssue(type) && b.techIssue(factionBuilding(other)) && b.partIssue(kit),
              "only the right facility can be built");
        const int id=add(b,type);
        check(!b.partIssue(kit) && b.partIssue(signature(other)),"facility opens only its own plans");
        auto chassis=kit,mount=kit;
        chassis.roof=0;
        mount.drive=0;
        check(!b.partIssue(chassis) && !b.partIssue(mount),"independent parts");
        const int before=b.credits[0];
        check(b.produce(Role::Custom,0,kit) && b.credits[0]==before-spec(kit).cost,"paid signature unit");
        run(b,60);
        check(b.togglePower(id) && b.partIssue(chassis) && b.partIssue(mount),"offline site loses both parts");
        const auto progress=b.buildProgress(0);
        run(b,60);
        check(progress>0 && progress==b.buildProgress(0),"order pauses on losing site");
        check(b.togglePower(id),"enable facility");
        run(b,int(spec(kit).buildTime*tickRate));
        check(b.units.back().design==kit && b.units.back().role==Role::Custom &&
              !b.pending(Role::Custom,kit),"factory finishes the restored order");
        check(b.sell(id) && b.partIssue(kit) && b.units.back().design==kit,"fielded rig survives sale");
    }
}
void factionArsenals() {
    check(spec(Structure::WireWall).hp*2==spec(Structure::Wall).hp &&
          spec(Structure::WireWall).cost*2==spec(Structure::Wall).cost,"half-price wire wall");
    const auto& warden=spec(Role::Helicopter);
    const auto& rotor=spec(Role::Rotorcraft);
    check(warden.cost==rotor.cost && warden.hp==rotor.hp && warden.speed==rotor.speed &&
          warden.range==rotor.range && warden.buildTime==rotor.buildTime,"identical flight performance");
    for(auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        auto b=idle();
        b.settings.doctrine[0]=side;
        b.credits[0]=3000;
        check(b.techIssue(Structure::LaserTower),"laser tower needs a station");
        check(b.techIssue(specialistTank(side)),"specialist needs faction facility");
        check(b.techIssue(Structure::CounterBattery) && b.techIssue(Role::Listener),
              "both launch detectors require Radar");
        add(b,Structure::Power);
        add(b,Structure::Radar);
        check(!b.techIssue(Structure::CounterBattery) &&
              (!b.techIssue(Role::Listener))==(side!=Doctrine::Caravan),"counter-battery roster by faction");
        add(b,Structure::Tech);
        add(b,factionBuilding(side));
        for(auto role:{Role::Resonator,Role::Crucible,Role::Tempest})
            check((!b.techIssue(role))==(role==specialistTank(side)),"specialist faction and facility");
        add(b,Structure::Barracks);
        add(b,Structure::Helipad);
        b.credits[0]=3000;
        const auto berths=b.berths();
        check(!berths.empty() && b.build(Structure::Shipyard,berths.front()),"faction shipyard");
        run(b,int(spec(Structure::Shipyard).buildTime*tickRate));
        for(auto type:{Structure::Missile,Structure::Flak,Structure::RotaryBattery,Structure::LaserTower,
                       Structure::Wall,Structure::WireWall,Structure::Bunker,Structure::SandbagBunker,Structure::SteelBunker}) {
            const bool allowed=type==defenseFor(side) || type==wallFor(side) || type==fortFor(side) ||
                               (type==Structure::LaserTower && side==Doctrine::Standard);
            check(!b.techIssue(type)==allowed,"defense gates");
        }
        const auto tower=side==Doctrine::Standard?Structure::LaserTower:defenseFor(side);
        const int battery=add(b,tower);
        for(auto role:{Role::Tank,Role::Helicopter,Role::Gunboat}) {
            auto combat=b;
            Unit target;
            target.id=801;target.team=1;target.role=role;target.hp=target.maxHp=4000;
            target.pos=combat.building(battery)->pos+Vec3{-16,role==Role::Helicopter?24.f:0.f,0};
            combat.units={target};
            combat.updateSight();
            combat.step();
            const auto* gun=combat.building(battery);
            check(gun && gun->target==target.id && gun->reload==(side==Doctrine::Union?6:side==Doctrine::Caravan?120:42),
                  "defense locks air, water and ground with the faction firing interval");
            if(side==Doctrine::Standard) check(combat.units.front().hp==3900,"laser damages all three targets");
        }
        check(footprint(fortFor(side))==1 && b.seats(add(b,fortFor(side)))==5,"one-cell garrison");
        for(auto owner:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
            for(auto r:{specialistBot(owner),deployableFor(owner),escortFor(owner),aircraftFor(owner),heavyInfantry(owner)}) {
                const bool allowed=r==specialistBot(side) || r==deployableFor(side) || r==escortFor(side) ||
                                   r==aircraftFor(side) || r==heavyInfantry(side);
                check(!b.techIssue(r)==allowed,"production faction gates");
                if(!allowed) check(!b.produce(r),"cannot order another faction's stock unit");
            }
            const Design ship{0,0,navalWeapon(owner),0,0,false,1};
            auto legs=signature(owner);
            legs.roof=0;
            check(!b.partIssue(legs)==(side==owner) && !b.partIssue(ship)==(side==owner),
                  "individual parts restricted even on common platforms");
            if(side!=owner) check(!b.produce(Role::Custom,0,legs,"Imported") &&
                                !b.produce(Role::Gunboat,0,ship,"Imported"),"reject foreign saved plans");
        }
        b.credits[0]=3000;
        for(auto r:{specialistBot(side),deployableFor(side),escortFor(side),aircraftFor(side)})
            check(b.produce(r),"order faction roster");
        run(b,30*tickRate);
        auto delivered=[&](Role role,Design design) {
            return std::any_of(b.units.begin(),b.units.end(),[&](const Unit& u) {
                return u.team==0 && u.role==role && u.design==design;
            });
        };
        check(delivered(Role::Gunboat,spec(escortFor(side)).design) &&
              delivered(Role::Helicopter,warden.design) && delivered(deployableFor(side),spec(deployableFor(side)).design)
              && delivered(specialistBot(side),{}),"four production lines deliver their faction models");
    }
}
void factionField() {
    auto b=idle();
    b.units.clear();
    b.credits[0]=2000;
    // A clear two-lane stretch within walking distance of both test rigs.
    Vec3 p{};
    bool open=false;
    for(float x=-380;x<260 && !open;x+=10) for(float z=-380;z<300;z+=10) {
        p={x,0,z};
        if(b.traversable(p,p+Vec3{0,0,95}) && b.traversable(p+Vec3{0,0,80},p+Vec3{24,0,80}) &&
           b.passable(p+Vec3{15,0,0}) && b.passable(p+Vec3{0,0,26})) {open=true;break;}
    }
    check(open,"clear ground for field tests");
    {
        auto game=b;
        Unit grenadier,victim;
        grenadier.role=Role::Grenadier;
        grenadier.pos=onGround(game.arena,p);
        grenadier.id=700;
        victim.id=701;
        victim.team=1;
        victim.role=Role::Rifleman;
        victim.pos=onGround(game.arena,p+Vec3{0,0,40});
        game.units={grenadier,victim};
        Building obstacle;
        obstacle.pos=onGround(game.arena,p+Vec3{0,0,20});
        obstacle.id=702;
        obstacle.progress=1;
        obstacle.hp=1000;
        obstacle.type=Structure::Reactor;
        game.buildings.push_back(obstacle);
        BattleFixture::rebuildObstacles(game);
        check(!BattleFixture::firingLine(game,grenadier,victim),"tall cover blocks a grenade");
        game.buildings.back().type=Structure::Wall;
        BattleFixture::rebuildObstacles(game);
        check(BattleFixture::firingLine(game,grenadier,victim),"grenades clear low walls");
        const auto port=grenadier.pos+Vec3{0,4.25f,10};
        check(!game.visible(port,centerOfUnit(victim)),"concrete stops a low bunker shot");
        game.buildings.back().type=Structure::WireWall;
        BattleFixture::rebuildObstacles(game);
        check(game.visible(port,centerOfUnit(victim)),"a bunker can shoot over the wire");
    }
    {
        auto game=b;
        game.autoplay[0]=true;
        Unit scout;
        scout.role=Role::Surveyor;
        for(const auto& site:game.buildings) if(!site.team && site.type==Structure::Factory)
            scout.pos=site.pos+Vec3{0,0,site.yaw>1?21.f:-21.f};
        BattleFixture::siegeTick(game,scout);
        check(!scout.deploying && !scout.path.empty(),"Surveyor moves out of the launch lane");
        scout.pos=scout.path.back();
        scout.path.clear();
        BattleFixture::siegeTick(game,scout);
        check(scout.deploying,"Surveyor deploys after clearing the factory");
        Unit crane,patient;
        crane.role=Role::Custom;
        crane.design=signature(Doctrine::Caravan);
        crane.id=24;
        crane.pos=p;
        patient.id=25;
        patient.role=Role::Tank;
        patient.hp=500;
        patient.maxHp=1000;
        patient.pos=p+Vec3{0,0,12};
        patient.path={p+Vec3{0,0,50}};
        game.units={patient};
        game.ticks=0;
        BattleFixture::siegeTick(game,crane);
        check(!crane.deploying,"moving vehicles do not stop the crane");
        game.units.front().path.clear();
        BattleFixture::siegeTick(game,crane);
        check(crane.deploying,"stationary vehicles call the crane");
    }
    {
        auto game=b;
        game.settings.doctrine[0]=Doctrine::Caravan;
        const auto& flak=spec(Role::FlakBoat);
        const auto heavy=spec(Design{1,0,4,0,0,false,1});
        check(flak.range==78 && spec(flak.design).range==flak.range && heavy.range==flak.range &&
              heavy.hp>flak.hp && heavy.cost>flak.cost,"naval flak range and hull tradeoff");
        Unit boat,victim;
        boat.id=710;boat.role=Role::Gunboat;boat.design=flak.design;boat.pos={0,0,0};
        victim.id=711;victim.team=1;victim.role=Role::Tank;victim.pos={0,0,-50};
        boat.hp=victim.hp=1000;
        game.units={boat,victim};
        // Fire over open water. The hit roll is deterministic and can miss.
        for(auto& u:game.units) u.pos.x=550*titan::coasts[int(game.arena)].side;
        for(int i=0;i<20 && !game.units[1].incoming;++i) {
            BattleFixture::blockedShot(game);
            check(game.units[0].ready[0]==game.ticks+tickRate,"naval flak reload");
            game.ticks+=tickRate;
        }
        check(game.units[1].incoming==175,"flak against surface targets");
        const auto& grenadier=spec(Role::Grenadier);
        check(grenadier.hp==450 && grenadier.range==50,"grenadier stats");
        game.units[1].pos=onGround(game.arena,p);
        game.units[1].incoming=0;
        BattleFixture::impact(game,game.units[1].pos+Vec3{0,.4f,0},Role::Grenadier);
        check(std::abs(game.units[1].incoming-120.f)<.01f,"grenade falloff at ground impact");
        auto& flyer=game.units[1];
        flyer.incoming=0;
        flyer.role=Role::Helicopter;
        flyer.pos.y=24;
        for(auto role:{Role::Artillery,Role::Helicopter})
            BattleFixture::impact(game,flyer.pos-Vec3{0,6,0},role);
        check(!flyer.incoming,"rooftop blasts do not hit passing aircraft");
        game.effects.clear();
        Effect guided{Fx::Rocket,p,p,0,0,1,Role::Rocketeer,Structure::Missile};
        guided.shooter=flyer.id;
        game.effects.push_back(guided);
        auto away=flyer;
        game.units.pop_back();
        BattleFixture::effectsTick(game);
        check(game.effects.front().shooter<0,"missile loses a boarded target");
        game.units.push_back(away);
        BattleFixture::effectsTick(game);
        check(game.effects.front().shooter<0,"missile cannot reacquire after unloading");
    }
    auto rig=[&](Doctrine side,Vec3 at,int owner=0) {
        Unit u;
        u.team=owner;u.role=Role::Custom;
        u.id=500+int(b.units.size());
        const auto bp=spec(signature(side));
        u.design=bp.design;u.kit=bp.kit;
        u.range=bp.range;u.speed=bp.speed;u.hp=u.maxHp=bp.hp;
        u.pos=onGround(b.arena,at);u.stance=Stance::Hold;
        b.units.push_back(u);
    };
    {
        auto game=b;
        game.settings.doctrine[0]=Doctrine::Caravan;
        Unit truck;
        truck.id=720;truck.role=Role::Surveyor;truck.pos=onGround(game.arena,p);
        truck.hp=truck.maxHp=spec(truck.role).hp;
        game.units.push_back(truck);
        game.updateSight();
        const auto far=p+Vec3{0,0,215};
        Unit walker;
        walker.role=Role::Strider;
        const auto& bp=spec(walker.role);
        walker.id=721;walker.pos=truck.pos;walker.hp=walker.maxHp=bp.hp;
        walker.design=bp.design;walker.kit=bp.kit;walker.range=bp.range;
        check(game.unitRange(walker)==94,"packed Surveyor leaves the howitzer at normal range");
        check(!game.canSee(0,far) && game.toggleSiege({720}),"mobile radar packs its dish");
        run(game,siegeTicks+15);
        check(game.unitRange(walker)==140,"deployed Surveyor extends its own Striders");
        {
            auto shot=game;
            auto dish=game.units.front();
            auto second=dish;second.id=723;
            Unit target;
            target.team=1;target.id=722;target.role=Role::Tank;
            target.hp=target.maxHp=4000;
            target.pos=onGround(shot.arena,p+Vec3{0,0,50});
            shot.units={walker,target,dish,second};
            shot.radar[0]=true;
            check(shot.unitRange(walker)==148,"one dish bonus plus powered Radar");
            auto ally=walker;
            ally.team=1;
            shot.settings.doctrine[1]=Doctrine::Caravan;
            shot.settings.alliance[1]=0;
            check(shot.unitRange(ally)==94,"an ally shares vision only");
            shot.settings.alliance[1]=1;
            shot.effects.clear();
            BattleFixture::blockedShot(shot);
            check(shot.units[0].ready[2]==shot.ticks+4*tickRate,"guided howitzer reload");
            shot.units[2].hp=shot.units[3].hp=0;
            check(shot.unitRange(walker)==102 && std::any_of(shot.effects.begin(),shot.effects.end(),
                [](const Effect& e){return e.kind==Fx::Shell && e.shotPower==1.8f;}),
                "destroyed dishes leave launched shots intact");
        }
        check(game.canSee(0,far) && game.toggleSiege({720}),"deployed radar reveals distant terrain");
        run(game,siegeTicks+15);
        check(game.units.front().deployment==0 && game.unitRange(walker)==94,"packing the radar ends support");
    }
    {
        auto game=b;
        game.settings.doctrine[0]=Doctrine::Union;
        Unit launcher;
        launcher.id=721;launcher.role=Role::AtlasLauncher;launcher.pos=onGround(game.arena,p);
        const auto& bp=spec(launcher.role);
        launcher.kit=bp.kit;launcher.design=bp.design;launcher.range=bp.range;
        launcher.hp=launcher.maxHp=bp.hp;
        launcher.stance=Stance::Hold;
        game.units.push_back(launcher);
        Unit victim;
        victim.id=722;victim.team=1;victim.role=Role::RepairTruck;victim.hp=victim.maxHp=4000;
        victim.pos=onGround(game.arena,p+Vec3{0,0,80});
        game.units.push_back(victim);
        game.updateSight();
        run(game,tickRate);
        check(game.units[0].rearmTicks==0 && game.units[1].hp==4000 && game.toggleSiege({721}),
              "launcher cannot shoot folded");
        run(game,siegeTicks+tickRate);
        check(game.units[0].rearmTicks>0 && game.units[1].hp==4000,"single missile in flight");
        run(game,3*tickRate);
        check(game.units[1].hp<4000 && game.units[0].rearmTicks>0,"long range missile impact");
        game.units[1].pos=onGround(game.arena,p+Vec3{0,0,26});
        const float hp=game.units[1].hp;
        run(game,atlasReload);
        check(game.units[0].rearmTicks==0 && game.units[1].hp==hp,"reload and minimum launch distance");
    }
    rig(Doctrine::Standard,p);
    rig(Doctrine::Caravan,p+Vec3{0,0,80},1);
    b.updateSight();
    check(b.attack({500},501),"designate a visible hostile vehicle");
    for(int tick=0;tick<100;++tick) {
        b.step();
        check(std::none_of(b.effects.begin(),b.effects.end(),[](const Effect& e) {
            return e.kind==Fx::Laser;
        }),"acquiring and renewing a designation creates no laser shot");
    }
    check(b.designated(0,501) && !b.designated(1,501) && b.units[1].hp==b.units[1].maxHp,
          "distant designation marks without weapon damage");
    b.units[0].ready[2]=b.ticks;
    check(b.designated(0,501),"earlier guns keep the mark on the renewal tick");
    --b.units[0].ready[2];
    check(!b.designated(0,501),"stale designation expires");
    b.units[0].ready[2]=b.ticks+1;
    b.units[1].velocity={8,0,0};
    BattleFixture::spotterShot(b);
    check(b.effects.back().kind==Fx::Shell && b.effects.back().shotPower>1 &&
          b.effects.back().to.x>b.units[1].pos.x+5,"artillery leads a moving marked hull");
    b.units.erase(b.units.begin());
    check(!b.designated(0,501),"losing a scout clears its designation");
    b.units.clear();b.effects.clear();
    b.settings.doctrine[0]=Doctrine::Union;
    const auto forge=add(b,Structure::Forge);
    rig(Doctrine::Union,p);
    check(b.toggleSiege({500}),"anchor walker");
    run(b,siegeTicks);
    check(b.units[0].deployment==1 && b.unitRange(b.units[0])==135,"deployed gun platform");
    const auto start=b.units[0].hp;
    b.dealDamage(-1,1,500,100);
    b.step();
    check(b.units[0].hp==start-65 && b.togglePower(forge),"powered forge improves anchor armor");
    b.dealDamage(-1,1,500,100);
    b.step();
    check(b.units[0].hp==start-140,"base armor still works without the forge");
    check(b.toggleSiege({500}),"retract anchors");
    run(b,siegeTicks);
    check(b.unitRange(b.units[0])==103 && b.units[0].deployment==0,"walker recovers base reach");
    b.units.clear();
    b.settings.doctrine[0]=Doctrine::Caravan;
    b.credits[0]=2000;
    add(b,Structure::SalvageYard);
    rig(Doctrine::Caravan,p);
    rig(Doctrine::Caravan,p+Vec3{15,0,0});
    rig(Doctrine::Standard,p+Vec3{0,0,26});
    check(b.toggleSiege({500,501}),"deploy two mobile workshops");
    run(b,siegeTicks);
    b.units[2].hp-=100;
    run(b,tickRate);
    check(b.units[2].hp==b.units[2].maxHp,"field repair capped at maximum health");
    const int funds=b.credits[0];
    b.units[2].incoming=10000;
    run(b,3);
    check(b.credits[0]==funds+spec(signature(Doctrine::Standard)).cost/4,"only one salvage payout");
    b.credits[0]=b.capacity[0]-1;
    rig(Doctrine::Union,p+Vec3{0,0,26},1);
    b.units[2].incoming=10000;
    b.step();
    check(b.credits[0]==b.capacity[0],"hostile salvage respects storage");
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
        std::array<int,4> count{};
        for(int i=0;i<citySiteCount;++i) if(b.city[i].depot) {
            auto& site=b.city[i];
            ++count[site.depot];
            g.role=site.depot==DryDock?Role::Gunboat:Role::RepairTruck;
            a.role=site.depot==Hospital?Role::Rifleman:site.depot==DryDock?Role::Submarine:Role::GunnerBot;
            const auto center=titan::coverFor(b.arena)[i].center;
            check(site.owner<0 && site.hp==1400,"neutral repair post");
            const auto position=[&](float start,const Unit& unit,float radius=27) {
                for(int j=0;j<64;++j) {
                    const float angle=start+6.283185f*j/64;
                    const auto p=onGround(b.arena,center+Vec3{radius*std::cos(angle),0,radius*std::sin(angle)});
                    if(!b.passable(p,mobility(unit))) continue;
                    if(std::none_of(b.units.begin(),b.units.end(),[&](const Unit& u){return length(p-u.pos)<12;}))
                        return p;
                }
                check(false,"accessible capture area");
                return Vec3{};
            };
            if(site.depot==DryDock) {
                // Both maritime approaches must connect to the capture ring,
                // even on coasts split by canals, peninsulas and islands.
                site.owner=0;
                for(float end:{-550.f,550.f}) {
                    g.pos={575*titan::coasts[map].side,0,end};
                    b.units={g};
                    b.updateSight();
                    check(b.passable(g.pos,Mobility::Water) && !b.approachDepot({g.id},i) &&
                          !b.units.front().path.empty(),"open sea reaches the dry dock");
                }
                site.owner=-1;
                b.units.clear();
            }
            g.pos=position(0,g,site.depot==DryDock?41.f:27.f);
            b.units.push_back(g);
            b.updateSight();
            check(!b.approachDepot({g.id},i),"move to capture");
            run(b,5*tickRate);
            check(site.owner==0 && b.canSee(1,center),"capture and share");
            // An ineligible patient with more severe damage must not
            // steal the one bay from an allied unit of the correct type.
            auto& wrong=b.units[0];
            wrong.role=site.depot==Garage?Role::Rifleman:Role::RepairTruck;
            wrong.pos=position(0,wrong);
            wrong.hp=50;
            a.pos=position(2,a,site.depot==DryDock?44.f:27.f);
            a.hp=320;
            b.units.push_back(a);
            run(b,tickRate);
            check(b.units[1].hp>389 && b.units[1].hp<391 && site.owner==0,"ally repairs in field");
            check(b.units[0].hp==50 && site.worker==a.id,"service class filters and patient tracking");
            foe.pos=position(4,foe);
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
        check(count[Garage]==1 && count[Hospital]==1,"both land services per sector");
        const bool maritime=map==int(Arena::Pier) || map>=int(Arena::Blossom);
        check(count[DryDock]<=1 && (!maritime || count[DryDock]==1),"naval service capacity");
    }
}
Battle automated(Tactic tactic,Difficulty difficulty,int seconds,Doctrine faction=Doctrine::Standard) {
    Battle b;
    auto s=preset(2);
    s.tactic[1]=tactic;
    s.doctrine[1]=faction;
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
    auto fortress=automated(Tactic::Fortress,Difficulty::Hard,48);
    auto economy=automated(Tactic::Economy,Difficulty::Hard,55);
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
    // The existing policies keep their timings, rounded to the next decision tick.
    for(auto [level,seconds]:{std::pair{Difficulty::VeryHard,8},std::pair{Difficulty::Hard,18},
                              std::pair{Difficulty::Normal,56}}) {
        auto b=automated(Tactic::Rush,level,seconds-1);
        check(!assault(b),"no early rush");
        run(b,tickRate);
        check(assault(b)>=5,"rush timing depends on difficulty");
    }
    auto coastal=automated(Tactic::Rush,Difficulty::Hard,18,Doctrine::Union);
    check(assault(coastal)>=5,"Union keeps the first ground raid");
    run(coastal,36*tickRate);
    check(built(coastal,Structure::Shipyard) &&
          std::count_if(coastal.units.begin(),coastal.units.end(),[](const Unit& u){
              return u.team==1 && u.role==Role::Harvester;
          })==2,"Union rush funds a second harvester and a coastal escort");
    auto easy=automated(Tactic::Rush,Difficulty::Easy,239);
    check(built(easy,Structure::Barracks) && easy.count(1)==7 && easy.queue[1].empty(),
          "easy guard holds at six plus one harvester");
    for(const auto& u:easy.units) if(u.team && u.role!=Role::Harvester)
        check(u.lane==-1 && length(u.pos-easy.bases[1])<105,"easy leaves the map to the player");
    check(std::none_of(easy.relays.begin(),easy.relays.end(),[](const auto& rig){return rig.owner>=0;}),
          "easy leaves drills uncontested");
    run(easy,tickRate);
    check(assault(easy)==2,"even an easy rush sends just two units after four minutes");
    run(easy,60*tickRate);
    check(assault(easy)<=2,"no immediate follow-up wave");
}

void airDefense() {
    Battle b;
    developed(b);
    b.autoplay={false,true};
    b.settings.difficulty[1]=Difficulty::Hard;
    b.credits[1]=100;
    auto& scout=b.units.front();
    scout.role=Role::Helicopter;
    scout.range=spec(Role::Helicopter).range;
    scout.pos=b.bases[1]+Vec3{0,24,70};
    const int contact=scout.id;
    b.updateSight();
    auto undefended=b;
    auto assigned=[&] {
        return std::count_if(b.units.begin(),b.units.end(),[&](const Unit& u) {
            return u.team==1 && u.focus==contact && canAttackAir(u);
        });
    };
    b.step();
    check(assigned()==2 && b.queue[1].empty(),"two missile units intercept without recalling the army");
    b.units.front().pos=b.bases[1]+Vec3{0,24,-150};
    b.ticks=2*tickRate-1;
    // Keep the retreating aircraft visible so only the patrol radius releases the escort.
    std::fill(b.sight.begin(),b.sight.end(),std::uint8_t{3});
    b.step();
    check(assigned()==0,"disengage when a raider leaves the base perimeter");

    std::erase_if(undefended.units,[](const Unit& u){return u.team==1 && canAttackAir(u);});
    undefended.updateSight();
    auto quiet=undefended;
    // Same location, but no current sight of the contact at the decision tick.
    std::fill(quiet.sight.begin(),quiet.sight.end(),std::uint8_t{});
    quiet.step();
    check(quiet.queue[1].empty(),"no response to an unscouted enemy aircraft");
    auto barracks=undefended;
    for(auto& site:barracks.buildings)
        if(site.team==1 && site.type==Structure::Power) site.type=Structure::Barracks;
    barracks.step();
    check(barracks.queue[1].size()==1 && barracks.queue[1].front()==Role::Rocketeer &&
          barracks.credits[1]==100-spec(Role::Rocketeer).cost,"train a paid rocket infantry defender");
    undefended.credits[1]=spec(Role::Flanker).cost;
    undefended.step();
    check(undefended.queue[1].size()==1 && undefended.queue[1].front()==Role::Flanker &&
          undefended.credits[1]==0,"fall back to a rocket-equipped ground vehicle");
}
void withdrawForRepair() {
    Battle b;
    developed(b);
    b.autoplay={false,true};
    b.settings.difficulty[1]=Difficulty::Hard;
    b.credits[1]=0;
    b.ticks=10*tickRate-1;
    auto& tank=*std::find_if(b.units.begin(),b.units.end(),[](const Unit& u) {
        return u.team==1 && u.role==Role::Flanker;
    });
    const int id=tank.id;
    tank.hp=tank.maxHp*.42f;
    tank.focus=b.units.front().id;
    auto pad=b.buildings.back();
    pad.id=1000;
    pad.team=1;
    pad.type=Structure::Repair;
    pad.pos=BattleFixture::slot(b,tank.pos+Vec3{45,0,0});
    b.buildings.push_back(pad);
    BattleFixture::rebuildObstacles(b);
    auto dark=b;
    std::erase_if(dark.buildings,[](const Building& site) {
        return site.team==1 && site.type==Structure::Power;
    });
    BattleFixture::refreshPower(dark);
    dark.step();
    check(dark.lowPower(1) && dark.find(id)->repairPad<0,"do not retreat to an unpowered pad");
    // A closer, powered pad has every approach blocked by a ring of walls.
    auto blocked=b;
    auto sealed=pad;
    sealed.id=1001;
    sealed.pos=tank.pos+Vec3{0,0,tank.pos.z<0?35.f:-35.f};
    check(length(tank.pos-sealed.pos)<length(tank.pos-pad.pos),"sealed pad is closest");
    blocked.buildings.push_back(sealed);
    auto wall=sealed;
    wall.type=Structure::Wall;
    for(float x:{-15.f,-5.f,5.f,15.f}) for(float z:{-15.f,-5.f,5.f,15.f}) {
        if(std::abs(x)<15 && std::abs(z)<15) continue;
        ++wall.id;
        wall.pos=sealed.pos+Vec3{x,0,z};
        blocked.buildings.push_back(wall);
    }
    BattleFixture::rebuildObstacles(blocked);
    BattleFixture::refreshPower(blocked);
    blocked.step();
    check(blocked.find(id)->repairPad==pad.id && blocked.repairQueue(sealed.id)==0,
          "AI tries a reachable repair pad when the nearest one is sealed");
    b.step();
    check(b.find(id)->repairPad==pad.id && b.find(id)->focus<0,"AI withdraws a damaged attacker");
    run(b,22*tickRate);
    check(b.find(id) && b.find(id)->hp==b.find(id)->maxHp && b.find(id)->repairPad<0,
          "the repair queue returns the AI vehicle to duty");
}

void tacticalAdaptation() {
    Battle b;
    developed(b);
    b.autoplay={false,true};
    b.settings.difficulty[1]=Difficulty::Hard;
    auto radar=b.buildings.back();
    radar.id=1000;
    radar.type=Structure::Radar;
    radar.team=1;
    radar.pos=BattleFixture::slot(b,b.bases[1]+Vec3{45,0,45});
    b.buildings.push_back(radar);
    b.credits[1]=spec(Role::Artillery).cost;
    b.ticks=10*tickRate-1;
    auto armour=b;
    for(auto& u:b.units) if(u.team==0 && u.range>0) u.role=Role::Rifleman;
    auto hidden=b;
    std::fill(armour.sight.begin(),armour.sight.end(),std::uint8_t{3});
    std::fill(b.sight.begin(),b.sight.end(),std::uint8_t{3});
    armour.step();
    b.step();
    hidden.step();
    check(armour.queue[1].size()==1 && armour.queue[1].front()==Role::Artillery,
          "respond to an armoured column in sight");
    check(b.queue[1].size()==1 && b.queue[1].front()==Role::FlameTank,
          "counter mass infantry in sight");
    check(hidden.queue[1].size()==1 && hidden.queue[1].front()==Role::Flanker,
          "hidden infantry cannot influence production");

    Battle sweep;
    developed(sweep);
    sweep.autoplay={false,true};
    sweep.settings.difficulty[1]=Difficulty::Hard;
    sweep.credits[1]=0;
    sweep.ticks=36*tickRate-1;
    auto late=sweep;
    sweep.step();
    check(std::count_if(sweep.units.begin(),sweep.units.end(),[](const Unit& u) {
        return u.team==1 && u.lane==-5 && !u.path.empty() && !u.attackMove;
    })==1,"one fast scout probes the fog before the first assault");
    // Previously explored, now out of sight. Check for a search of the map,
    // even if nothing is currently watching the abandoned starting site.
    std::fill(late.lastSeen.begin(),late.lastSeen.end(),1);
    late.ticks=184*tickRate-1;
    late.step();
    check(std::any_of(late.units.begin(),late.units.end(),[&](const Unit& u) {
        if(u.team!=1 || u.lane!=-5 || u.path.empty()) return false;
        const auto p=u.path.back();
        return length(p-late.startingPoint(0))>100 && !late.canSee(1,p);
    }),"search beyond the old starting point for the last buildings");
}

void jointAttack() {
    Battle b;
    auto rules=preset(4,2);
    rules.difficulty[0]=Difficulty::Hard;
    developed(b,Arena::Pier,rules);
    b.autoplay={true};
    b.credits[0]=0;
    b.ticks=90*tickRate-1;
    int ally=-1,objective=-1;
    float far=0;
    for(const auto& site:b.buildings) if(site.type==Structure::HQ && site.team!=0) {
        if(b.allied(0,site.team)) ally=site.team;
        else if(length(site.pos-b.bases[0])>far) {
            far=length(site.pos-b.bases[0]);
            objective=site.id;
        }
    }
    check(ally>=0 && objective>=0,"two opposing alliances");
    // Two fast hulls must get separate approach slots, leaving the
    // howitzer with the main column.
    auto extra=*std::find_if(b.units.begin(),b.units.end(),[](const Unit& u) {
        return !u.team && u.role==Role::Flanker;
    });
    extra.id=1000;
    extra.pos=BattleFixture::slot(b,extra.pos+Vec3{22,0,10});
    b.units.push_back(extra);
    for(auto& u:b.units) if(u.team==ally && u.range>0) u.focus=objective;
    auto dark=b;
    std::fill(b.sight.begin(),b.sight.end(),std::uint8_t{15});
    b.step();
    dark.step();
    const auto coordinated=[&](const Unit& u){return !u.team && u.focus==objective;};
    check(std::any_of(b.units.begin(),b.units.end(),coordinated),"join an ally attacking the farther HQ");
    check(std::none_of(dark.units.begin(),dark.units.end(),coordinated),"allied orders do not reveal hidden targets");
    std::vector<Vec3> stops;
    for(const auto& u:b.units) if(!u.team && u.lane==-6) {
        check(u.role==Role::Flanker && !u.path.empty() && u.orders.size()==1 &&
              u.orders.front().target<0 && length(u.path.back()-u.orders.front().point)>80,
              "mobile wing queues the approach without redirecting artillery");
        stops.push_back(u.path.back());
    }
    check(stops.size()==2 && length(stops[0]-stops[1])>5,"wing uses distinct flank slots");
}

void batterySuppression() {
    Battle b;
    developed(b);
    b.autoplay={false,true};
    b.settings.difficulty[1]=Difficulty::Hard;
    b.credits[1]=0;
    b.ticks=90*tickRate-1;
    std::erase_if(b.units,[](const Unit& u){return u.role!=Role::Artillery || u.team!=1;});
    const int gun=b.units.front().id;
    const auto at=BattleFixture::slot(b,{0,0,0});
    b.units.front().pos=at;
    auto cannon=b.buildings.front();
    cannon.id=1000;
    cannon.type=Structure::Cannon;
    cannon.team=0;
    cannon.pos=BattleFixture::slot(b,at+Vec3{45,0,0});
    b.buildings.push_back(cannon);
    auto missiles=cannon;
    missiles.id=1001;
    missiles.type=Structure::Missile;
    missiles.pos=BattleFixture::slot(b,at-Vec3{65,0,0});
    b.buildings.push_back(missiles);
    BattleFixture::rebuildObstacles(b);
    BattleFixture::refreshPower(b);
    std::fill(b.sight.begin(),b.sight.end(),std::uint8_t{3});
    auto heavy=b,hidden=b,dark=b;
    heavy.settings.doctrine[1]=Doctrine::Union;
    std::fill(hidden.sight.begin(),hidden.sight.end(),std::uint8_t{0});
    dark.buildings.back().disabled=true;
    b.step();
    heavy.step();
    hidden.step();
    dark.step();
    check(b.find(gun)->focus==missiles.id && b.find(gun)->path.empty(),
          "Standard suppresses a visible AA battery before advancing on headquarters");
    check(heavy.find(gun)->focus==cannon.id,"Union guns suppress the closest emplacement");
    check(dark.find(gun)->focus==cannon.id,"ignore a disabled air defense");
    check(hidden.find(gun)->focus<0,"do not target batteries through fog");
}

void regroup() {
    Battle b;
    developed(b);
    b.autoplay={false,true};
    b.settings.difficulty[1]=Difficulty::Hard;
    b.credits[1]=0;
    b.ticks=10*tickRate-1;
    auto foe=b.units.front(),tank=b.units[b.units.size()-6],screen=b.units[b.units.size()-5];
    tank.pos=BattleFixture::slot(b,{0,0,0});
    tank.hp=tank.maxHp*.32f;
    foe.pos=BattleFixture::slot(b,tank.pos+Vec3{30,0,0});
    screen.pos=BattleFixture::slot(b,tank.pos-Vec3{42,0,0});
    tank.target=tank.focus=foe.id;
    b.units={foe,tank,screen};
    std::fill(b.sight.begin(),b.sight.end(),std::uint8_t{3});
    b.step();
    const auto* rear=b.find(tank.id);
    check(rear && rear->lane==-3 && !rear->path.empty() && !rear->attackMove && rear->focus<0 &&
          rear->path.back().x<tank.pos.x-20,"withdraw behind a healthy escort when no repair is available");
}

void troopLanding(Role role) {
    Battle b;
    developed(b);
    b.autoplay={false,true};
    b.settings.difficulty[1]=Difficulty::Hard;
    b.ticks=120*tickRate-1;
    b.credits[1]=b.capacity[1];
    // Isolate the landing party. Keep both trucks and an operating barracks
    // so orders use the ordinary economy and production checks.
    std::erase_if(b.units,[](const Unit& u){return !u.team;});
    auto training=b.buildings.back();
    training.type=Structure::Barracks;
    training.team=1;
    training.id=1001;
    training.pos=BattleFixture::slot(b,b.bases[1]+Vec3{45,0,45});
    b.buildings.push_back(training);
    BattleFixture::rebuildObstacles(b);
    const auto start=BattleFixture::slot(b,b.bases[1]+Vec3{0,0,-46});
    const int ship=b.units.front().id, patrol=b.units[1].id, soldier=b.units[2].id;
    for(int i=0;i<6;++i) {
        auto& u=b.units[i];
        u.role=i==0?role:i==5?Role::Harvester:Role::Rifleman;
        u.range=spec(u.role).range;
        u.speed=spec(u.role).speed;
        u.pos=BattleFixture::slot(b,start+Vec3{i==1?65.f:float(i)*4,0,0});
    }
    b.updateSight();
    b.step();
    check(!b.find(soldier) || b.find(soldier)->boarding==ship,
          "reserve real seats on the waiting transport");
    check(b.find(patrol) && b.find(patrol)->boarding!=ship,
          "fill the transport from the three nearest soldiers before recalling a distant patrol");
    for(int i=0;i<23*tickRate && b.find(ship)->lane!=-8;++i) b.step();
    check(b.find(ship)->lane==-8 && !b.find(ship)->path.empty() && !b.find(soldier) &&
          b.find(ship)->passengers.size()>=2,"a squad departs together on a legal route");
    const auto beach=b.find(ship)->path.back();
    check(length(beach-start)>250 && b.passable(beach),"the landing is on accessible land near the enemy");
    // Advance only the trip itself. The usual simulation unload must now
    // restore the original IDs and issue the infantry an assault order.
    auto hull=std::find_if(b.units.begin(),b.units.end(),[&](const Unit& u){return u.id==ship;});
    hull->pos=beach;
    hull->path.clear();
    run(b,2*tickRate);
    check(b.find(ship)->passengers.empty() && b.find(soldier) &&
          length(b.find(soldier)->pos-beach)<40 && b.find(soldier)->attackMove,
          "deploy the original squad and attack from the new direction");
}

void landingUnderFire() {
    Battle b;
    developed(b);
    b.autoplay={false,true};
    b.settings.difficulty[1]=Difficulty::Hard;
    b.credits[1]=0;
    b.ticks=120*tickRate-1;
    auto shuttle=b.units.back();
    shuttle.role=Role::Dropship;
    shuttle.range=0;
    shuttle.speed=spec(shuttle.role).speed;
    shuttle.gathering=false;
    shuttle.lane=-7; // Loading deadline expired. Launch with the soldiers aboard.
    shuttle.nextPath=b.ticks;
    for(int i=1;i<=2;++i) {
        auto soldier=b.units[b.units.size()-1-i];
        soldier.role=Role::Rifleman;
        soldier.range=spec(soldier.role).range;
        shuttle.passengers.push_back(soldier);
    }
    b.units={shuttle};
    std::fill(b.sight.begin(),b.sight.end(),std::uint8_t{3});
    const auto landing=[&](Battle& match) {
        match.step();
        const auto* craft=match.find(shuttle.id);
        check(craft && craft->lane==-8 && !craft->path.empty(),"transport commits to a landing zone");
        return craft->path.back();
    };
    auto reference=b;
    const auto beach=landing(reference);
    auto missile=b.buildings.front();
    missile.id=1000;
    missile.type=Structure::Missile;
    missile.team=0;
    missile.pos=BattleFixture::slot(b,beach+normalize(shuttle.pos-beach,{0,0,1})*32.f);
    b.buildings.push_back(missile);
    BattleFixture::rebuildObstacles(b);
    BattleFixture::refreshPower(b);
    check(!b.lowPower(0) && b.canSee(1,missile.pos),"spotted and powered air defense");
    auto disabled=b;
    disabled.buildings.back().disabled=true;
    const auto exposed=landing(disabled);
    const auto alternate=landing(b);
    check(length(exposed-missile.pos)<spec(missile.type).range &&
          length(alternate-missile.pos)>spec(missile.type).range,
          "avoid a visible live missile battery and ignore the same emplacement without power");
}

void beginnerOpening() {
    // A beginner can win with one batch of tanks and a single attack-move.
    // No extra credits, automatic player decisions or individual target picks.
    Battle b;
    auto options=preset(2);
    options.difficulty[1]=Difficulty::Easy;
    b.reset(Arena::Pier,options);
    const auto home=b.bases[0];
    const float shore=titan::coasts[int(b.arena)].side;
    check(b.build(Structure::Refinery,home+Vec3{-40*shore,0,0}) &&
          b.build(Structure::Power,home+Vec3{5*shore,0,home.z<0?-35.f:35.f}) &&
          b.build(Structure::Factory,home+Vec3{40*shore,0,0}),"basic opening");
    run(b,65*tickRate);
    for(int i=0;i<4;++i) check(b.produce(Role::Tank),"affordable line tanks");
    run(b,60*tickRate);
    std::vector<int> army;
    for(const auto& u:b.units) if(!u.team && u.range>0) army.push_back(u.id);
    check(army.size()==9 && !b.move(army,startPoint(b.arena,2,1),true),"one attack-move");
    run(b,240*tickRate);
    check(b.winner==0,"a basic tank attack beats one Easy commander");
}

void expandProduction() {
    Battle b;
    developed(b);
    b.settings.difficulty[0]=Difficulty::Hard;
    b.autoplay={};
    check(b.produce(Role::Tank) && b.produce(Role::Flanker),"busy vehicle line");
    b.credits[0]=b.capacity[0];
    b.autoplay[0]=true;
    b.step();
    check(std::count_if(b.buildings.begin(),b.buildings.end(),[](const Building& site){
        return site.team==0 && site.type==Structure::Factory;
    })==2 && b.credits[0]==b.capacity[0]-spec(Structure::Factory).cost,
          "a commander with spare power and income expands a busy factory");
}

void recoverIncome(Difficulty level,int budget) {
    Battle b;
    developed(b);
    b.autoplay={};
    b.settings.difficulty[1]=level;
    for(auto& site:b.buildings)
        if(site.team==1 && site.type==Structure::Factory) site.incoming=site.hp;
    for(auto& unit:b.units)
        if(unit.team==1 && unit.role==Role::Harvester) unit.incoming=unit.hp;
    b.step();
    b.credits[1]=budget;
    b.autoplay[1]=true;
    run(b,38*tickRate);
    check(std::count_if(b.units.begin(),b.units.end(),[](const Unit& u) {
        return u.team==1 && u.role==Role::Harvester;
    })==1,"restart mining after losing both truck and factory");
    if(level==Difficulty::Easy && budget>=spec(Structure::Factory).cost+spec(Role::Harvester).cost)
        check(std::any_of(b.buildings.begin(),b.buildings.end(),[](const Building& x){
            return x.team==1 && x.type==Structure::Factory && x.progress==1;
        }),"Easy replaces its Factory when it can also afford a truck");
}

void factoryInProgress() {
    for(auto level:{Difficulty::Normal,Difficulty::Hard,Difficulty::VeryHard}) {
        Battle b;
        developed(b);
        b.settings.difficulty[1]=level;
        b.settings.tactic[1]=Tactic::Economy;
        for(auto& site:b.buildings) if(site.team==1 && site.type==Structure::Factory)
            site.progress=.5f;
        b.step();
        check(std::any_of(b.buildings.begin(),b.buildings.end(),[](const Building& x){
            return x.team==1 && x.type==Structure::Silo;
        }),"an unfinished Factory does not stall unrelated expansion");
        check(b.queue[1].empty(),"the Refinery cannot train extra harvesters");
    }
}

void chooseShelter() {
    // At this Wind Cape junction both rows face the attacker. The first
    // entrance is within boarding distance, the second is a short walk.
    Battle b;
    b.reset(Arena::Wind);
    b.settings.tactic[1]=Tactic::Fortress;
    b.credits[1]=0;
    auto guard=b.units.back(),foe=b.units.front();
    guard.pos=onGround(b.arena,{-274,0,322});
    foe.pos=onGround(b.arena,{-274,0,331});
    foe.range=0;
    guard.hp*=.5f;
    guard.target=foe.id;
    b.units={foe,guard};
    b.updateSight();
    const int first=b.cityAt({-300,0,308}),second=b.cityAt({-238,0,316});
    check(first>=0 && second>=0 && first!=second,"two homes near a wounded sentry");
    const int close=cityTargetBase+first,farther=cityTargetBase+second;
    auto open=b;
    open.step();
    check(open.occupants(close)==1 && !open.find(guard.id),"prefer the nearest available shelter");
    auto fresh=b;
    fresh.settings.tactic[1]=Tactic::Balanced;
    fresh.settings.difficulty[1]=Difficulty::Hard;
    fresh.units.back().hp=guard.maxHp;
    fresh.step();
    check(fresh.occupants(close)==1,"Hard infantry enters cover before suffering its first hit");
    for(bool reserved:{false,true}) {
        auto match=b;
        if(!reserved) match.city[first].owner=1;
        for(int i=0;i<match.seats(close);++i) {
            auto other=guard;
            other.id=1000+i;
            other.target=-1;
            other.range=0;
            if(reserved) {
                other.boarding=close;
                other.pos=foe.pos;
                match.units.push_back(other);
            } else match.garrisons[close].push_back(other);
        }
        match.step();
        const auto* sentry=match.find(guard.id);
        check(sentry && sentry->boarding==farther,"skip a full or fully reserved house");
    }
}
void releaseIdleGuards() {
    Battle b;
    b.reset(Arena::Pier);
    b.settings.tactic[1]=Tactic::Fortress;
    b.credits[1]=0;
    int house=-1;
    Vec3 door{},street{};
    const auto& lots=titan::coverFor(b.arena);
    for(int i=0;i<citySiteCount && house<0;++i) {
        const auto& box=lots[i];
        if(!b.seats(cityTargetBase+i) || std::abs(box.center.z)>300) continue;
        for(auto axis:{Vec3{1,0,0},Vec3{-1,0,0},Vec3{0,0,1},Vec3{0,0,-1}}) {
            const auto face=box.center+axis*std::abs(dot(box.half,axis));
            door=onGround(b.arena,face+axis*6);
            street=onGround(b.arena,face+axis*50);
            if(b.traversable(door,street)) {house=cityTargetBase+i;break;}
        }
    }
    check(house>=0,"an open street next to a house");
    auto guard=b.units.back(),intruder=b.units.front();
    check(guard.team==1 && guard.role==Role::Rifleman,"starting infantry");
    guard.pos=door;
    intruder.pos=street;
    intruder.range=1; // Visible patrol outside mutual weapon reach.
    b.units={intruder,guard};
    b.updateSight();
    check(b.enter({guard.id},house,1),"AI crew approaches the door");
    b.step();
    check(b.occupants(house)==1,"guard enters the house");
    run(b,20*tickRate);
    check(b.occupants(house)==1,"visible threat keeps the AI in cover");
    b.units.clear();
    b.updateSight();
    auto manual=b;
    manual.autoplay={};
    run(b,10*tickRate);
    check(b.occupants(house)==1,"hold the building through a short lull");
    run(b,10*tickRate);
    check(!b.occupants(house) && b.shelterOwner(house)<0 && b.find(guard.id) &&
          b.find(guard.id)->hp==guard.hp,"AI guard leaves a quiet street without collapse damage");
    run(manual,20*tickRate);
    check(manual.occupants(house)==1,"manual garrisons stay put until ordered out");
}
}

int main() {
    wildlife();
    factionOrders();
    factionArsenals();
    factionField();
    production();
    lostRefitTechnology();
    refitOrders();
    depots();
    commanders();
    airDefense();
    withdrawForRepair();
    tacticalAdaptation();
    jointAttack();
    batterySuppression();
    regroup();
    troopLanding(Role::APC);
    troopLanding(Role::Dropship);
    landingUnderFire();
    beginnerOpening();
    expandProduction();
    recoverIncome(Difficulty::Normal,spec(Structure::Factory).cost);
    recoverIncome(Difficulty::Easy,spec(Structure::Factory).cost);
    recoverIncome(Difficulty::Easy,spec(Structure::Factory).cost+spec(Role::Harvester).cost);
    factoryInProgress();
    chooseShelter();
    releaseIdleGuards();
    std::puts("Production orders, refits, field depots and AI policies passed.");
}
