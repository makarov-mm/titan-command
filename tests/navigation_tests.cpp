#include "developed.hpp"
#include "water.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;

void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr,"Navigation failure: %s\n",message);
        std::exit(EXIT_FAILURE);
    }
}

void movementClasses() {
    Unit u;
    for (int r=0;r<int(Role::Custom);++r) {
        u.role=Role(r);
        u.design=spec(u.role).design;
        const auto expected=producer(u.role)==Structure::Helipad ? Mobility::Air :
                            producer(u.role)==Structure::Shipyard ? Mobility::Water :
                            baseDrive(u.design.drive)==1 ? Mobility::Tracks :
                            baseDrive(u.design.drive)==2 ? Mobility::Walker : Mobility::Land;
        check(mobility(u)==expected,"wrong movement class for standard unit");
    }
    u.role=Role::Custom;
    for (int i=0;i<64;++i) {
        u.design={i%4,i/4%2,i/8%2,i/16%2,i/32%2};
        u.kit=spec(u.design).kit;
        constexpr Mobility modes[]{Mobility::Land,Mobility::Tracks,Mobility::Walker,Mobility::Hover};
        check(mobility(u)==modes[u.design.drive],"wrong route graph for custom chassis");
    }
}

void shoreAndGrade() {
    Battle b;
    b.reset(Arena::Desert);
    bool shore=false,grade=false;
    for(int z=-530;z<=530 && (!shore || !grade);z+=4) for(int x=-540;x<=520;++x) {
        const Vec3 p{float(x),0,float(z)};
        if(!shore && std::abs(waterDepth(b.ground(),p)-3.f)<.51f) {
            const Vec3 land=p+Vec3{14,0,0},deeper=p-Vec3{5,0,0};
            if(!b.passable(land) || !b.traversable(land,deeper,Mobility::Walker) ||
                waterDepth(b.ground(),deeper)<6 || !b.traversable(land,p,Mobility::Tracks)) continue;
            check(!b.passable(p) && b.travelSurface(p)==Surface::Shallows,"wheel crossed a shoal");
            check(!b.passable(deeper,Mobility::Tracks) && b.passable(deeper,Mobility::Hover),
                  "wrong bank clearance");
            check(BattleFixture::connected(b,land,deeper,Mobility::Walker) &&
                  !BattleFixture::connected(b,land,deeper,Mobility::Tracks),"drive route permissions");
            auto& walker=b.units[0];
            auto& tank=b.units[1];
            auto& foot=b.units[2];
            walker.role=Role::Brawler;
            walker.design=spec(walker.role).design;
            walker.pos=tank.pos=foot.pos=land;
            check(mobility(walker)==Mobility::Walker && mobility(tank)==Mobility::Tracks &&
                  mobility(foot)==Mobility::Land,"shore squad drives");
            const std::vector<int> squad{tank.id,foot.id,walker.id};
            check(!b.move(squad,p) && !walker.path.empty() && !tank.path.empty() && foot.path.empty(),
                  "mixed squad ignores units without a ford");
            const auto orders=tank.path;
            check(!b.move(squad,deeper) && !walker.path.empty() && length(walker.path.back()-deeper)<.1f &&
                  tank.path==orders && foot.path.empty(),"a deeper order only redirects the walker");
            shore=true;
        }
        if(!grade && waterDepth(b.ground(),p)<-30 && b.passable(p,Mobility::Walker) &&
           !b.passable(p,Mobility::Tracks)) {
            check(!b.passable(p,Mobility::Hover) && !b.passable(p),"steep hillside open to wheels");
            check(b.traversable(p,p,Mobility::Walker) && !b.traversable(p,p,Mobility::Tracks),
                  "point and sweep disagree on a slope");
            grade=true;
        }
    }
    check(shore && grade,"no natural shoal or walker shortcut");
    check(bankLimit(Arena::Pier,Mobility::Walker)<0,"vertical quay cannot be forded");
}

