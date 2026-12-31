#include "battle.hpp"
#include "arena/district.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;

void verifyTerrain() {
    auto check=[](bool ok,const char* why) {
        if(!ok) {std::fprintf(stderr,"Terrain: %s\n",why);std::exit(EXIT_FAILURE);}
    };
    using enum TerrainTool;
    auto map=stockMap(Arena::Pier);
    Battle stock;
    stock.reset(map.arena,preset(2));
    check(!map.paint(Water,map.starts[0]) && !map.paint(Rock,map.drills[1]),"protected sites");
    auto paint=[&](TerrainTool tool) {
        for(int x=-380;x<=100;x+=10) for(int z=-330;z<=280;z+=10) {
            Vec3 p{float(x),0,float(z)};
            if(!stock.passable(p) || (tool==Road && stock.currentSurface(p)==Surface::Road)) continue;
            if(tool==Water && (!map.canPaint(tool,p+Vec3{10,0,0}) || !stock.passable(p+Vec3{10,0,0}))) continue;
            if(map.paint(tool,p)) return p;
        }
        check(false,"no compatible brush location");
        return Vec3{};
    };
    const auto channel=paint(Water),end=channel+Vec3{10,0,0};
    check(map.paint(Water,end),"connected channel");
    const auto ridge=paint(Raise),road=paint(Road),rock=paint(Rock),house=paint(House);
    const auto text=map.encode();
    check(map.formatVersion()==4 && text.starts_with("TCMAP 4 ") && SectorMap::decode(text)==map,"terrain map round trip");
    auto malformed=text;
    malformed.insert(malformed.find("end\n"),"ground 2 2147483640 0\n");
    check(!SectorMap::decode(malformed),"reject out-of-bounds terrain");
    malformed=text;
    malformed.insert(malformed.find("end\n"),"ground 6 0 0\n");
    check(!SectorMap::decode(malformed),"reject transient brush");
    check(!map.paint(Rock,house) && !map.paint(Water,channel),"overlap protection");
    Battle b;
    b.reset(map.arena,preset(2),&map);
    check(!b.passable(channel) && b.passable(channel,Mobility::Water) &&
          b.traversable(channel,end,Mobility::Water) && b.traversable(channel,end,Mobility::Hover),
          "typed channel movement");
    check(!titan::clearsShore(b.ground(),channel-Vec3{180,0,0},channel+Vec3{180,0,0},-1,2),
          "long ray skipped an artificial shore");
    check(stock.passable(channel) && !stock.passable(channel,Mobility::Water) &&
          stock.currentSurface(channel)!=Surface::Water,"simultaneous stock game");
    check(b.currentSurface(road)==Surface::Road && groundHeight(b.ground(),ridge)>6 &&
          groundHeight(stock.ground(),ridge)==0,"graded terrain and road material");
    for(const auto p:{road,rock,house,channel}) {
        check(titan::displacedScenery(b.ground(),p,{1,0,1}) &&
              !titan::displacedScenery(stock.ground(),p,{1,0,1}),
              "painted sites suppress automatic verge and shoreline props");
    }
    check(!titan::displacedScenery(b.ground(),ridge,{1,0,1}),"open slope retains ground cover");
    const MapPiece factory{0,false,int(Structure::Factory),ridge};
    const MapPiece silo{0,false,int(Structure::Silo),ridge};
    check(!map.accepts(factory) && map.accepts(silo),"measure foundation corners on a painted ridge");
    auto terrace=map;
    terrace.pieces.push_back(silo);
    check(terrace.valid() && SectorMap::decode(terrace.encode())==terrace,"small building on level summit");
    terrace.pieces.back()=factory;
    check(!terrace.valid() && terrace.paint(Erase,ridge) && terrace.valid(),"level ground supports a factory");
    check(!terrace.canPaint(Raise,ridge) && !terrace.paint(Raise,ridge) && terrace.valid(),
          "brush cannot introduce a slope under an existing factory");
    check(!b.passable(rock) && !b.passable(rock,Mobility::Hover) && b.passable(rock,Mobility::Air) &&
          titan::touchesCliff(b.ground(),rock),"stone obstacle");
    const auto& lots=coverFor(b.ground());
    int site=-1;
    for(int i=0;i<citySiteCount;++i)
        if(lots[i].center.x==house.x && lots[i].center.z==house.z) site=i;
    check(site>=0 && lots[site].kind==titan::CoverKind::Tenement &&
          b.city[site].hp>0 && !b.passable(house),"new city lot");
    check(map.paint(Erase,ridge) && map.paint(Erase,house) && !map.canPaint(Erase,house),
          "erase nearest stamp");
    check(groundHeight(b.ground(),ridge)>6,"editing does not mutate an existing battle");
    b.reset(map.arena,preset(2),&map);
    check(b.passable(house) && groundHeight(b.ground(),ridge)==0,"restored template");
    b.reset(map.arena,preset(2));
    check(!b.landform && b.passable(channel) && !b.passable(channel,Mobility::Water),"release custom shore");
    // Cover a corner of the original neutral Factory, then only its east exit.
    const auto yard=stock.works[0].pos;
    for(auto offset:{Vec3{10,0,10},Vec3{20,0,0}}) {
        auto paved=stockMap(Arena::Pier);
        check(paved.paint(Road,yard+offset),"road at original neutral factory");
        b.reset(paved.arena,preset(2),&paved);
        const auto at=b.works[0].pos;
        check(b.works[0].active && at!=yard && !titan::touchesPaintedRoad(b.ground(),at,{15,0,15}),
              "neutral factory avoids authored roads under its footprint");
        for(auto exit:{Vec3{22,0,0},Vec3{-22,0,0},Vec3{0,0,22},Vec3{0,0,-22}})
            check(!titan::touchesPaintedRoad(b.ground(),at+exit,{unitRadius,0,unitRadius}),
                  "neutral factory exits avoid authored roads");
    }
}

