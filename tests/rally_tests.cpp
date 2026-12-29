#include "keys.hpp"
#include "layout_ui.hpp"
#include "developed.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using namespace tc;

void check(bool pass,const char* why) {
    if(pass) return;
    std::fprintf(stderr,"Rally point: %s\n",why);
    std::exit(EXIT_FAILURE);
}
void run(Battle& b,int seconds) {
    for(int i=0;i<seconds*tickRate;++i) b.step();
}
float gap(Vec3 a,Vec3 b) {
    return std::hypot(a.x-b.x,a.z-b.z);
}
Battle yard() {
    Battle b;
    developed(b);
    b.autoplay={};
    b.units.clear();
    b.credits[0]=3000;
    return b;
}
int site(const Battle& b,Structure type,int team=0) {
    for(const auto& s:b.buildings) if(s.team==team && s.type==type) return s.id;
    std::fprintf(stderr,"Missing %s\n",spec(type).name);
    std::exit(EXIT_FAILURE);
}
int add(Battle& b,Structure type) {
    if(type==Structure::Shipyard) {
        for(auto p:b.berths()) if(b.build(type,p)) return b.buildings.back().id;
    } else {
        for(int z=-40;z<=40;z+=10) for(int x=-40;x<=40;x+=10)
            if(b.build(type,b.bases[0]+Vec3{float(x),0,float(z)})) return b.buildings.back().id;
    }
    std::fprintf(stderr,"Unable to place %s\n",spec(type).name);
    std::exit(EXIT_FAILURE);
}
Vec3 inland(const Battle& b,int side) {
    for(float z:{-72.f,-90.f,-58.f}) for(float x=32;x<=68;x+=4) {
        const auto p=onGround(b.arena,b.bases[0]+Vec3{x*side,0,z});
        if(b.passable(p)) return p;
    }
    check(false,"no dry destination");
    return {};
}
Vec3 channel(const Battle& b,int id) {
    const auto slip=b.launchPoint(b.building(id)->pos);
    for(int i=0;i<24;++i) {
        const float angle=i*.2617994f;
        const auto p=slip+Vec3{50*std::cos(angle),0,50*std::sin(angle)};
        if(b.traversable(slip,p,Mobility::Water)) return onGround(b.arena,p);
    }
    check(false,"no navigable channel");
    return {};
}
void rules() {
    for(int i=0;i<int(Structure::Count);++i) {
        const auto s=Structure(i);
        const bool producer=s==Structure::Barracks || s==Structure::Factory || s==Structure::Refinery ||
                            s==Structure::Helipad || s==Structure::Shipyard;
        check(canRally(s)==producer,"only producers accept rally orders");
    }
    auto b=yard();
    const int ship=add(b,Structure::Shipyard),air=add(b,Structure::Helipad);
    const auto land=inland(b,-1),sea=channel(b,ship);
    const int factory=site(b,Structure::Factory);
    for(int id:{-1,site(b,Structure::HQ),site(b,Structure::Power),site(b,Structure::Factory,1)})
        check(b.setRally(id,land) && !b.clearRally(id),"missing, hostile or non-production site");
    check(!b.setRally(factory,land) && !b.setRally(ship,sea),"land and sea markers");
    check(!b.setRally(air,land) && !b.setRally(air,sea),"air rallies on either side of the coast");
    check(b.setRally(factory,sea) && b.setRally(ship,land),"incompatible terrain");
    check(b.setRally(ship,b.launchPoint(b.building(ship)->pos))!=nullptr,"keep the slip clear");
    check(b.setRally(factory,b.bases[0]) && b.setRally(factory,{titan::kLimit+10,0,0}) &&
          b.setRally(factory,{0,0,std::numeric_limits<float>::quiet_NaN()}),"blocked or invalid ground");
    b.autoplay[0]=true;
    check(b.setRally(factory,inland(b,1)) && !b.clearRally(factory),"autopilot protects rally orders");
    b.autoplay[0]=false;
    check(b.building(factory)->rallySet && gap(b.building(factory)->rally,land)<.1f &&
          b.building(ship)->rallySet && gap(b.building(ship)->rally,sea)<.1f,"bad orders preserve both points");
}