void obstacleQueries(const Battle& b) {
    auto reference=b;
    BattleFixture::allObstacles(reference);
    const auto compare=[&](Vec3 a,Vec3 z) {
        check(b.visible(a,z)==reference.visible(a,z),"shot missed a blocker across bins");
        check(b.sheltered(a)==reference.sheltered(a),"weather missed a roof");
    };
    for(int i=0;i<38;++i) {
        const float x=-600.f+32*i;
        // Exact cell boundaries, zero-length rays, corner ties and edges.
        for(float offset:{-.001f,0.f,.001f}) {
            const Vec3 from{x+offset,8,x};
            compare(from,from);
            compare(from,{-x,4,-x+offset});
            compare(from,{x+offset,5,-x});
            compare({x,10,-x},{-x,3,x});
        }
    }
    for(const auto& site:b.buildings) {
        check(b.sheltered(site.pos),"weather inside a building");
        compare(site.pos+Vec3{0,1,0},site.pos+Vec3{180,8,-90});
    }
}

void cliffRoutes(Arena arena) {
    Battle b;
    b.reset(arena);
    obstacleQueries(b);
    const auto& ridges=titan::cliffsFor(arena);
    check(!ridges.empty(),"missing terrain barriers");
    bool detour=false;
    for(const auto& section:ridges) {
        const auto p=section.center;
        check(!titan::touchesRoad(arena,p,section.half),"cliff over a paved route");
        check(!b.passable(p) && !b.passable(p,Mobility::Hover) && b.passable(p,Mobility::Air),
              "incorrect cliff mobility masks");
        for(const auto& lot:titan::coverFor(arena))
            check(std::abs(p.x-lot.center.x)>section.half.x+lot.half.x ||
                  std::abs(p.z-lot.center.z)>section.half.z+lot.half.z,"cliff intersecting a city lot");
        if(detour || std::max(std::abs(p.x),std::abs(p.z))>300) continue;
        // Find a cross-section with open ground on both flanks. Moving
        // through either pass should require more than a single waypoint.
        for(auto offset:{Vec3{23,0,0},Vec3{0,0,23}}) {
            Vec3 from=onGround(arena,p-offset);
            const auto to=onGround(arena,p+offset);
            if(!b.passable(from) || !b.passable(to)) continue;
            check(!b.traversable(from,to) && !b.traversable(from,to,Mobility::Hover) &&
                  b.traversable(from,to,Mobility::Air),"cliff sweep cut through solid terrain");
            auto& scout=b.units.front();
            scout.pos=from;
            if(b.move({scout.id},to) || scout.path.size()<2) continue;
            float distance=0;
            for(auto waypoint:scout.path) {
                check(b.traversable(from,waypoint),"route crosses a cliff");
                distance+=length(waypoint-from);
                from=waypoint;
            }
            if(length(from-to)<1 && distance>95) {detour=true;break;}
        }
    }
    check(detour,"no meaningful detour around an inner ridge");
}

void advance(Battle& b, int ticks) {
    for (int i=0;i<ticks;++i) {
        b.step();
        for (const auto& u:b.units) {
            const auto m=mobility(u);
            check(b.passable(u.pos,m),"a moving unit left its navigation surface");
            const float depth=titan::waterDepth(b.arena,u.pos);
            if (m==Mobility::Water) check(depth>0,"gunboat on land");
            if (isLand(m)) check(depth<=bankLimit(b.arena,m),"vehicle left its wading band");
            if (depth>0 && m!=Mobility::Air) check(std::abs(u.pos.y)<.001f,"waterline height");
        }
    }
}

struct Ports {
    std::array<int,2> yard{}, boat{};
    std::array<Vec3,2> exit{};
};

