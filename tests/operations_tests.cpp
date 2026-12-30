#include "developed.hpp"
#include "keys.hpp"
#include "layout_ui.hpp"
#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace {
using namespace tc;
void check(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}
void step(Battle& b,int ticks) {
    for(int i=0;i<ticks;++i)b.step();
}
void click(Client& c,int command) {
    const LayoutUI layout(c);
    auto r=layout.px(layout.box(command));
    const Vec2 p{r.x+.5f*r.w,r.y+.5f*r.h};
    check(c.action(p)==command,"control hit test");
    c.pointer(p);
    c.press(0,false);
    c.release(0,false);
}
void hold(Client& c,int seconds) {
    auto& b=c.battle;
    // The timer counts full simulation ticks. Leave AI away from the rings.
    step(b,seconds*tickRate-1);
    check(b.winner<0 && b.missionProgress==seconds*tickRate-1,"early objective win");
    c.tick();
    check(c.panel==Panel::Result && b.winner==0,"objective victory and debrief");
}

void campaign() {
    auto player=std::make_unique<Client>();
    Client& c=*player;
    c.audio.mute(true);
    c.camera.width=1920;
    c.camera.height=1080;
    c.reset(Arena::Jungle);
    c.goHome(false);
    click(c,FrontCampaign);
    auto& b=c.battle;
    check(c.staging && b.arena==Arena::Pier && b.settings.mission==1 &&
          !b.night && b.settings.difficulty[1]==Difficulty::Easy &&
          b.settings.doctrine[0]==Doctrine::Union,"campaign opens on the pier");
    c.key(VK_SPACE,false,false);
    b.autoplay.fill(false);
    b.relays[1].owner=0;
    c.tick();
    check(!b.missionProgress,"only drill C counts at the port");
    b.relays[2].owner=0;
    step(b,9);
    check(b.missionProgress==9,"acquiring drill C starts the timer");
    b.relays[2].owner=-1;
    c.tick();
    check(!b.missionProgress,"losing drill C clears progress");
    b.relays[2].owner=0;
    hold(c,45);

    click(c,Resume);
    check(c.staging && b.arena==Arena::Polar && b.settings.mission==2 && b.night &&
          b.settings.doctrine[0]==Doctrine::Caravan && !b.missionProgress &&
          !b.stats[0].income,"polar operation resets counters and changes doctrine");
    c.key(VK_SPACE,false,false);
    b.autoplay.fill(false);
    b.relays[0].owner=b.relays[1].owner=0;
    step(b,10);
    check(!b.missionProgress,"two drills are insufficient");
    b.relays[3].owner=0;
    step(b,6);
    check(b.missionProgress==6,"any three drills qualify");
    b.relays[0].owner=1;
    c.tick();
    check(!b.missionProgress,"interrupted three-drill hold");
    b.relays[4].owner=0;
    hold(c,60);

    click(c,Resume);
    check(c.staging && b.settings.mission==3 && b.arena==Arena::Canyon && !b.night &&
          b.settings.players==3 && b.allied(1,2) && !b.allied(0,2) &&
          b.settings.victory==VictoryRule::Headquarters,"final two-army headquarters mission");
    c.key(VK_SPACE,false,false);
    b.autoplay.fill(false);
    for(auto& site:b.buildings) if(site.team==1) site.incoming=site.hp;
    c.tick();
    check(b.winner<0 && b.defeated[1] && !b.defeated[2],"second enemy HQ still stands");
    for(auto& site:b.buildings) if(site.team==2) site.incoming=site.hp;
    c.tick();
    check(b.winner==0 && c.panel==Panel::Result,"final victory");
    c.update(2.f);
    click(c,Resume);
    check(c.panel==Panel::Main && !c.canContinue,"campaign ends at the title screen");

    c.key('C',false,false);
    check(b.settings.mission==1 && c.staging,"campaign shortcut");
    c.key(VK_F2,false,false);
    check(c.panel==Panel::Maps && !c.setup.mission,"campaign objectives do not leak into skirmish");
    c.setup.doctrine.fill(Doctrine::Standard);
    click(c,DoctrineChoice);
    click(c,DoctrineChoice+1);
    click(c,DoctrineChoice+1);
    click(c,StartMatch);
    check(!b.settings.mission && b.settings.doctrine[0]==Doctrine::Union &&
          b.settings.doctrine[1]==Doctrine::Caravan,"independent skirmish doctrines");
    auto invalid=b.settings;
    invalid.mission=4;
    check(!invalid.valid(),"unknown campaign entry");
    invalid.mission=0;
    invalid.doctrine[0]=Doctrine(99);
    check(!invalid.valid(),"unknown doctrine");
}

void generator() {
    for(auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        auto setup=preset(2);
        setup.doctrine[0]=side;
        Battle b;
        developed(b,Arena::Pier,setup);
        b.autoplay.fill(false);
        int factory=-1;
        for(auto& site:b.buildings) if(!site.team && site.type==Structure::Factory) factory=site.id;
        const int supply=b.power[0],load=b.demand[0];
        check(b.produce(Role::Tank),"start a factory job");
        step(b,10);
        const auto progress=b.building(factory)->queue.front().progress;
        check(progress>0 && b.togglePower(factory),"switch off active factory");
        check(b.power[0]==supply+(side==Doctrine::Union?45:0) &&
              b.demand[0]==load+spec(Structure::Factory).power,"only Union generates extra power");
        step(b,30);
        check(b.building(factory)->queue.front().progress==progress,"generation suspends assembly");
        check(b.togglePower(factory) && b.power[0]==supply && b.demand[0]==load,"restore factory supply");
        b.step();
        check(b.building(factory)->queue.front().progress>progress,"assembly resumes");
    }
}