void independentFactories() {
    auto b=yard();
    const int first=site(b,Structure::Factory),second=add(b,Structure::Factory);
    const auto east=inland(b,1),west=inland(b,-1);
    check(!b.setRally(second,west),"assign a site still under construction");
    run(b,16);
    check(b.produce(Role::Tank) && b.produce(Role::Brawler),"two parallel orders");
    check(b.building(first)->queue.size()==1 && b.building(second)->queue.size()==1,"split production");
    check(!b.setRally(first,east),"assign a point while production runs");
    for(int i=0;i<20*tickRate && b.units.size()<2;++i) b.step();
    check(b.units.size()==2,"both producers launch");
    check(b.clearRally(first) && !b.building(first)->rallySet && b.building(second)->rallySet,
          "clearing one producer leaves the other intact");
    for(const auto& u:b.units) {
        const auto target=u.role==Role::Tank?east:west;
        check(!u.path.empty() && gap(u.path.back(),target)<1,"route belongs to the producing factory");
        auto from=u.pos;
        for(auto to:u.path) {
            check(b.traversable(from,to,mobility(u)),"route crosses an obstacle");
            from=to;
        }
    }
    run(b,30);
    for(const auto& u:b.units)
        check(gap(u.pos,u.role==Role::Tank?east:west)<2,"clearing a flag does not recall dispatched units");
    check(b.produce(Role::Tank),"next order after clearing");
    run(b,10);
    check(b.units.size()==3 && b.units.back().path.empty() && gap(b.units.back().pos,east)>20,
          "future units at the cleared factory stay by the exit");
}

void successiveOrders() {
    auto b=yard();
    const int id=site(b,Structure::Factory);
    const auto point=inland(b,-1);
    check(!b.setRally(id,point),"flag before a batch");
    check(b.produce(Role::Tank) && b.produce(Role::Brawler) && b.produce(Role::Custom,0,{3}),
          "three chassis in one queue");
    run(b,44);
    check(b.units.size()==3,"all three vehicles left the factory");
    for(const auto& u:b.units) {
        check(gap(u.pos,point)<18,"consecutive arrivals gather near the flag");
        for(const auto& v:b.units) if(u.id!=v.id)
            check(gap(u.pos,v.pos)>=unitSize(u)+unitSize(v)-.01f,"separate arrival slots");
    }
    check(b.produce(Role::Tank),"order a fourth vehicle");
    run(b,9);
    auto& tank=b.units.back();
    check(!tank.path.empty(),"fourth vehicle on the way");
    b.stop({tank.id});
    const auto stop=tank.pos;
    run(b,3);
    check(tank.path.empty() && gap(tank.pos,stop)<.1f,"manual stop supersedes rally");
}
void departures(Role role) {
    auto b=yard();
    const int ship=add(b,Structure::Shipyard);
    const int id=role==Role::Gunboat?ship:add(b,producer(role));
    const auto target=role==Role::Rifleman?inland(b,-1):channel(b,ship);
    check(!b.setRally(id,target),"set a destination before commissioning");
    run(b,14);
    check(b.produce(role),"queue departure");
    run(b,30);
    check(b.units.size()==1 && gap(b.units.front().pos,target)<2,"new unit reaches its rally");
    if(role==Role::Helicopter) check(b.units.front().pos.y==24,"air rendezvous keeps flight altitude");
    if(role==Role::Gunboat) check(b.passable(b.units.front().pos,Mobility::Water),"launch stays afloat");
}

