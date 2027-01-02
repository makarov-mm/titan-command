#include "developed.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool result,const char* message) {
    if (!result) {
        std::fprintf(stderr,"Logistics failure: %s\n",message);
        std::exit(EXIT_FAILURE);
    }
}
void run(Battle& b,int n) {
    for (int i=0;i<n;++i) b.step();
}
Battle idle(Arena a=Arena::Pier) {
    Battle b;
    developed(b,a);
    b.autoplay={false,false};
    return b;
}

void grid(Arena a) {
    auto b=idle(a);
    check(footprint(Structure::HQ)==3 && footprint(Structure::Power)==2 &&
          footprint(Structure::Factory)==3,"construction sizes");
    for (auto& site:b.buildings) check(snapBuild(site.type,site.pos)==site.pos,"aligned opening");
    const auto hq=b.bases[0];
    const float s=titan::coasts[int(a)].side;
    const auto center=hq-Vec3{20*s,0,0};
    const auto start=center-Vec3{0,0,22}, end=center+Vec3{0,0,22};
    check(b.traversable(start,end) && b.traversable(start,end,Mobility::Hover),"one-cell lane");
    b.units.resize(1);
    auto& u=b.units.front();
    for(auto role:{Role::Rifleman,Role::Brawler,Role::FlameTank,Role::RepairTruck,Role::Harvester,Role::Custom}) {
        u.role=role;
        u.design=spec(role).design;
        if (role==Role::Custom) u.design.drive=3;
        u.pos=onGround(a,start);
        check(!b.move({u.id},end) && u.path.size()==1,"one-cell path");
        for (int j=0;j<20*tickRate && !u.path.empty();++j) b.step();
        check(length(u.pos-end)<.05f,"one-cell passage");
    }
    b.units.clear();
    auto request=center+Vec3{1.7f,0,-1.7f};
    check(b.build(Structure::Silo,request),"legal one-cell site");
    check(b.buildings.back().pos==center && !b.build(Structure::Silo,center),"charged snapped placement");
    check(!b.traversable(start,end),"contiguous structures seal gap");
    bool seen[4]{};
    for(float x=-500;x<590;x+=21) for(float z=-510;z<590;z+=19)
        seen[int(surfaceAt(a,{x,0,z}))]=true;
    for(bool present:seen) check(present,"missing surface type");
    check(surfaceAt(a,unloadPoint(b.buildings[2]))==Surface::Road,"paved receiving bay");
}

void ore(Arena arena) {
    auto b=idle(arena);
    int totals[24]{};
    for(auto& c:b.fields) {
        check(snapBuild(Structure::Silo,c.pos)==c.pos && b.passable(c.pos),"passable mineral cell");
        totals[c.deposit]+=c.amount;
    }
    for(int amount:totals) check(amount==4800,"deposit budget");
    b.units={b.units[6]};
    auto& u=b.units.front();
    int cell=-1,empty=-1;
    bool neighbor=false;
    const auto dock=unloadPoint(b.buildings[2]);
    for(int tick=0;tick<30*tickRate && b.credits[0]<1620;++tick) {
        int initial=u.cargo;
        b.step();
        if (initial<u.cargo) {
            check(length(u.pos-b.fields[u.field].pos)<3,"extraction requires driving onto the cell");
            if(cell<0) cell=u.field;
            if(cell!=u.field && !neighbor) {
                check(empty==cell && length(b.fields[cell].pos-b.fields[u.field].pos)<15,"cleared cell before neighbor");
                neighbor=true;
            }
            if (!b.fields[u.field].amount) empty=u.field;
        }
        if(initial>u.cargo) check(length(u.pos-dock)<3,"cargo unloaded on marked apron");
    }
    check(b.stats[0].harvested==220 && b.stats[0].income==220,"credit the actual refinery delivery");
    check(b.credits[0]==1620 && neighbor && !u.cargo,"full return from consecutive cells");
}