void workshop() {
    Battle b;
    developed(b);
    b.autoplay.fill(false);
    b.units.resize(3);
    auto& truck=b.units[1];
    truck.role=Role::RepairTruck;
    truck.kit=spec(truck.role).kit;
    truck.design=spec(truck.role).design;
    truck.range=0;
    b.units[0].pos=truck.pos+Vec3{-8,0,0};
    b.units[2].pos=truck.pos+Vec3{8,0,0};
    const auto id=b.units[0].id,second=b.units[2].id,bay=truck.id;
    const Design target{2,1,1,0,0};
    const int initial=b.credits[0],price=refitCost(b.units[0],target);
    check(b.canRefit(id,target,bay),"ordinary repair trucks cannot refit");
    b.settings.doctrine[0]=Doctrine::Caravan;
    check(!b.canRefit(id,target,bay) && !b.canRefit(second,target,bay),"two nearby clients");
    truck.path.push_back(b.bases[0]);
    check(b.canRefit(id,target,bay),"moving truck is unavailable");
    truck.path.clear();
    auto old=truck.pos;
    truck.pos=b.bases[1];
    check(b.canRefit(id,target,bay),"distant truck is unavailable");
    truck.pos=old;
    check(!b.refit(id,target,"Jackal",bay) && b.credits[0]==initial-price,"field refit paid once");
    check(b.canRefit(second,target,bay),"one client per truck");
    b.units[0].pos=b.units[1].pos+Vec3{-19,0,0};
    b.units[2].hp-=50;
    b.units[1].repairId=second;
    step(b,20);
    check(b.find(id)->refitTicks==20,"refit progresses without a Repair pad");
    b.units[1].path.push_back(b.bases[1]);
    b.step();
    check(b.find(id)->refitPad<0 && b.credits[0]==initial && b.find(id)->design!=target,
          "truck move aborts work, refunds cost and leaves existing weapons intact");
    b.stop({bay});
    check(b.canRefit(id,target,bay),"starting a new field refit still requires 18 metres");
    b.units[0].pos=b.units[1].pos+Vec3{-8,0,0};
    check(!b.refit(id,target,"Jackal"),"automatic field bay selection");
    step(b,9*tickRate-1);
    check(b.find(id)->design!=target,"field refit takes nine seconds");
    b.step();
    const auto* upgraded=b.find(id);
    check(upgraded && upgraded->design==target && upgraded->role==Role::Custom &&
          upgraded->planName=="Jackal" && upgraded->refitPad<0 && b.credits[0]==initial-price,
          "field refit keeps the vehicle ID and installs the requested design");
}

void statistics() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay.fill(false);
    check(!b.stats[0].built && !b.stats[0].income,"initial buildings and balance do not count");
    const int source=b.units.front().id,target=b.units.back().id;
    b.dealDamage(source,0,source,100000);
    b.dealDamage(source,0,target,100000);
    b.dealDamage(source,0,target,100000);
    b.step();
    check(b.stats[0].kills==1 && !b.stats[0].lost && !b.stats[1].kills && b.stats[1].lost==1,
          "simultaneous overkill and friendly fire");
    bool started=false;
    for(int z=-45;!started && z<=45;z+=10) for(int x=-45;x<=45;x+=10)
        if(b.build(Structure::Power,b.bases[0]+Vec3{float(x),0,float(z)})){started=true;break;}
    check(started && b.stats[0].built==0,"unfinished sites excluded");
    step(b,int(spec(Structure::Power).buildTime*tickRate)+2);
    check(b.stats[0].built==1 && !b.stats[1].built,"completed construction counted once");
    b.credits[0]=b.capacity[0]-3;
    b.relays[0].owner=0;
    step(b,2*tickRate);
    check(b.stats[0].income==3,"only credited drill output counts");

    Battle yard;
    developed(yard);
    yard.autoplay.fill(false);
    auto it=std::find_if(yard.units.begin(),yard.units.end(),[](auto& u) {
        return !u.team && u.role==Role::Harvester;
    });
    check(it!=yard.units.end(),"test yard has a hauler");
    auto& hauler=*it;
    for(auto& site:yard.buildings) if(!site.team && site.type==Structure::Refinery) {
        hauler.pos=unloadPoint(site);
        hauler.dock=site.id;
    }
    yard.credits[0]=yard.capacity[0]-2;
    hauler.cargo=hauler.richCargo=1;
    hauler.returning=hauler.gathering=true;
    yard.step();
    check(yard.stats[0].income==2,"partially credited rich crystal");
    yard.credits[0]-=5;
    yard.step();
    check(yard.stats[0].income==3,"remainder counted once after freeing storage");
}
} // namespace

int main() try {
    campaign();
    generator();
    workshop();
    statistics();
    std::puts("Campaign, doctrines and match statistics passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Operations failure: %s\n",e.what());
    return 1;
}