void harvesting(bool included) {
    Battle b;
    if(included) {
        b.reset(Arena::Pier);
        b.autoplay={};
        b.units.clear();
        const float side=titan::coasts[int(b.arena)].side;
        check(b.build(Structure::Refinery,b.bases[0]+Vec3{-40*side,0,0}) &&
              b.build(Structure::Power,b.bases[0]+Vec3{15*side,0,25}),"construct a first refinery");
    } else b=yard();
    const auto target=inland(b,1);
    const auto source=included?Structure::Refinery:Structure::Factory;
    const int id=site(b,source);
    check(canRally(*b.building(id)) && !b.setRally(id,target),"Harvester follows its own source's flag");
    if(!included) check(b.produce(Role::Harvester),"order a paid truck");
    bool visited=false;
    for(int i=0;i<75*tickRate;++i) {
        b.step();
        if(b.units.empty()) continue;
        const auto& u=b.units.front();
        check(b.units.size()==1 && u.role==Role::Harvester,"one truck per launch");
        visited|=gap(u.pos,target)<2;
        if(!visited) check(!u.cargo && u.field<0,"dispatch takes precedence over mining");
        if(visited && u.cargo>0) {
            const auto& producer=*b.building(id);
            if(included) {
                check(!canRally(producer) && !producer.rallySet && !producer.rallyBlocked && producer.rally==Vec3{},
                      "delivery retires the refinery flag");
                check(b.setRally(id,target) && !b.clearRally(id),"delivered refineries no longer accept rally orders");
            } else check(canRally(producer) && producer.rallySet,"a factory retains its flag after dispatch");
            return;
        }
    }
    check(false,included?"included truck must rally then mine":"paid truck must rally then mine");
}

void click(Client& c,Vec2 p,int button) {
    c.pointer(p);
    c.press(button,false);
    c.release(button,false);
}
void controls(Client& c) {
    c.reset(Arena::Pier);
    auto& b=c.battle;
    BattleFixture::develop(b);
    b.autoplay={};
    b.units.resize(1);
    c.selected={b.units.front().id};
    const int factory=site(b,Structure::Factory);
    const auto& building=*b.building(factory);
    const auto center=building.pos+Vec3{0,spec(building.type).half.y,0};
    c.camera.center(center);
    click(c,c.camera.screen(center),0);
    check(c.selected.empty() && c.selectedBuilding==factory && c.tab==Tab::Vehicles,
          "selecting a factory opens its production tab");
    const auto world=inland(b,-1),remote=inland(b,1);
    c.camera.center(world);
    click(c,c.camera.screen(world),1);
    check(building.rallySet && gap(building.rally,world)<1,"right-click world");
    click(c,c.mini(remote),1);
    check(building.rallySet && gap(building.rally,remote)<1,"right-click minimap replaces the point");
    c.key('B',false,false);
    check(!building.rallySet,"B clears selected producer");
    click(c,c.mini(world),1);
    check(building.rallySet,"set again on minimap");
    c.camera.center(center);
    click(c,c.camera.screen(center),1);
    check(!building.rallySet,"right-click selected producer to clear");
    check(b.units.front().path.empty() && b.units.front().focus<0,"orders do not redirect field units");
    const auto& refinery=*b.building(site(b,Structure::Refinery));
    const auto roof=refinery.pos+Vec3{0,spec(refinery.type).half.y,0};
    c.camera.center(roof);
    click(c,c.camera.screen(roof),0);
    check(c.selectedBuilding==refinery.id && !c.rallyProducer(),"a finished refinery has no rally control");
}
} // namespace

int main() {
    rules();
    independentFactories();
    successiveOrders();
    for(auto role:{Role::Rifleman,Role::Gunboat,Role::Helicopter}) departures(role);
    harvesting(true);
    harvesting(false);
    Client c;
    c.audio.mute(true);
    for(auto size:{Vec2{960,540},Vec2{1920,1080},Vec2{3440,1440}}) {
        c.camera.resize(size.x,size.y);
        controls(c);
    }
    std::puts("Independent producer routes, land, sea, air, mining and rally controls passed.");
}