Ports commission(Battle& b) {
    const float seaSide=titan::coasts[std::size_t(b.arena)].side;
    const Vec3 offshore{seaSide*(titan::kLimit+10),0,0};
    check(!b.passable(offshore,Mobility::Water) && !b.passable(offshore,Mobility::Hover),
          "water paths must stay inside the playable map");
    if(b.arena==Arena::Desert) {
        // The elbow at (-405,-175) sits just inside a 5.8 m hull.
        const Vec3 a{-410.7f,0,-205},beyond{-410.7f,0,-140};
        const Vec3 offset{-.2f,0,0};
        check(b.traversable(a+offset,beyond+offset,Mobility::Water),"a hull just outside the bend clears it");
        check(b.passable(a,Mobility::Water) && b.passable(beyond,Mobility::Water) &&
              !b.traversable(a,beyond,Mobility::Water),"a grazing hull clips the bend in the wadi");
    }
    if (b.arena==Arena::Pier) {
        const Vec3 inside{325.7f,0,450},outside{325.95f,0,450};
        check(!titan::clearsShore(b.arena,inside,outside,1,5.8f) &&
              !titan::clearsShore(b.arena,outside,inside,1,5.8f) &&
              !titan::clearsShore(b.arena,inside,inside,1,5.8f) &&
              titan::clearsShore(b.arena,outside,outside,1,5.8f),"shore clearance checks both endpoints");
        // The quay intrudes between two wet points. There is no intervening
        // building, so only a continuous shoreline test rejects this shortcut.
        const Vec3 north{360,0,-340}, south{360,0,-70};
        check(b.passable(north,Mobility::Water) && b.passable(south,Mobility::Water),
              "both ends of the quay shortcut must be navigable water");
        check(b.traversable(north,south,Mobility::Hover) &&
              !b.traversable(north,south,Mobility::Water),"only hovercraft can cross the quay");
    }
    for (const auto& f:b.fields) check(titan::waterDepth(b.arena,f.pos)<0,"submerged minerals");
    for (const auto& r:b.relays) check(titan::waterDepth(b.arena,r.pos)<0,"submerged drilling rig");
    Ports p;
    for (int t:{0,1}) {
        bool inland=false;
        for (int z=-54;z<=54 && !inland;z+=4) for (int x=-54;x<=54 && !inland;x+=4) {
            const Vec3 v=b.bases[t]+Vec3{float(x),0,float(z)};
            if (titan::waterDepth(b.arena,v)>-20 || b.canBuild(Structure::Factory,v,t)) continue;
            check(!b.build(Structure::Shipyard,v,t),"shipyard on open inland ground");
            inland=true;
        }
        check(inland,"no inland construction site");
        const auto berths=b.berths(t);
        check(!berths.empty(),"missing berth beside the developed yard");
        for (auto v:berths) check(!b.canBuild(Structure::Shipyard,v,t),"invalid suggested berth");
        const Vec3 point=*std::min_element(berths.begin(),berths.end(),[&](Vec3 a,Vec3 c){
            return length(a-b.bases[t])<length(c-b.bases[t]);
        });
        const Vec3 exit=b.launchPoint(point);
        check(titan::waterDepth(b.arena,exit)>0,"exit faces inland");
        const int before=b.credits[t];
        check(!b.build(Structure::Shipyard,exit,t),"shipyard entirely offshore");
        check(!b.build(Structure::Silo,exit,t),"ordinary building in water");
        check(b.credits[t]==before,"invalid placement charged credits");
        check(b.build(Structure::Shipyard,point,t),"shore construction");
        const auto& yard=b.buildings.back();
        const Vec3 bow{std::sin(yard.yaw),0,-std::cos(yard.yaw)};
        check(titan::waterDepth(b.arena,point-bow*9)<0 &&
              titan::waterDepth(b.arena,point+bow*9)>0,"yard orientation must straddle the shore");
        check(b.passable(exit,Mobility::Water) && !b.passable(exit),"usable launch lane");
        check(!b.produce(Role::Gunboat,t),"launch from incomplete shipyard");
        p.yard[t]=yard.id;
        p.exit[t]=exit;
    }
    // Keep both bases and their obstacles but isolate the fleet from unrelated combat.
    b.units.clear();
    advance(b,int(spec(Structure::Shipyard).buildTime*tickRate));
    for (int t:{0,1}) check(b.produce(Role::Gunboat,t),"gunboat production");
    advance(b,int(spec(Role::Gunboat).buildTime*tickRate));
    check(b.units.size()==2,"both teams must launch");
    for (const auto& u:b.units) {
        check(u.role==Role::Gunboat && mobility(u)==Mobility::Water,"wrong sea unit");
        check(length(u.pos-p.exit[u.team])<1,"launch must use the yard's own exit");
        p.boat[u.team]=u.id;
    }
    check(p.boat[0]!=p.boat[1] && length(p.exit[0]-p.exit[1])>800,"two distinct ports");
    std::erase_if(b.units,[](const Unit& u){return u.team==1;});
    return p;
}