void verifyFactionSlots() {
    auto map=stockMap(Arena::Pier);
    auto add=[&](bool unit,int kind) {
        for(int x=-500;x<=500;x+=10) for(int z=-500;z<=500;z+=10) {
            const MapPiece p{0,unit,kind,{float(x),0,float(z)}};
            if(!map.accepts(p)) continue;
            map.pieces.push_back(p);
            return;
        }
        std::fputs("No compatible placement on test map.\n",stderr);
        std::exit(EXIT_FAILURE);
    };
    for(auto r:{Role::Rocketeer,Role::GunnerBot,Role::Bastion,Role::Corvette,Role::Helicopter})
        add(true,int(r));
    for(auto t:{Structure::Bunker,Structure::Wall,Structure::Missile}) add(false,int(t));
    auto rules=preset(2);
    std::swap(rules.positions[0],rules.positions[1]);
    for(auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        rules.doctrine[1]=side;
        Battle game;
        game.reset(map.arena,rules,&map);
        const auto hasUnit=[&](Role role) {
            return std::any_of(game.units.begin(),game.units.end(),[&](const Unit& u) {
                return u.team==1 && u.role==role &&
                       (role!=Role::Gunboat || u.design.left==navalWeapon(side));
            });
        };
        const auto hasSite=[&](Structure type) {
            return std::any_of(game.buildings.begin(),game.buildings.end(),[&](const Building& site) {
                return site.team==1 && site.type==type;
            });
        };
        if(!hasUnit(specialistBot(side)) || !hasUnit(heavyInfantry(side)) || !hasUnit(deployableFor(side)) ||
           !hasUnit(Role::Gunboat) || !hasUnit(Role::Helicopter) ||
           !hasSite(fortFor(side)) || !hasSite(wallFor(side)) || !hasSite(defenseFor(side))) {
            std::fputs("Authored equipment did not follow its pad owner's faction.\n",stderr);
            std::exit(EXIT_FAILURE);
        }
    }
}

