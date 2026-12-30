#include "developed.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void require(bool ok,const char* why) {
    if(!ok) {
        std::fprintf(stderr,"Rescue check failed: %s\n",why);
        std::exit(EXIT_FAILURE);
    }
}
void run(Battle& b,int frames) {
    for(int i=0;i<frames;++i) b.step();
}
template<typename F>
void until(Battle& b,int seconds,F condition,const char* reason) {
    for(int i=0;i<seconds*tickRate && !condition();++i) b.step();
    if(!condition()) for(const auto& u:b.units)
        std::fprintf(stderr,"id %d team %d hp %.2f (%.1f,%.1f) pad %d on %d seq %d route %zu target %d\n",
            u.id,u.team,u.hp,u.pos.x,u.pos.z,u.repairPad,int(u.onPad),u.repairSequence,u.path.size(),u.rescueTarget);
    if(!condition()) for(const auto& pad:b.buildings) if(pad.type==Structure::Repair)
        std::fprintf(stderr,"pad %d x %.1f z %.1f power %d/%d\n",pad.id,pad.pos.x,pad.pos.z,b.demand[0],b.power[0]);
    require(condition(),reason);
}
Battle yard() {
    Battle b;
    developed(b,Arena::Pier);
    b.autoplay={};
    b.units.resize(4);
    b.credits[0]=3000;
    return b;
}
int add(Battle& b,Structure type) {
    for(int z=-45;z<=45;z+=10) for(int x=-85;x<=85;x+=10)
        if(b.build(type,b.bases[0]+Vec3{float(x),0,float(z)})) {
            const int id=b.buildings.back().id;
            run(b,int(spec(type).buildTime*tickRate));
            require(b.building(id) && b.building(id)->progress==1.f,"commission site");
            return id;
        }
    require(false,"place site");
    return -1;
}
int flight(const Battle& b,int vehicle) {
    for(const auto& u:b.units) if(u.role==Role::Carrier && u.rescueTarget==vehicle) return u.id;
    return -1;
}
void occupiedExit() {
    auto b=yard();
    const int pad=add(b,Structure::Repair);
    const auto center=b.building(pad)->pos;
    const auto id=b.units.front().id;
    b.units.front().hp*=.6f;
    require(!b.queueRepair({id},pad),"repair for exit test");
    until(b,40,[&]{return b.find(id)->onPad && b.find(id)->pos.y>center.y+1.f &&
                          length(b.find(id)->pos-center)<1.3f;},"customer reaches deck");
    auto sale=b,loss=b;
    b.units[1].pos=b.find(id)->padExit;
    const auto occupied=b.units[1].pos;
    b.stop({id});
    require(!b.find(id)->onPad && b.passable(b.find(id)->pos) &&
            length(b.find(id)->pos-occupied)>unitSize(b.units[0])+unitSize(b.units[1]),
            "cancellation avoids occupied entry");
    require(sale.sell(pad),"sell occupied pad");
    loss.buildings.back().incoming=loss.buildings.back().hp;
    loss.step();
    for(const auto* battle:{&sale,&loss}) {
        const auto* u=battle->find(id);
        require(u && !u->onPad && u->repairPad<0 && !battle->building(pad) &&
                length(u->pos-onGround(battle->arena,center))<.1f,"removed pad lowers vehicle in place");
    }
}
void convoy() {
    for(int m=0;m<titan::arenaCount;++m) {
        Battle b;
        developed(b,Arena(m));
        b.autoplay={};
        b.units.resize(6);
        const int pad=add(b,Structure::Repair);
        std::vector<int> ids;
        for(auto& u:b.units) {
            u.hp-=150;
            ids.push_back(u.id);
        }
        std::reverse(ids.begin(),ids.end());
        require(!b.queueRepair(ids,pad) && b.repairQueue(pad)==6,"six members");
        until(b,90,[&] {return !b.repairQueue(pad);},"convoy cleared the pad");
        for(const auto& u:b.units)
            require(u.hp==u.maxHp && b.passable(u.pos,mobility(u)),"six members repaired");
        std::printf("map %d convoy in %.1f s\n",m,b.time-spec(Structure::Repair).buildTime);
    }
}
void groundQueue() {
    auto b=yard();
    const int pad=add(b,Structure::Repair);
    const int a=b.units[0].id, c=b.units[1].id, d=b.units[2].id;
    for(auto& u:b.units) u.hp=u.maxHp*.55f;
    const float hp=b.find(a)->hp;
    require(!b.queueRepair({d,a,c,a},pad) && b.repairQueue(pad)==3,"one reservation per client");
    b.stop({c});
    require(b.repairQueue(pad)==2 && b.find(c)->repairPad<0,"stop leaves queue");
    until(b,30,[&]{return b.find(d)->hp>.56f*b.find(d)->maxHp;},"first repair");
    require(b.find(a)->hp==hp && b.find(d)->onPad,"repair follows order rather than unit ID");
    const float before=b.find(d)->hp;
    require(b.togglePower(pad),"disable pad");
    run(b,tickRate);
    require(before==b.find(d)->hp && b.togglePower(pad),"disabled pad suspends repair");
    until(b,40,[&]{return !b.repairQueue(pad);},"two repairs finish");
    for(int id:{a,d}) {
        const auto* u=b.find(id);
        require(u && u->hp==u->maxHp && b.passable(u->pos) &&
                length(u->pos-b.building(pad)->pos)<28,"clear bay and park");
    }
    require(!b.sendToRepair(c),"repair wrench uses queue");
    until(b,20,[&]{return b.find(c)->onPad;},"board to test preemption");
    require(!b.move({c},b.find(a)->pos) && b.find(c)->repairPad<0 &&
            b.passable(b.find(c)->pos),"new order releases docked unit");
    require(!b.queueRepair({c},pad) && b.sell(pad),"sale with pending repair");
    b.step();
    require(!b.repairQueue(pad) && !b.carrierCount(0) && b.find(c)->repairPad<0,"withdraw sold bay");
}
void rescuedHarvester() {
    for(bool mining:{true,false}) {
        Battle b;
        developed(b,Arena::Pier);
        b.autoplay={};
        b.units={b.units[6]};
        const int id=b.units.front().id;
        b.stop({id});
        add(b,Structure::Repair);
        auto& truck=b.units.front();
        truck.hp=truck.maxHp*.2f;
        truck.gathering=mining;
        truck.cargo=15;
        b.credits[0]=0;
        until(b,25,[&]{return !b.find(id);},"harvester pickup");
        until(b,55,[&]{return b.find(id) && b.find(id)->repairPad<0;},"harvester released");
        require(b.find(id)->gathering==mining,"airlift preserves mining intent");
        if(mining) until(b,60,[&]{return b.find(id)->cargo==0 && b.credits[0]>=15;},"deliver rescued cargo");
        else require(b.find(id)->cargo==15 && b.find(id)->path.empty(),"parked harvester stays idle");
    }
}
void airlift() {
    auto b=yard();
    const int pad=add(b,Structure::Repair);
    require(b.carrierReady(0)==1 && b.carrierCount(0)==1 && b.count(0)==4,"free off-map reserve");
    require(!b.produce(Role::Carrier),"Helipad required for extra aircraft");
    auto& vehicle=b.units[0];
    const int id=vehicle.id;
    vehicle.role=Role::APC;
    b.units[3].role=Role::Rifleman;
    vehicle.passengers.push_back(b.units[3]);
    const int infantry=b.units[3].id;
    b.units.pop_back();
    vehicle.hp=.31f*vehicle.maxHp;
    run(b,tickRate);
    require(flight(b,id)<0,"healthy enough to stay");
    b.units[0].hp=.30f*b.units[0].maxHp;
    b.step();
    const int craft=flight(b,id);
    require(craft>=0 && b.carrierReady(0)==0 && mobility(*b.find(craft))==Mobility::Air,"dispatch at thirty percent");
    b.units[0].patrolling=true;
    b.units[0].patrolStart=b.units[0].pos;
    b.units[0].patrolEnd=b.units[0].pos+Vec3{10,0,0};
    b.units[0].triage=true;
    until(b,25,[&]{return b.airlift(craft)!=nullptr;},"pickup");
    require(!b.airlift(craft)->patrolling && !b.airlift(craft)->triage,"airlift cancels field orders");
    require(!b.find(id) && b.airlift(craft)->id==id && b.find(craft)->repairPad==pad &&
            b.airlift(craft)->passengers.front().id==infantry,"carried APC leaves combat, preserving crew");
    until(b,25,[&]{return b.find(id)!=nullptr;},"drop-off");
    require(b.find(id)->onPad && b.find(id)->passengers.front().id==infantry,"same APC and crew");
    until(b,35,[&]{return !b.repairQueue(pad) && b.carrierReady(0)==1;},"aircraft departs and workshop clears");
    require(!b.find(craft) && b.find(id)->hp==b.find(id)->maxHp && b.passable(b.find(id)->pos),"vehicle restored");
}
void replacements() {
    auto b=yard();
    add(b,Structure::Helipad);
    require(!b.produce(Role::Carrier),"repair pad required");
    add(b,Structure::Repair);
    const int balance=b.credits[0];
    require(b.produce(Role::Carrier),"order extra aircraft");
    run(b,int(spec(Role::Carrier).buildTime*tickRate));
    require(b.carrierReady(0)==2 && b.credits[0]==balance-spec(Role::Carrier).cost,"extra joins reserve");
    const int a=b.units[0].id,c=b.units[1].id;
    b.units[0].hp=b.units[1].hp=100;
    b.step();
    const int ca=flight(b,a),cc=flight(b,c);
    require(ca>=0 && cc>=0 && ca!=cc && !b.carrierReady(0),"one dispatch per casualty");
    until(b,25,[&]{return b.airlift(ca) && b.airlift(cc);},"two simultaneous lifts");
    for(auto& u:b.units) if(u.role==Role::Carrier) u.incoming=10000;
    b.step();
    require(!b.find(a) && !b.find(c) && !b.carrierCount(0),"shoot-down destroys slung loads");
    run(b,30*tickRate-1);
    require(!b.carrierCount(0),"replacement is delayed");
    b.step();
    require(b.carrierReady(0)==1,"one replacement per pad");
    run(b,31*tickRate);
    require(b.carrierCount(0)==1 && b.carrierReady(0)==1,"extra aircraft are not replaced");
}
void routing() {
    auto b=yard();
    const int first=add(b,Structure::Repair);
    const int second=add(b,Structure::Repair);
    require(b.carrierReady(0)==2 && b.power[0]>=b.demand[0],"two pads provide two aircraft");
    const int ground=b.units[0].id,casualty=b.units[1].id;
    b.units[0].hp=70;
    require(!b.queueRepair({ground},first),"priority to explicit repair");
    until(b,20,[&]{return b.find(ground)->onPad;},"ground client ahead");
    b.units[1].hp=90;
    b.step();
    const int carrier=flight(b,casualty);
    until(b,12,[&]{return b.airlift(carrier)!=nullptr;},"second pickup");
    require(b.find(carrier)->repairPad==second && b.repairQueue(first)==1 &&
            b.repairQueue(second)==1,"prefer idle pad");
    require(b.sell(second),"remove reserved pad");
    run(b,2*tickRate);
    require(b.airlift(carrier) && b.find(carrier)->repairPad==first &&
            b.repairQueue(first)==2 && !b.find(casualty),"remain airborne at occupied alternative");
    until(b,35,[&]{return b.find(casualty)!=nullptr;},"ground exits, loaded craft delivers");
    require(b.find(ground)->hp==b.find(ground)->maxHp && !b.find(ground)->onPad &&
            b.find(casualty)->onPad,"single service slot");
    require(b.sell(first),"sell while repairing");
    b.step();
    require(b.passable(b.find(casualty)->pos) && b.find(casualty)->repairPad<0,"ground customer safely released");
}
void emergencyLanding() {
    auto b=yard();
    const int pad=add(b,Structure::Repair);
    b.units[0].hp=1;
    const int id=b.units[0].id;
    b.step();
    const int carrier=flight(b,id);
    until(b,25,[&]{return b.airlift(carrier)!=nullptr;},"in flight for pad-loss test");
    b.buildings.back().incoming=5000;
    until(b,25,[&]{return b.find(id) && !b.find(carrier);},"emergency landing and departure");
    require(!b.building(pad) && !b.carrierCount(0) && b.find(id)->hp==1 &&
            b.passable(b.find(id)->pos),"last pad lost, no orphaned cargo");
}
}
int main() {
    rescuedHarvester();
    occupiedExit();
    convoy();
    groundQueue();
    airlift();
    replacements();
    routing();
    emergencyLanding();
    std::puts("Repair queues, paid and replacement aircraft, diversions, crew and emergency drops passed.");
}