void cruise(Battle b, const Ports& p) {
    const int ship=p.boat[0];
    b.stop({ship});
    check(b.move({ship},b.fields.front().pos)!=nullptr,"ship accepted land destination");
    check(b.find(ship)->path.empty(),"invalid order moved a stationary gunboat");
    for (int port:{1,0}) {
        check(!b.move({ship},p.exit[port]),"no route to opposite port");
        const auto& boat=*b.find(ship);
        check(!boat.path.empty(),"empty sailing route");
        Vec3 last=boat.pos;
        for (auto v:boat.path) {
            check(b.traversable(last,v,Mobility::Water),"ship route cuts through a bank");
            last=v;
        }
        advance(b,105*tickRate);
        check(length(b.find(ship)->pos-p.exit[port])<1,"ship missed its destination");
    }
}

void inlandWaterways(Battle b,const Ports& ports) {
    // Every charted inlet must connect to navigable water, including the
    // side canals in Flooded District and the three sounds of Archipelago.
    const auto& coast=titan::coasts[int(b.arena)];
    const int ship=ports.boat[0];
    for(const auto& inlet:coast.inlets) {
        if(!inlet.halfX) break;
        const Vec3 end{coast.side*inlet.x,0,inlet.z};
        check(!b.passable(end) && b.passable(end,Mobility::Water) && b.passable(end,Mobility::Hover),
              "wrong access to inlet");
        b.stop({ship});
        check(!b.move({ship},end),"boat cannot reach inland waterway");
        auto last=b.find(ship)->pos;
        for(auto point:b.find(ship)->path) {
            check(b.traversable(last,point,Mobility::Water),"inlet route crossed a bank");
            last=point;
        }
        check(length(last-end)<1,"route terminated outside inlet");
    }
}

void coastalFire(Battle b, const Ports& p) {
    check(!b.attack({p.boat[0]},p.yard[1]),"ship cannot target an unseen port");
    check(!b.move({p.boat[0]},p.exit[1]),"scouting route to enemy shore");
    for(int tick=0;tick<95*tickRate && !b.canSee(0,b.building(p.yard[1])->pos);++tick) b.step();
    check(b.attack({p.boat[0]},p.yard[1]),"attack scouted port");
    advance(b,105*tickRate);
    const auto* target=b.building(p.yard[1]);
    check(!target || target->hp<target->maxHp,"gunboat did not engage the enemy port");
}

void islandDetour(Battle b, const Ports& p) {
    // Both endpoints are wet. A test of only the destination would allow
    // a shortcut through the island and a direct smoothing step over land.
    const auto& coast=titan::coasts[std::size_t(b.arena)];
    const auto island=coast.islands[0];
    const Vec3 center{coast.side*island.x,0,island.z}, offset{island.y+7,0,0};
    const auto start=center-offset, end=center+offset;
    check(b.passable(start,Mobility::Water) && b.passable(end,Mobility::Water),"island approaches");
    check(!b.traversable(start,end,Mobility::Water),"navigation segment crosses an island");
    const int id=p.boat[0];
    b.stop({id});
    b.units.front().pos=start;
    check(!b.move({id},end) && b.find(id)->path.size()>1,"no detour around island");
    advance(b,24*tickRate);
    check(length(b.find(id)->pos-end)<1,"island detour never completed");
}

