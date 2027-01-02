#include "net_orders.hpp"
#include "developed.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

namespace {
using namespace tc;
using Bytes=std::vector<std::uint8_t>;

void check(bool ok,const char* why) {
    if(!ok) {
        std::fprintf(stderr,"Network orders: %s\n",why);
        std::exit(EXIT_FAILURE);
    }
}
void word(Bytes& bytes,std::size_t offset,unsigned value) {
    for(int i=0;i<4;++i) bytes.at(offset+i)=std::uint8_t(value>>(8*i));
}
void replay() {
    Battle local;
    local.reset(Arena::Pier);
    local.autoplay={};
    const auto peer=std::make_unique<Battle>(local);
    Bytes stream;
    NetOrders orders(local,&stream);
    const int actor=local.units.front().id;
    Animal deer;
    deer.hp=deer.stats().hp;
    deer.pos=deer.home=local.units.front().pos-Vec3{0,0,9};
    local.wildlife=peer->wildlife={deer};
    check(orders.attack({actor},animalTargetBase) && NetOrders::apply(*peer,stream) &&
          peer->find(actor)->focus==animalTargetBase,"replay direct fire on wildlife");
    stream.clear();
    const auto p=local.bases[0]+Vec3{40.f*titan::coasts[int(local.arena)].side,0,0};
    check(orders.setStance({actor},Stance::Hold),"local stance");
    check(stream.size()==14,"nested stop recorded twice");
    check(orders.build(Structure::Factory,p),"new local factory");
    check(NetOrders::apply(*peer,stream),"apply tick");
    check(peer->find(actor)->stance==Stance::Hold && peer->credits==local.credits &&
          peer->buildings.back().type==Structure::Factory,"state mismatch");
    local.buildings.back().progress=peer->buildings.back().progress=1;
    stream.clear();
    Design d;
    d.drive=1;
    const std::string label="Panzer 42 / Сталь";
    check(orders.produce(Role::Custom,0,d,label),"order custom plan");
    check(orders.produce(Role::Tank) && orders.cancelOrder(Role::Tank),"stock queue and cancel");
    check(NetOrders::apply(*peer,stream),"replay production");
    const auto& queue=peer->buildings.back().queue;
    check(queue.size()==1 && queue.front().design==d && queue.front().planName==label &&
          peer->credits==local.credits,"wrong plan, name or charge");

    // Exercise the remaining actions. Requests that have become impossible in the
    // intervening simulation are ordinary gameplay failures, not protocol errors.
    stream.clear();
    const int old=12345;
    orders.move({actor},peer->units.front().pos,true,Formation::Wedge,March::Patrol);
    orders.stop({actor});
    const auto accepted=stream;
    orders.repair({actor},old);
    orders.attack({old},streetTargetBase,true);
    orders.harvest({old},local.fields.front().pos);
    orders.enter({old},old);
    check(!orders.evacuate(old),"evacuated a missing site");
    orders.embark({actor},old);
    orders.unload({old});
    orders.queueRepair({old},old);
    orders.sendToRepair(old);
    orders.refit(old,d,label);
    orders.toggleSiege({old});
    check(orders.deployVehicle(old),"deployed a missing truck");
    orders.layMines({old});
    orders.cityOrder({old},0);
    orders.approachDepot({old},1);
    check(orders.extendWall(old,p)<0,"unknown wall anchor");
    orders.sell(old);
    orders.togglePower(old);
    orders.toggleRepair(old);
    orders.setRally(old,p);
    orders.clearRally(old);
    check(stream==accepted && NetOrders::apply(*peer,stream),"refused actions changed the prefix");
    check(NetOrders::apply(*peer,{}),"idle frame");

    // An engineer captures the factory after its power switch was queued.
    // The following unrelated order must still reach its original owner.
    stream.clear();
    const auto factory=local.buildings.back().id;
    check(orders.togglePower(factory) && orders.setStance({actor},Stance::Defensive),"orders before capture");
    peer->buildings.back().team=1;
    check(NetOrders::apply(*peer,stream) && !peer->building(factory)->disabled &&
          peer->find(actor)->stance==Stance::Defensive,"capture interrupted the tick or changed hostile power");
    check(NetOrders(*peer,nullptr).setStance({actor},Stance::Aggressive) &&
          peer->find(actor)->stance==Stance::Aggressive,"offline delegation");

    stream.clear();
    Vec3 cell{};
    bool found=false;
    for(int z=-40;z<=40 && !found;z+=10) for(int x=-50;x<=30 && !found;x+=10) {
        cell=snapBuild(Structure::Wall,local.bases[0]+Vec3{float(x),0,float(z)});
        found=!local.canBuild(Structure::Wall,cell) && !local.canBuild(Structure::Wall,cell+Vec3{buildCell,0,0});
    }
    check(found,"wall plot");
    const auto anchor=orders.extendWall(-1,cell);
    check(anchor>0 && !stream.empty(),"initial wall tag");
    auto bad=stream;
    word(bad,5,unsigned(-2));
    check(!NetOrders::apply(*peer,bad),"invalid wall sentinel");
    const auto length=stream.size();
    check(orders.extendWall(-1,cell)<0 && stream.size()==length,"blocked wall retained in packet");
    const auto end=cell+Vec3{buildCell,0,0};
    check(orders.extendWall(anchor,end)>0 && NetOrders::apply(*peer,stream) &&
          peer->wallAt(cell)>0 && peer->wallAt(end)>0,"connected wall tags");
}

void factionOrders() {
    for(const auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        Battle host;
        host.reset(Arena::Pier);
        host.autoplay={};
        host.settings.doctrine[0]=side;
        host.credits[0]=3000;
        const auto p=host.bases[0];
        check(host.build(Structure::Factory,p+Vec3{40.f*titan::coasts[int(host.arena)].side,0,0}),
              "build a factory before issuing faction orders");
        host.buildings.back().progress=1;
        auto peer=std::make_unique<Battle>(host);
        Bytes stream;
        NetOrders orders(host,&stream);
        const auto facility=factionBuilding(side);
        Vec3 plot{};
        bool found=false;
        for(int z=-50;z<=50 && !found;z+=10) for(int x=-50;x<=50 && !found;x+=10) {
            plot=snapBuild(facility,p+Vec3{float(x),0,float(z)});
            found=!host.canBuild(facility,plot);
        }
        check(found,"no free faction plot near HQ");
        check(orders.build(facility,plot),"local faction building");
        check(NetOrders::apply(*peer,stream),"decode faction building");
        check(peer->buildings.back().type==facility && peer->credits==host.credits,"network faction building");
        host.buildings.back().progress=peer->buildings.back().progress=1;
        stream.clear();
        const auto rig=signature(side);
        auto hybrid=rig;
        hybrid.drive=1;
        check(orders.produce(Role::Custom,0,rig) && orders.cancelOrder(Role::Custom,rig) &&
              orders.produce(Role::Custom,0,rig) && orders.produce(Role::Custom,0,hybrid,"Hybrid") &&
              NetOrders::apply(*peer,stream),"stock and modified faction orders");
        check(peer->pending(Role::Custom,rig)==1 && peer->pending(Role::Custom,hybrid,"Hybrid")==1 &&
              peer->credits==host.credits,"matching faction queues and credits");
        host.credits[0]=peer->credits[0]=3000;
        for(auto type:{fortFor(side),wallFor(side),side==Doctrine::Standard?Structure::LaserTower:Structure::Barracks,
                       Structure::Radar,Structure::CounterBattery}) {
            stream.clear();
            bool ordered=false;
            for(int z=-50;z<=50 && !ordered;z+=10) for(int x=-50;x<=50 && !ordered;x+=10) {
                plot=snapBuild(type,p+Vec3{float(x),0,float(z)});
                if(!host.canBuild(type,plot)) ordered=orders.build(type,plot);
            }
            check(ordered && NetOrders::apply(*peer,stream) && peer->buildings.back().type==type &&
                  peer->credits==host.credits,"synchronized faction fortifications");
            host.buildings.back().progress=peer->buildings.back().progress=1;
        }
        stream.clear();
        const auto specialist=specialistTank(side);
        check(orders.produce(specialist,0,{}) && NetOrders::apply(*peer,stream) &&
              peer->pending(specialist)==1 && host.credits==peer->credits,
              "networked specialist production");
        if(side!=Doctrine::Caravan) {
            stream.clear();
            check(orders.produce(Role::Listener,0,{}) && NetOrders::apply(*peer,stream) &&
                  peer->pending(Role::Listener)==1 && host.credits==peer->credits,
                  "networked antenna production");
        }
        if(side==Doctrine::Caravan) {
            stream.clear();
            check(orders.produce(Role::Grenadier,0,{}) && NetOrders::apply(*peer,stream) &&
                  peer->pending(Role::Grenadier)==1 && host.credits==peer->credits,
                  "networked grenadier production");
        }
    }
}
void lateOrders() {
    Battle b;
    developed(b);
    b.autoplay={};
    b.settings.doctrine[0]=Doctrine::Caravan;
    auto& truck=b.units[1];
    truck.role=Role::RepairTruck;
    truck.range=0;
    b.units[0].pos=truck.pos+Vec3{-8,0,0};
    const int id=b.units[0].id, bay=truck.id;
    b.units[2].role=Role::Minelayer;
    b.units[2].ready[0]=b.ticks+1;
    const int miner=b.units[2].id;
    b.credits[0]=0;
    Bytes stream;
    NetOrders orders(b,&stream);
    const Design d{2,1,1,0,0};
    check(orders.refit(id,d,"Jackal",bay) && orders.layMines({miner}) && stream.empty(),
          "a refused order remained queued");
    b.step();
    b.credits[0]=100;
    check(NetOrders::apply(b,stream) && b.credits[0]==100 && b.find(id)->refitPad<0 &&
          b.mines.empty(),"rejected orders ran after income and reload");
    auto peer=std::make_unique<Battle>(b);
    check(!orders.refit(id,d,"Jackal",bay) && !orders.layMines({miner}) &&
          NetOrders::apply(*peer,stream) && peer->credits[0]==55 &&
          peer->find(id)->refitPad==bay && peer->mines.size()==1,"explicit retry did not execute");
}
void malformed() {
    Battle local;
    local.reset(Arena::Pier);
    local.autoplay={};
    const int actor=local.units.front().id;
    const int foe=local.units.back().id;
    const int enemyHQ=local.buildings.back().id;
    check(local.buildings.back().team==1,"enemy HQ fixture");
    const auto peer=std::make_unique<Battle>(local);
    const auto before=peer->find(actor)->stance;
    Bytes prefix;
    check(NetOrders(local,&prefix).setStance({actor},Stance::Hold),"valid prefix");
    check(before!=Stance::Hold && local.find(foe)->team,"invalid test setup");
    auto reject=[&](Bytes tail,const char* why) {
        auto bytes=prefix;
        bytes.insert(bytes.end(),tail.begin(),tail.end());
        check(!NetOrders::apply(*peer,bytes) && peer->find(actor)->stance==before,why);
    };
    for(std::size_t n=1;n<prefix.size();++n) reject(Bytes(prefix.begin(),prefix.begin()+n),"partial record accepted");
    auto bad=prefix;
    bad.front()=255;
    reject(bad,"unknown opcode");
    bad=prefix; word(bad,1,0xffffffff);
    reject(bad,"oversized record");
    bad=prefix; word(bad,5,0xffffffff);
    reject(bad,"oversized selection");
    bad=prefix; word(bad,9,foe);
    const auto theirStance=peer->find(foe)->stance;
    check(NetOrders::apply(*peer,bad) && peer->find(foe)->stance==theirStance,"foreign unit received order");
    bad=prefix; bad.back()=255;
    reject(bad,"invalid stance");
    Bytes stream;
    NetOrders orders(local,&stream);
    check(!orders.toggleRepair(local.buildings.front().id) && stream.empty(),"full HQ repair refused");
    local.buildings.front().hp-=10;
    check(orders.toggleRepair(local.buildings.front().id),"repair payload");
    word(stream,5,local.buildings.back().id);
    check(NetOrders::apply(*peer,stream) && !peer->buildings.back().repairing,"foreign building received order");
    stream.clear();
    orders.move({actor},local.units.front().pos);
    bad=stream; word(bad,13,0x7fc00000);
    reject(bad,"NaN coordinate");
    bad=stream; bad[25]=2;
    reject(bad,"invalid boolean");
    stream.clear();
    check(!orders.produce(Role::Tank) && !orders.cancelOrder(Role::Tank) && stream.empty(),
          "a rejected purchase or refund was recorded");
    const auto p=local.bases[0]+Vec3{40.f*titan::coasts[int(local.arena)].side,0,0};
    check(local.build(Structure::Factory,p),"factory for production payload");
    local.buildings.back().progress=1;
    check(orders.produce(Role::Custom,0,{},"Тест"),"valid production payload");
    bad=stream; word(bad,6,1);
    reject(bad,"foreign production seat");
    bad=stream; bad[10]=255;
    reject(bad,"bad design");
    bad=stream; bad.back()=0xc0;
    reject(bad,"invalid UTF-8");
    reject(Bytes(NetOrders::tickBudget,0),"oversized tick");
    stream.clear();
    orders.setStance({actor,actor},Stance::Hold);
    orders.move({actor},{std::numeric_limits<float>::infinity(),0,0});
    orders.produce(Role::Custom,0,{},std::string(97,'A'));
    orders.produce(Role::Custom,0,{},"\xed\xa0\x80");
    orders.enter({foe},123,1);
    orders.stop({foe});
    orders.sell(enemyHQ);
    check(stream.empty(),"invalid local input was recorded");
    stream.assign(NetOrders::tickBudget-1,0);
    const auto balance=local.credits;
    check(orders.extendWall(-1,local.bases[0])<0 && local.credits==balance &&
          stream.size()==NetOrders::tickBudget-1,"overflow accepted a wall");
    check(!orders.setStance({actor},Stance::Aggressive) && local.find(actor)->stance==Stance::Hold &&
          stream.size()==NetOrders::tickBudget-1,"budget overflow altered prediction");
}
}

int main() {
    replay();
    factionOrders();
    lateOrders();
    malformed();
}
