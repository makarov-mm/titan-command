#include "developed.hpp"
#include "convoy.hpp"
#include "keys.hpp"
#include "layout_ui.hpp"
#include <algorithm>
#include <chrono>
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
    if(c.action(p)!=command) std::fprintf(stderr,"Expected control %d, hit %d in lesson %d at %.1f,%.1f\n",
                                         command,c.action(p),c.battle.missionProgress,p.x,p.y);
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

void training() {
    namespace fs=std::filesystem;
    auto player=std::make_unique<Client>();
    auto& c=*player;
    c.audio.mute(true);
    c.camera.width=1920;
    c.camera.height=1080;
    c.reset(Arena::Pier);
    c.goHome(false);
    click(c,FrontTraining);
    auto& b=c.battle;
    check(c.training() && !c.staging && !b.autoplay[1] && !b.missionProgress &&
          b.settings.compact==2 && b.settings.victory==VictoryRule::Headquarters,"quiet training start");
    auto until=[&](int objective,int seconds) {
        for(int i=0;i<seconds*tickRate && b.missionProgress<objective && b.winner<0;++i) c.stepWorld();
        if(b.missionProgress!=objective) {
            std::fprintf(stderr,"Training stopped at %d, expected %d, credits %d, winner %d\n",
                         b.missionProgress,objective,int(b.credits[0]),b.winner);
            throw std::runtime_error("training progress");
        }
    };
    auto place=[&](Structure type) {
        for(int z=-44;z<=24;z+=2) for(int x=-90;x<=90;x+=2) {
            if(b.build(type,b.bases[0]+Vec3{float(x),0,float(z)})) return b.buildings.back().id;
        }
        throw std::runtime_error("training construction");
    };
    place(Structure::Power);
    until(1,30);
    place(Structure::Refinery);
    until(2,30);
    until(3,120);
    check(b.stats[0].income>0,"real delivery completes the lesson");
    place(Structure::Factory);
    until(4,45);
    click(c,Workshop);
    const auto temp=fs::temp_directory_path()/("tc-lesson-"+std::to_string(processId())+
                    "-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(temp),"private blueprint directory");
    c.profile.file=temp/"profile";
    c.profile.campaign=11;
    c.savePlan();
    Profile reread;
    reread.read(c.profile.file);
    check(reread.campaign==11 && reread.plans==c.profile.plans,"chapter and design share the profile");
    fs::remove(c.profile.file);
    fs::remove(fs::path(c.profile.file)+=".bak");
    fs::remove(temp);
    c.profile.file.clear();
    check(b.missionProgress==5 && c.tab==Tab::Designs && c.lessonTarget()>=Card,"training design saved");
    click(c,c.lessonTarget());
    until(6,60);
    std::vector<int> armor,infantry;
    for(const auto& u:b.units) if(!u.team) {
        if(u.role==Role::Tank) armor.push_back(u.id);
        if(u.role==Role::Rifleman) infantry.push_back(u.id);
    }
    check(armor.size()==2 && !infantry.empty(),"training squad");
    click(c,LessonPanel);
    check(!b.move(armor,b.relays[1].pos,false),"send tanks to drill");
    until(7,150);
    const int bunker=place(Structure::Bunker);
    for(int i=0;i<30*tickRate;++i) c.stepWorld();
    check(b.enter(infantry,bunker),"garrison the bunker");
    until(8,60);
    auto copy=std::make_unique<Battle>();
    SectorMap map;
    check(archive::decode(archive::encode(b,c.charts.active),*copy,map) &&
          copy->missionProgress==8 && !copy->autoplay[1],"resume the right lesson");
    place(Structure::Repair);
    for(int i=0;i<30*tickRate;++i) c.stepWorld();
    check(!b.sendToRepair(armor.front()),"dispatch practice tank");
    until(9,150);
    check(std::any_of(b.units.begin(),b.units.end(),[](const Unit& u) {
        return u.team==1 && u.role==Role::Rifleman && !u.path.empty();
    }),"inbound raid");
    check(!b.move(armor,b.bases[0],true),"defend the base");
    until(10,180);
    for(auto& site:b.buildings) if(site.team==1 && site.type==Structure::HQ) site.incoming=site.hp*2;
    c.tick();
    check(b.winner==0 && c.panel==Panel::Result,"training debrief");
    for(int i=0;i<120 && c.showingFinalBlast();++i) c.update(1.f/30);
    click(c,Resume);
    check(c.panel==Panel::Main,"training returns to title");
    click(c,FrontTraining);
    click(c,LessonSkip);
    check(b.missionProgress==1,"repeat and skip a lesson");
}

void campaignGoals() {
    using namespace convoy;
    auto world=std::make_unique<Battle>();
    auto& b=*world;
    std::array<int,3> roster{};
    for(int id=1;id<=campaignCount;++id) {
        const auto& m=missions[id-1];
        const auto settings=rules(id);
        check(settings.valid() && settings.mission==id,"legal campaign roster");
        check(hasTranslation(m.title) && hasTranslation(m.briefing) && hasTranslation(m.task),"translated mission");
        b.reset(m.arena,settings);
        b.autoplay.fill(false);
        if(id<=15) ++roster[int(m.side)];
        for(int p=1;p<settings.players;++p)
            check(!b.allied(0,p) && b.allied(1,p),"campaign alliances");
        if(m.goal==Goal::Command) {
            for(auto& site:b.buildings) if(site.team) site.incoming=2*site.hp;
            b.step();
            check(b.winner==0,"both command posts defeated");
            continue;
        }
        auto site=[&](Structure type) {
            auto& v=b.buildings.emplace_back();
            v.team=0;
            v.hp=100;
            v.progress=1;
            v.type=type;
        };
        auto unit=[&](Role role,int count) {
            for(int i=0;i<count;++i) {
                auto& v=b.units.emplace_back();
                v.team=0;
                v.hp=100;
                v.role=role;
                v.deployment=1;
                if(role==Role::Custom) v.design=signature(Doctrine::Union);
            }
        };
        const bool money=m.goal==Goal::Income;
        const int limit=money?m.target:m.target*tickRate;
        b.missionProgress=limit-1;
        if(m.goal==Goal::Relief) b.buildings.front().hp=0;
        advance(b);
        check(!b.missionProgress && b.winner<0,"unmet objective cancels timer");
        b.buildings.front().hp=100;
        for(auto& drill:b.relays) drill.owner=0;
        if(m.goal==Goal::Foundry || m.goal==Goal::Relay || m.goal==Goal::Salvage) {
            site(m.goal==Goal::Relay?Structure::RelayPost:
                 m.goal==Goal::Salvage?Structure::SalvageYard:Structure::Forge);
            if(m.goal==Goal::Foundry) {site(Structure::Factory);site(Structure::Factory);}
            b.power[0]=0;
            b.demand[0]=1;
            advance(b);
            check(!b.missionProgress,"unpowered equipment does not count");
            b.power[0]=1000;
        }
        if(m.goal==Goal::Fleet) unit(Role::Corvette,3);
        if(m.goal==Goal::Extraction) unit(Role::LandingCraft,2);
        if(m.goal==Goal::Steel) unit(Role::Custom,4);
        if(m.goal==Goal::Scouts) unit(Role::Surveyor,2);
        if(m.goal==Goal::Fleet || m.goal==Goal::Extraction || m.goal==Goal::Steel || m.goal==Goal::Scouts) {
            b.units.back().hp=0;
            b.missionProgress=limit-1;
            advance(b);
            check(!b.missionProgress,"lost escort breaks hold");
            b.units.back().hp=100;
        }
        b.missionProgress=limit-2;
        b.stats[0].income=limit-1;
        advance(b);
        check(b.winner<0 && b.missionProgress==limit-1,"one tick or credit short");
        ++b.stats[0].income;
        advance(b);
        check(b.winner==0,"secondary victory met");
    }
    check(roster==std::array<int,3>{5,5,5},"five operations per faction before finale");
    auto player=std::make_unique<Client>();
    auto& c=*player;
    c.audio.mute(true);
    c.camera.resize(1920,1080);
    c.startMission(campaignCount);
    c.staging=false;
    for(auto& site:c.battle.buildings) if(site.team) site.incoming=site.hp*2;
    c.tick();
    check(c.battle.winner==0 && c.panel==Panel::Result,"final victory");
    c.update(2.f);
    click(c,Resume);
    check(c.panel==Panel::Main && !c.canContinue,"final chapter ends at the title screen");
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
    check(c.staging && b.settings.mission==4 && c.profile.campaign==4,"opening act leads to Standard");
    click(c,MissionNext);
    check(c.staging && b.settings.mission==5 && b.arena==Arena::Concrete,"next briefing");
    click(c,MissionPrev);
    check(c.staging && b.settings.mission==4,"previous briefing");
    c.goHome(false);
    c.key('C',false,false);
    check(b.settings.mission==4 && c.staging,"campaign shortcut resumes first unfinished operation");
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
    invalid.mission=trainingMission+1;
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
    training();
    campaign();
    campaignGoals();
    generator();
    workshop();
    statistics();
    std::puts("Training, all campaign objectives, doctrines and match statistics passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Operations failure: %s\n",e.what());
    return 1;
}