void chassis() {
    auto b=idle();
    b.units.clear();
    for(int drive=0;drive<4;++drive) for(int hull=0;hull<2;++hull) {
        Design d{drive,hull,0,0,0,true};
        auto bp=spec(d);
        b.credits[0]=3000;
        check(!b.produce(Role::Custom,0,d),"a Harvester blueprint requires the Harvester role");
        check(b.produce(Role::Harvester,0,d,"Cobalt") && b.credits[0]==3000-bp.cost,"harvester order cost");
        run(b,int(bp.buildTime*tickRate));
        const auto& u=b.units.back();
        check(u.role==Role::Harvester && u.design==d && u.planName=="Cobalt" && u.hp==bp.hp &&
              u.speed==bp.speed && u.range==0 && u.gathering,"delivery matches harvester blueprint");
        check((mobility(u)==Mobility::Hover)==(drive==3),"harvester movement class");
        if(drive==3) {
            Vec3 ocean{410,0,460};
            check(!b.move({u.id},ocean),"hover harvester receives water order");
            for(int t=0;t<40*tickRate && waterDepth(b.arena,u.pos)<=0;++t) b.step();
            check(waterDepth(b.arena,u.pos)>0,"hover harvester crosses water");
        }
        b.units.clear();
    }
    Unit light{},tracked{};
    light.role=tracked.role=Role::Custom;
    tracked.design.drive=1;
    check(speedFactor(light,Surface::Road)>speedFactor(tracked,Surface::Road) &&
          speedFactor(light,Surface::Soil)<speedFactor(tracked,Surface::Soil) &&
          speedFactor(light,Surface::Mud)<.5f*speedFactor(tracked,Surface::Mud),"drive traction");
    Unit legs=light,hover=light;
    legs.design.drive=5;
    hover.design.drive=3;
    check(speedFactor(legs,Surface::Slope)>speedFactor(tracked,Surface::Slope) &&
          speedFactor(legs,Surface::Rubble)>speedFactor(hover,Surface::Rubble) &&
          speedFactor(legs,Surface::Shallows)>speedFactor(tracked,Surface::Shallows) &&
          speedFactor(hover,Surface::Sand)>speedFactor(light,Surface::Sand) &&
          speedFactor(light,Surface::Snow)<speedFactor(tracked,Surface::Snow) &&
          speedFactor(light,Surface::Ice)<speedFactor(tracked,Surface::Ice) &&
          speedFactor(legs,Surface::Ice)<speedFactor(hover,Surface::Ice) &&
          speedFactor(legs,Surface::Water)==0 && speedFactor(hover,Surface::Water)>0,
          "terrain-specific equipment advantages");
    Battle ice;
    ice.reset(Arena::Icebreaker);
    bool shelf=false;
    for(int z=-400;z<400 && !shelf;z+=10) {
        const Vec3 point{50,0,float(z)};
        ice.weather.snow=.45f;
        if(!ice.passable(point) || ice.travelSurface(point)!=Surface::Ice) continue;
        ice.weather.snow=.75f;
        check(ice.travelSurface(point)==Surface::Snow,"fresh snow on the ice shelf");
        shelf=true;
    }
    check(shelf,"ice shelf traction");
}

int addRefinery(Battle& b,int team) {
    for(int z=-50;z<=50;z+=10) for(int x=-50;x<=50;x+=10) {
        const Vec3 p=b.bases[team]+Vec3{float(x),0,float(z)};
        if(b.build(Structure::Refinery,p,team)) return b.buildings.back().id;
    }
    check(false,"no free refinery site");
    return -1;
}

void newRefineries(Arena a) {
    auto b=idle(a);
    b.step();
    for(int team:{0,1}) {
        check(std::count_if(b.units.begin(),b.units.end(),[&](const Unit& u) {
            return u.team==team && u.role==Role::Harvester;
        })==1,"one Harvester per developed yard");
    }
    b.units.clear();
    const int sites[]={addRefinery(b,0),addRefinery(b,1)};
    const auto paid=b.credits;
    run(b,int(spec(Structure::Refinery).buildTime*tickRate)-1);
    check(b.units.empty(),"no truck before construction ends");
    b.step();
    check(b.units.size()==2 && b.credits==paid,"each new Refinery includes one free truck");
    for(int t:{0,1}) {
        const auto& u=b.units[t];
        const auto* site=b.building(sites[t]);
        check(u.team==t && u.role==Role::Harvester && u.design==spec(Role::Harvester).design &&
              u.pos==onGround(a,unloadPoint(*site)) && b.passable(u.pos) && u.gathering,
              "standard wheeled Harvester launches at its own bay");
        check(site->queue.empty() && b.queue[t].empty(),"delivery bypasses paid queue");
    }
    run(b,tickRate);
    check(b.units.size()==2 && b.units[0].field>=0 && b.units[1].field>=0,
          "new trucks dispatch themselves to ore exactly once");
}