void blockedExit(Battle b, const Ports& p) {
    const int first=p.boat[0];
    b.stop({first});
    check(b.produce(Role::Gunboat),"second gunboat order");
    advance(b,int(spec(Role::Gunboat).buildTime*tickRate)+tickRate);
    const auto* yard=b.building(p.yard[0]);
    check(b.units.size()==1 && yard->queue.size()==1 && yard->queue.front().progress>=1,
          "blocked boat must wait fully built without stacking or teleporting");
    const int balance=b.credits[0];
    check(!b.move({first},p.exit[1]),"order to clear launch lane");
    advance(b,2*tickRate);
    check(b.units.size()==2 && b.queue[0].empty() && b.credits[0]==balance,
          "launch must resume without reordering or charging twice");
    const int second=b.units.back().id;
    check(length(b.find(second)->pos-p.exit[0])>8,"automatic departure did not clear the launch lane");
    check(!b.move({first,second},p.exit[1]),"fleet order");
    for (int id:{first,second}) check(!b.find(id)->path.empty(),"missing formation order");
    advance(b,105*tickRate);
    for (int id:{first,second}) check(length(b.find(id)->pos-p.exit[1])<24,"fleet did not reach far port");
}

void amphibious(Battle b, const Ports& p) {
    b.units.clear();
    constexpr Design hover{3,0,1,0,0};
    check(b.produce(Role::Custom,0,hover,"Skimmer") && b.produce(Role::Flanker),"factory orders");
    advance(b,int((spec(hover).buildTime+spec(Role::Flanker).buildTime)*tickRate));
    check(b.units.size()==2,"factory did not complete both jobs");
    const int skimmer=b.units[0].id, tank=b.units[1].id;
    const Vec3 home=b.find(skimmer)->pos;
    check(mobility(*b.find(skimmer))==Mobility::Hover && mobility(*b.find(tank))==Mobility::Tracks,
          "drive assignment");
    check(titan::waterDepth(b.arena,home)<0 && b.passable(p.exit[0],Mobility::Hover),
          "hover must have a land start and an open water destination");
    check(b.move({tank},p.exit[0])!=nullptr,"tracked vehicle accepted water destination");
    check(!b.move({tank,skimmer},p.exit[0]),"mixed order rejected the hovercraft");
    check(b.find(tank)->path.empty() && !b.find(skimmer)->path.empty(),"mixed formation filtering");
    advance(b,18*tickRate);
    // Local separation can nudge a stationary tank as the skimmer passes.
    check(length(b.find(skimmer)->pos-p.exit[0])<1 && titan::waterDepth(b.arena,b.find(tank)->pos)<0,
          "land-to-water crossing");
    check(!b.move({skimmer},home,true),"hover return order");
    advance(b,18*tickRate);
    check(length(b.find(skimmer)->pos-home)<1,"water-to-land crossing");
}
} // namespace

int main() {
    movementClasses();
    shoreAndGrade();
    for (int i=0;i<titan::arenaCount;++i) {
        std::printf("Testing %s\n",titan::arenaCodes[i].data());
        Battle b;
        cliffRoutes(Arena(i));
        if(Arena(i)==Arena::Wind) {
            b.reset(Arena::Wind);
            // A lateral nudge on Wind Cape put a stationary Bastion exactly
            // on the inflated edge, where it could no longer find a route.
            const Vec3 from{-217.8790131f,0,1.649600029f},edge{-217.9190063f,0,1.65f};
            check(b.passable(from) && !b.passable(edge) && !b.traversable(from,edge) &&
                  !b.traversable(edge,from),"sweep agrees with point clearance at a grazing hull");
        }
        developed(b,Arena(i));
        b.autoplay={false,false};
        const auto ports=commission(b);
        cruise(b,ports);
        inlandWaterways(b,ports);
        coastalFire(b,ports);
        islandDetour(b,ports);
        blockedExit(b,ports);
        amphibious(b,ports);
    }
    std::puts("Shore placement, launches, fleet movement, coastal fire and hover crossings passed.");
}