void verifyMap(Arena arena,int players) {
    Battle b;
    b.reset(arena,preset(players));
    auto check=[&](bool ok,const char* message,int player=-1) {
        if (ok) return;
        std::fprintf(stderr,"Map %s, %d players, slot %d: %s\n",
                     titan::arenaCodes[int(arena)].data(),players,player,message);
        std::exit(EXIT_FAILURE);
    };
    for(const auto& site:b.works) {
        check(site.active && !b.passable(site.pos),"missing or permeable neutral workshop");
        for(Vec3 offset:{Vec3{22,0,0},Vec3{0,0,22}})
            check(b.passable(site.pos+offset) && b.passable(site.pos-offset),"blocked neutral workshop exits");
    }
    if(players==2) {
        int approaches=0, cityBlocks=0, depots=0, towers=0, eastWest=0, northSouth=0;
        const auto& lots=titan::coverFor(arena);
        auto landmark=[&](float x,float z) {
            return std::any_of(lots.begin(),lots.end(),[&](const auto& lot) {
                return lot.kind==titan::CoverKind::Local && lot.center.x==x && lot.center.z==z;
            });
        };
        if(arena==Arena::Giza)
            check(landmark(35,76) && landmark(271,73) && landmark(307,-60),"missing pyramid terraces");
        if(arena==Arena::Pripyat) check(landmark(-311,110),"missing fairground");
        if(arena==Arena::Icebreaker) {
            check(landmark(450,-415),"missing stranded survey ship");
            for(const auto& floe:titan::coasts[int(arena)].islands) if(floe.y>0) {
                const Vec3 center{floe.x,0,floe.z};
                check(titan::waterDepth(arena,center)<0 && !titan::touchesRoad(arena,center) &&
                      surfaceAt(arena,center)!=Surface::Road,"missing floe or road on pack ice");
            }
        }
        for(int i=0;i<citySiteCount;++i) {
            const auto& site=lots[i];
            if(titan::crossing::approach(site.kind)) {
                if(site.kind==titan::CoverKind::SouthApproach) continue;
                ++approaches;
                const auto p=titan::crossing::center(site);
                const auto a=p-Vec3{0,0,23},d=p+Vec3{0,0,23};
                check(lots[i+1].kind==titan::CoverKind::SouthApproach &&
                      titan::crossing::center(lots[i+1])==p,"misaligned abutments");
                check(surfaceAt(arena,a)==Surface::Road && surfaceAt(arena,d)==Surface::Road &&
                      b.passable(a) && b.passable(d),"road missing at bridge approach");
                check(!b.traversable(a,d) && !b.passable(p),"road open through broken bridge");
                for(float x:{-46.f,-18.f,18.f,46.f})
                    check(!b.passable(p+Vec3{x,0,0},Mobility::Walker),"drive around missing bridge");
                continue;
            }
            check(!titan::touchesRoad(arena,site.center,site.half),"cover overlaps a paved route");
            for(float x=-site.half.x;x<=site.half.x;x+=1.f)
                for(float z=-site.half.z;z<=site.half.z;z+=1.f)
                    check(surfaceAt(arena,site.center+Vec3{x,0,z})!=Surface::Road,"covered asphalt");
            if(site.kind==titan::CoverKind::Tenement) {
                ++cityBlocks;
                const auto shape=titan::cityForm(arena,site);
                for(float x:{-site.half.x,site.half.x}) for(float z:{-site.half.z,site.half.z}) {
                    const auto corner=site.center+Vec3{x,0,z};
                    check(std::abs(titan::groundHeight(arena,corner)-titan::groundHeight(arena,site.center))<.6f,
                          "hillside cuts into street-level facade");
                }
                if(b.city[i].depot) {
                    ++depots;
                    check(site.dock || shape==titan::CityForm::Compact,"service post in a tower or housing row");
                }
                if(shape==titan::CityForm::Tower) ++towers;
                if(shape==titan::CityForm::Row) {
                    if(site.half.x>site.half.z) ++eastWest;
                    else ++northSouth;
                }
                for(int j=0;j<citySiteCount;++j) if(i!=j) {
                    const auto lot=titan::crossing::reserve(lots[j]);
                    const auto gap=site.center-lot.center;
                    const auto span=site.half+lot.half;
                    check(std::abs(gap.x)>=span.x+15 || std::abs(gap.z)>=span.z+15,"blocked city alley");
                }
                const auto damaged=titan::damagedPlot(arena,site,1,false);
                const auto ruin=titan::damagedPlot(arena,site,2,false);
                check(site.half.y>damaged.half.y && damaged.half.y>ruin.half.y,"missing roof damage stage");
            }

        }
        check(approaches>0 && cityBlocks>=12,"missing ruined district");
        const bool quay=std::any_of(lots.begin(),lots.end(),[](const auto& plot){return plot.dock;});
        check(depots==2+int(quay) && towers>=2 && eastWest>=2 && northSouth>=2,"missing city variety");
    }
    check(b.settings.players==players,"wrong number of players");
    check(int(b.units.size())==5*players,"incomplete starting force");
    check(int(b.buildings.size())==players,"one HQ per player");
    for (const auto& unit:b.units) {
        check(b.passable(unit.pos,mobility(unit)),"blocked starting position",unit.team);
        for(const auto& other:b.units) if(other.id<unit.id)
            check(length(unit.pos-other.pos)>=unitSize(unit)+unitSize(other),
                  "overlapping starting positions",unit.team);
    }
    const auto shore=titan::coasts[int(arena)].side;
    for(int t=0;t<players;++t) {
        const auto count=[&](Role role) {
            return std::count_if(b.units.begin(),b.units.end(),[&](const Unit& u) {
                return u.team==t && u.role==role;
            });
        };
        check(count(Role::Tank)==2 && count(Role::Rifleman)==3,"tank section and rifle team",t);
        const auto& home=b.buildings[t];
        check(home.team==t && home.type==Structure::HQ && home.progress==1,"only the completed HQ",t);
        check(b.power[t]==20 && b.demand[t]==0,"HQ power",t);
        check(b.credits[t]==1400 && b.autoplay[t]==(t!=0),"wrong initial state",t);
        check(!b.produce(Role::Tank,t) && !b.produce(Role::Rifleman,t) &&
              !b.produce(Role::Harvester,t),"no free producers",t);
    }
    // Build the economy through the same orders used by players and bots.
    // Verify that the deployed soldiers leave all three approaches free.
    b.autoplay.fill(false);
    for(int t=0;t<players;++t) {
        const auto home=b.bases[t];
        check(b.build(Structure::Refinery,home+Vec3{-40*shore,0,0},t),"inland refinery",t);
        check(b.build(Structure::Factory,home+Vec3{40*shore,0,0},t),"outward factory",t);
        check(b.build(Structure::Power,home+Vec3{15*shore,0,home.z<0?-25.f:25.f},t),"power plant",t);
        check(b.credits[t]==300,"opening paid for",t);
    }
    for(int i=0;i<35*tickRate;++i) b.step();
    check(b.fields.size()==24*40,"missing mineral cells");
    for (const auto& cell:b.fields)
        check(b.passable(cell.pos) && waterDepth(arena,cell.pos)<0,"inaccessible mineral cell");
    for (const auto& u:b.units)
        check(b.passable(u.pos,mobility(u)),"unit spawned in an obstacle",u.team);
    for (const auto& site:b.buildings) {
        const float h=.5f*buildCell*footprint(site.type);
        for (int dx=-1;dx<=1;++dx) for (int dz=-1;dz<=1;++dz) {
            const auto corner=site.pos+Vec3{dx*h,0,dz*h};
            check(waterDepth(arena,corner)<0,"submerged foundation",site.team);
            check(std::abs(onGround(arena,corner).y-site.pos.y)<.01f,"uneven foundation",site.team);
        }
        if (site.type==Structure::Refinery) {
            auto bay=unloadPoint(site);
            float nearest=1000;
            for (const auto& f:b.fields) nearest=std::min(nearest,length(f.pos-bay));
            check(nearest<32,"distant starting seam",site.team);
            check(surfaceAt(arena,bay)==Surface::Road,"unpaved refinery bay",site.team);
        }
    }
    const Unit& scout=b.units.front();
    for (int t=0;t<players;++t) {
        check(b.power[t]==120 && b.demand[t]==55,"opening power budget",t);
        check(b.credits[t]>=300+cargoCapacity,"no opening delivery",t);
        check(std::count_if(b.units.begin(),b.units.end(),[&](const Unit& u) {
            return u.team==t && u.role==Role::Harvester;
        })==1,"single truck with the first refinery",t);
        check(length(b.bases[t]-startPoint(arena,players,t))<.01f,"unexpected start",t);
        for (int s=0;s<t;++s)
            check(length(b.bases[s]-b.bases[t])>=240,"starts too close together",t);
        if (b.bases[t].x*titan::coasts[int(arena)].side>0)
            check(!b.berths(t).empty(),"coastal yard cannot build a port",t);
        if (t==0) continue;
        const auto target=std::find_if(b.units.begin(),b.units.end(),[&](const Unit& u){return u.team==t;});
        check(target!=b.units.end(),"empty starting force",t);
        check(!b.move({scout.id},target->pos) && !scout.path.empty(),"isolated base",t);
        Vec3 from=scout.pos;
        for (auto next:scout.path) {
            check(b.traversable(from,next,mobility(scout)),"impassable route",t);
            from=next;
        }
        check(length(from-target->pos)<20,"route ended short of the base",t);
        b.stop({scout.id});
    }
    if(players==2) {
        auto opened=stockMap(arena);
        const auto& lots=titan::coverFor(arena);
        for(int i=0;i<citySiteCount;++i)
            if(lots[i].kind==titan::CoverKind::NorthApproach) opened.altered.set(i);
        check(opened.valid(),"editor rejected bridge state");
        b.reset(arena,preset(2),&opened);
        for(const auto& site:lots) if(site.kind==titan::CoverKind::NorthApproach) {
            const auto p=titan::crossing::center(site);
            for(auto m:{Mobility::Land,Mobility::Tracks,Mobility::Walker,Mobility::Hover}) {
                check(b.traversable(p-Vec3{0,0,23},p+Vec3{0,0,23},m),"deck closed after editor restore");
                check(!b.passable(p+Vec3{25,0,0},m) && !b.passable(p-Vec3{25,0,0},m),
                      "repair filled in the entire trench");
            }
        }
    }
}
} // namespace

int main() {
    verifyTerrain();
    verifyFactionSlots();
    // --teams 1122 --colors 3471 followed by expanding the roster in F2.
    auto options=tc::preset(4,2);
    options.colors={2,3,6,0,4,5,6,7};
    tc::Battle b;
    b.reset(tc::Arena::Pier,options);
    auto expanded=b.settings;
    expanded.players=tc::maxPlayers;
    if (!expanded.valid() || !std::equal(options.colors.begin(),options.colors.begin()+4,expanded.colors.begin())) {
        std::fputs("Expanding a partial palette changed an active color or introduced a duplicate.\n",stderr);
        return EXIT_FAILURE;
    }
    for (int i=0;i<titan::arenaCount;++i)
        for (int n=2;n<=tc::maxPlayers;++n) verifyMap(tc::Arena(i),n);
    std::puts("Map deployment, shipping, routes and economy passed.");
}