void blockedRefinery() {
    auto b=idle();
    b.units.resize(1);
    const int id=addRefinery(b,0);
    b.units[0].pos=unloadPoint(*b.building(id));
    run(b,13*tickRate);
    check(b.units.size()==1 && b.building(id)->progress==1 && b.building(id)->harvesterPending,
          "blocker delays rollout without delaying completion");
    auto sold=b;
    check(sold.saleValue(id)==spec(Structure::Refinery).cost/2 && sold.sell(id),
          "no refund for a complimentary truck");
    sold.units.clear();
    sold.step();
    check(sold.units.empty(),"sold bay drops the waiting truck");
    auto destroyed=b;
    destroyed.units.clear();
    destroyed.buildings.back().incoming=destroyed.buildings.back().maxHp;
    destroyed.step();
    check(!destroyed.building(id) && destroyed.units.empty(),"loss on release tick cancels delivery");

    check(b.togglePower(id),"suspend blocked refinery");
    b.units.clear();
    b.step();
    check(b.units.empty() && b.togglePower(id),"disabled bay waits until reactivated");
    b.step();
    check(b.units.size()==1 && b.units[0].role==Role::Harvester,"launch once on a clear bay");
    check(b.togglePower(id) && b.togglePower(id),"cycle power");
    run(b,12*tickRate);
    check(b.units.size()==1,"power cycling cannot duplicate truck");

    b=idle();
    b.units.resize(1);
    const int enemy=addRefinery(b,1);
    auto& tech=b.units[0];
    tech.pos=unloadPoint(*b.building(enemy));
    tech.role=Role::Engineer;
    tech.range=0;
    run(b,12*tickRate);
    check(b.units.size()==1 && b.repair({tech.id},enemy),"capture a blocked bay");
    run(b,6*tickRate);
    check(!b.building(enemy)->team && b.units.empty() && !b.building(enemy)->harvesterPending,
          "capture grants no free truck");

    b=idle();
    b.units.clear();
    for(auto& site:b.buildings)
        if(site.team==1 && site.type==Structure::Refinery) site.incoming=site.maxHp;
    b.step();
    b.autoplay[1]=true;
    run(b,16*tickRate);
    check(std::count_if(b.units.begin(),b.units.end(),[](const Unit& u) {
        return u.team==1 && u.role==Role::Harvester && u.gathering;
    })==1,"AI rebuilds a destroyed Refinery with a working truck");
}

void sharedBay(Arena a) {
    auto b=idle(a);
    b.units={b.units[6]};
    check(b.produce(Role::Harvester) && b.produce(Role::Harvester),"second and third trucks");
    const int initial=b.credits[0];
    int delivered=0;
    for(int minute=0;minute<4;++minute) {
        const int before=delivered;
        for(int i=0;i<60*tickRate;++i) {
            b.step();
            delivered+=b.credits[0]-initial;
            b.credits[0]=initial;
        }
        check(delivered-before>=cargoCapacity,"trucks must yield and clear the receiving bay");
    }
    check(delivered>4800,"convoy continues on the next deposit");
}

void service() {
    auto b=idle();
    b.units.resize(2);
    auto& crew=b.units[0];
    auto& patient=b.units[1];
    crew.role=Role::Engineer;
    crew.range=patient.range=0;
    crew.pos={0,0,50};
    patient.pos={10,0,50};
    patient.hp-=500;
    float before=patient.hp;
    check(b.repair({crew.id},patient.id),"assign engineer to vehicle");
    run(b,tickRate);
    check(std::abs(patient.hp-before-35)<.1f && crew.servicing,"engineer field rate");
    b.stop({crew.id});
    crew.role=Role::RepairTruck;
    before=patient.hp;
    check(b.repair({crew.id},patient.id),"assign repair truck");
    run(b,tickRate);
    check(std::abs(patient.hp-before-110)<.1f,"crane rate");
    run(b,5*tickRate);
    check(patient.hp==patient.maxHp && !crew.servicing && b.units.size()==2,"repair and release");
    auto& hq=b.buildings[0];
    hq.hp-=1600;
    check(!b.repair({crew.id},hq.id),"truck cannot restore a building");
    crew.role=Role::Engineer;
    crew.pos=hq.pos+Vec3{20,0,0};
    check(b.repair({crew.id},hq.id),"restore building");
    run(b,3*tickRate-1);
    check(hq.hp<hq.maxHp && crew.servicing,"engineer works outside building");
    b.step();
    check(hq.hp==hq.maxHp && b.units.size()==1,"full repair consumes engineer");

    b=idle();
    b.units.resize(1);
    auto& tech=b.units.front();
    tech.role=Role::Engineer;
    tech.range=0;
    const auto id=tech.id;
    auto& factory=b.buildings[6];
    check(factory.type==Structure::Factory && factory.team==1,"capture test setup");
    factory.rallySet=true;
    factory.rally=factory.pos+Vec3{0,0,55};
    tech.pos=factory.pos+Vec3{0,0,20};
    check(b.produce(Role::FlameTank,1) && b.repair({id},factory.id),"engineer takeover order");
    run(b,2*tickRate);
    check(tech.capturing && tech.servicing && tech.serviceProgress>.39f && factory.team==1,"timed takeover");
    b.stop({id});
    check(tech.serviceProgress==0 && tech.repairId<0,"stop resets capture");
    b.repair({id},factory.id);
    run(b,5*tickRate-1);
    check(factory.team==1,"no early transfer");
    auto interrupted=b;
    interrupted.units.front().incoming=5000;
    interrupted.step();
    check(interrupted.building(factory.id)->team==1 && !interrupted.find(id),"last tick lethal hit interrupts capture");
    b.step();
    check(!factory.rallySet && factory.rally==Vec3{},"capture clears the former owner's rally point");
    check(!b.find(id) && factory.team==0 && factory.queue.empty() && b.queue[1].empty() &&
          b.demand[0]==85 && b.demand[1]==25,"transfer ownership, queue and power");
    check(factory.builder==1 && victoryTarget(factory,b.settings.victory),
          "stolen factory counts toward the new owner's survival");
    for(auto& site:b.buildings) if(!site.team && site.id!=factory.id) site.incoming=site.hp;
    b.step();
    check(b.winner<0 && !b.defeated[0],"a captured factory alone prevents defeat");
    for(auto& site:b.buildings) if(!site.team) site.incoming=site.hp;
    b.step();
    check(b.winner==1,"losing the captured factory ends the match");
    b=idle();
    b.units.resize(1);
    b.units[0].role=Role::Engineer;
    b.units[0].range=0;
    b.units[0].pos=b.bases[1]+Vec3{0,0,20};
    check(b.repair({b.units[0].id},b.buildings[1].id),"capture HQ order");
    auto headquarters=b;
    headquarters.settings.victory=VictoryRule::Headquarters;
    run(headquarters,5*tickRate);
    check(headquarters.winner==0,"capturing last headquarters wins in headquarters mode");
    run(b,5*tickRate);
    check(b.winner<0 && !b.defeated[1] && !b.buildings[1].team,
          "capturing headquarters leaves other enemy bases active in all-bases mode");
    for(auto& site:b.buildings) if(site.team==1) site.incoming=site.hp;
    b.step();
    check(b.winner==0,"clearing the remaining enemy bases wins");
}

void fire() {
    auto b=idle();
    b.units.clear();
    check(b.produce(Role::RepairTruck) && b.produce(Role::FlameTank),"factory supports specialist vehicles");
    run(b,18*tickRate);
    check(b.units.size()==2 && b.units.back().role==Role::FlameTank,"specialist deployment");
    auto ally=b.units[0], tank=b.units[1];
    tank.pos={0,0,50};
    ally.pos={0,0,38};
    Unit target=ally;
    target.id=tank.id+1;
    target.team=1;
    target.pos={0,0,26};
    Unit splash=target;
    splash.id++;
    splash.role=Role::Rifleman;
    splash.pos={3,0,35};
    b.units={ally,tank,target,splash};
    b.updateSight();
    check(b.attack({tank.id},target.id),"flame target in shared vision");
    b.step();
    check(b.units[0].hp==ally.hp && b.units[2].hp==target.hp-39 && b.units[3].hp==splash.hp-42 &&
          b.effects.back().kind==Fx::Flame,"flame plume, splash and friendly immunity");
    b.units[1].incoming=3000;
    b.buildings[3].incoming=10000;
    b.step();
    int wrecks=0;
    for(auto& e:b.effects) if(e.kind==Fx::Wreck) {
        ++wrecks;
        if(e.structure==Structure::Count) check(e.role==Role::FlameTank && e.design==tank.design,"vehicle wreck parts");
        else check(e.structure==Structure::Factory && e.duration>2,"large structure destruction");
    }
    check(wrecks==2,"wreck count");
}
}

int main() {
    for(int i=0;i<titan::arenaCount;++i) {
        grid(Arena(i));
        ore(Arena(i));
        sharedBay(Arena(i));
        newRefineries(Arena(i));
    }
    blockedRefinery();
    chassis();
    service();
    fire();
    std::puts("Construction grid, ore, chassis, support and flame checks passed.");
}
