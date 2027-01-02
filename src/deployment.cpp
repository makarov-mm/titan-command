#include "map_roster.hpp"
#include "arena/district.hpp"
#include "arena/compact.hpp"
#include <algorithm>
#include <bitset>
#include <cmath>

namespace tc {
namespace {
// The first N markers use the traditional formation. Every unused pad
// follows in map order, so a smaller roster can also deploy there.
constexpr int seats[][maxPlayers]{
    {0,4,1,2,3,5,6,7}, // Duel
    {0,3,4,1,2,5,6,7},
    {0,1,4,5,2,3,6,7}, // Two southern and two northern corners
    {0,1,3,4,5,2,6,7},
    {0,1,3,4,5,7,2,6},
    {0,1,2,3,4,5,7,6},
    {0,1,2,3,4,5,6,7}
};
static_assert(std::size(seats)==maxPlayers-1);

// Larger games keep the same total ore budget. Give each cleared yard a
// starting seam and an expansion field. The remaining eight are contested.
auto oreSites(Arena arena,int players) {
    auto sites=titan::mineralSites(arena);
    if(players==2) return sites;
    const auto pads=titan::deploymentSites(arena);
    const float shore=titan::coasts[int(arena)].side;
    for(int i=0;i<maxPlayers;++i) {
        const auto p=snapBuild(Structure::HQ,pads[i]);
        sites[i]=p+Vec3{-90*shore,0,10};
        const float expansion=(arena==Arena::Archipelago || arena==Arena::Flooded) && i%4>=2?65.f:100.f;
        sites[i+maxPlayers]=p+Vec3{-90*shore,0,p.z>0?expansion:-expansion};
    }
    for (int i=0;i<4;++i) {
        const float dz=i<2?1.f:-1.f;
        const float x=i%2?-245.f:-80.f;
        sites[16+2*i]={shore*x,0,dz*405.f};
        sites[17+2*i]={shore*x,0,dz*103.f};
    }
    return sites;
}
} // namespace

int deploymentSeat(int players,int slot) {
    return players>=2 && players<=maxPlayers && slot>=0 && slot<players ? seats[players-2][slot] : -1;
}

SectorMap stockMap(Arena arena,int compact) {
    SectorMap map;
    map.arena=arena;
    if((compact==2 || compact==4) && arena==compactArena(compact)) {
        map.compact=compact;
        map.name=compact==2?"Knife Pass":"Fern Basin";
        for(int i=0;i<compact;++i)
            map.starts[compactPads[i]]=compact==2?titan::cutStarts[i]:titan::basinStarts[i];
        map.drills=compact==2?titan::cutDrills:titan::basinDrills;
        for(int i=0;i<map.deposits();++i) {
            map.ore[0][i]=compact==2?titan::cutOres[i]:titan::basinOres[i];
            map.rich[0][i]=i>=map.deposits()-compact;
        }
        return map;
    }
    map.name=titan::arenaCodes[int(arena)];
    map.starts=titan::deploymentSites(arena);
    for(auto& p:map.starts) p=snapBuild(Structure::HQ,p);
    map.drills=titan::drillSites(arena);
    for(int layer:{0,1}) {
        map.ore[layer]=oreSites(arena,layer?8:2);
        for(int i=0;i<24;i++) {
            map.ore[layer][i]=snapBuild(Structure::Silo,map.ore[layer][i]);
            map.rich[layer][i]=layer ? i>=16 && (i%2!=0) : (i/2==3 || i/2==8 || i/2==11);
        }
    }
    return map;
}

Vec3 startPoint(Arena arena,int players,int slot) {
    if(players<2 || players>maxPlayers || slot<0 || slot>=players) return {};
    const int seat=seats[players-2][slot];
    const auto p=titan::deploymentSites(arena)[seat];
    return onGround(arena,snapBuild(Structure::HQ,p));
}

int Skirmish::padAt(int index) const {
    if(index<0 || index>=maxPlayers || players<2 || players>maxPlayers) return -1;
    if(compact) {
        if((compact!=2 && compact!=4) || players>compact || index>=compact) return -1;
        if(players==2) return compactPads[index];
        // Fern Basin has only the four corner pads, even with three armies.
        return seats[compact-2][index];
    }
    return seats[players-2][index];
}

int Skirmish::startIndex(int player) const {
    return player<0 || player>=maxPlayers ? -1 : padAt(positions[player]);
}

int Skirmish::oreLayer() const {
    if(compact) return 0;
    // The duel layer only provisions the original two diagonally opposed
    // yards. The squad layer supplies every other possible pair of starts.
    return players>2 || positions[0]>1 || positions[1]>1;
}

void Skirmish::setPlayers(int count) {
    if(count==players) return;
    const auto previous=*this;
    players=count;
    if(count<2 || previous.positions==Skirmish{}.positions) return;
    // Marker ordinals can change with the formation. Re-identify each pad
    // by its map ID so explicit assignments stay at the same coordinates.
    const int limit=compact==2 || compact==4 ? compact : maxPlayers;
    for(int i=0;i<limit;++i) {
        const auto pad=previous.startIndex(i);
        for(int j=0;j<limit;++j) if(padAt(j)==pad) {
            positions[i]=j;
            break;
        }
    }
}

Vec3 Battle::startingPoint(int player) const {
    if(player<0 || player>=settings.players) return {};
    if(player==0) player=guestLayout;
    else if(player==guestLayout) player=0;
    const int seat=settings.startIndex(player);
    return seat<0?Vec3{}:onGround(ground(),startSites[seat]);
}

Skirmish Battle::rematch() const {
    auto rules=settings;
    if(guestLayout) std::swap(rules.positions[0],rules.positions[guestLayout]);
    return rules;
}

void Battle::reset(Arena location,Skirmish options,const SectorMap* custom) {
    if(!options.valid()) options=Skirmish{};
    if(options.compact && compactArena(options.compact)!=location) options.compact=0;
    const auto map=(custom && custom->arena==location && custom->compact==options.compact && custom->valid())?
                   *custom:stockMap(location,options.compact);
    *this=Battle{};
    arena=location;
    landform=map.landform();
    weather=weatherAt(arena,0,options.weatherMode);
    settings=options;
    night=settings.night;
    const int players=settings.players;
    startSites=map.starts;
    // CLI rosters may only specify active colors. Keep inactive slots in
    // the palette permutation too, so increasing the player count in F2
    // always reveals a distinct, selectable color.
    std::array<bool,maxPlayers> used{};
    for (int i=0;i<maxPlayers;++i) {
        int& color=settings.colors[i];
        if (color<0 || color>=maxPlayers || used[color])
            color=int(std::find(used.begin(),used.end(),false)-used.begin());
        used[color]=true;
    }
    effects.reserve(128);
    cells.resize(bins*bins);
    const auto drills=map.drills;
    static_assert(drills.size()==drillCount);
    for(int i=0;i<drillCount;i++) relays[i].pos=onGround(ground(),drills[i]);
    for(int t=0;t<players;++t) {
        credits[t]=1400;
        nextRaid[t]=firstRaid(t);
        autoplay[t]=t!=0;
        bases[t]=startingPoint(t);
        place(Structure::HQ,t,bases[t],true);
    }
    initCity();
    initDepots(map);
    for(int i=0;i<citySiteCount;++i) if(map.altered[i]) {
        if(city[i].bridge) {
            city[i].open=city[i+1].open=true;
            city[i].progress=city[i+1].progress=1.f;
            city[i].hp=city[i+1].hp=crossingHealth;
        } else city[i].hp=0;
    }
    std::vector<Vec3> taken;
    for(const auto& item:map.pieces) {
        for(int t=0;t<players;++t) if(settings.startIndex(t)==item.pad) {
            const auto side=settings.doctrine[t];
            if(item.unit) {
                deploy(mapUnit(side,Role(item.kind)),t,item.pos);
                if(mobility(units.back())!=Mobility::Air) taken.push_back(item.pos);
            } else place(mapBuilding(side,Structure(item.kind)),t,item.pos,true);
            break;
        }
    }
    buildGraph();
    // An older map may have placed a vehicle on a hillside that its
    // chassis cannot now traverse. Reserve every other authored slot.
    for(auto& u:units) {
        const auto m=mobility(u);
        if(m==Mobility::Air || passable(u.pos,m)) continue;
        u.pos=u.waypoint=slot(u.pos,taken,m);
        taken.push_back(u.pos);
    }
    refresh();
    seedMinerals(map);
    initWorks();
    for (int team=0;team<players;++team) {
        // Leave the two paved flanks clear for the player's first buildings.
        // The tanks face the center with a fire team directly behind them.
        const float dir=bases[team].z<0 ? 1.f : -1.f;
        for (int i=0;i<5;++i) {
            const Vec3 offset=i<2?Vec3{i?9.f:-9.f,0,dir*37.f}:
                                  Vec3{(i-3)*11.f,0,dir*23.f};
            const Vec3 p=slot(bases[team]+offset,taken);
            deploy(i<2?Role::Tank:Role::Rifleman,team,p);
            taken.push_back(p);
        }
    }
    effects.clear();
    spawnWildlife();
    updateSight();
    sampleReport();
}

namespace {
// Reserve the two existing central parcels for different services. Keep
// their IDs when loading a match made before the land services split.
std::array<int,2> depotPair(Arena location) {
    const auto& lots=titan::coverFor(location);
    std::array<int,2> pair;
    pair.fill(-1);
    for(int j=0;j<2;++j) {
        const float sign=j?1.f:-1.f;
        const Vec3 ideal{sign*175*titan::coasts[int(location)].side,0,sign*45};
        float score=1.e6f;
        for(int i=0;i<citySiteCount;++i) {
            const auto& lot=lots[i];
            if(i==pair[0] || lot.dock || lot.kind!=titan::CoverKind::Tenement ||
               titan::cityForm(location,lot)!=titan::CityForm::Compact) continue;
            const float size=std::max(lot.half.x,lot.half.z);
            const float distance=length(lot.center-ideal)+std::max(0.f,size-17)*55.f;
            if(distance<score) { score=distance; pair[j]=i; }
        }
    }
    return pair;
}
}

ServiceKind SectorMap::depot(int index) const {
    if(index<0 || index>=citySiteCount || !visibleLot(index)) return NoService;
    const auto& pair=titan::arenaData<depotPair>(arena);
    if(index==pair[0]) return Garage;
    if(index==pair[1]) return Hospital;
    // Cropping Fern Basin cuts the channel in two. A dock would give
    // ships from just one of the two home ports access to the service.
    return !compact && titan::coverFor(arena)[index].dock?DryDock:NoService;
}

void Battle::initDepots(const SectorMap& map) {
    for(int i=0;i<citySiteCount;++i) if(const auto kind=map.depot(i)) {
        auto& yard=city[i];
        yard.depot=kind;
        yard.hp=yard.maxHp=depotHealth;
    }
}

void Battle::seedMinerals(const SectorMap& map) {
    // Grow irregular patches from the center out. Reserve dry cells only
    // once, including when a tight inlet forces neighboring seams to spread.
    constexpr int cellCount=40;
    constexpr int side=int(2*titan::kLimit/buildCell)+1;
    std::bitset<side*side> occupied;
    const int layer=settings.oreLayer();
    const int starts=map.compact?map.compact:layer?maxPlayers:2;
    fields.reserve(map.deposits()*cellCount);
    for(int deposit=0;deposit<map.deposits();++deposit) {
        const auto seed=map.ore[layer][deposit];
        const auto center=snapBuild(Structure::Silo,seed);
        std::vector<std::pair<float,int>> offsets;
        for(int z=-6;z<=6;++z) for(int x=-6;x<=6;++x) {
            const int key=(z+6)*13+x+6;
            const float edge=titan::syncmath::sin(key*17.f+deposit*93.f)*2.6f;
            offsets.emplace_back(1.05f*x*x+z*z+edge,key);
        }
        std::sort(offsets.begin(),offsets.end());
        int count=0;
        for (auto [priority,key]:offsets) {
            Vec3 p=center+Vec3{(key%13-6)*buildCell,0,(key/13-6)*buildCell};
            if (deposit<starts) {
                const auto home=map.starts[layer?deposit:compactPads[deposit]];
                const float bayX=home.x-40*titan::coasts[int(arena)].side;
                if (std::abs(p.x-bayX)<30) continue;
            }
            if (!passable(p) || waterDepth(ground(),p)>-7.1f) continue;
            const auto idx=int((p.z+titan::kLimit)/buildCell)*side+int((p.x+titan::kLimit)/buildCell);
            if(occupied.test(idx)) continue;
            occupied.set(idx);
            // High-value seams are in symmetric pairs, away from starting docks.
            const bool rich=map.rich[layer][deposit];
            fields.push_back({onGround(ground(),p),0,0,deposit,rich});
            if (++count==cellCount) break;
        }
        // Rank by occupied neighbors, breaking ties by the original distance
        // order. Concave shores and rock cutouts get sparse edges too.
        const auto first=fields.end()-count;
        const auto density=[&](const Mineral& f) {
            int score=0;
            for(auto it=first;it!=fields.end();++it) {
                const auto delta=it->pos-f.pos;
                const float d=delta.x*delta.x+delta.z*delta.z;
                score+=d<=209.f?4:d<=510.f?1:0;
            }
            return score;
        };
        for(auto it=first;it!=fields.end();++it) it->amount=density(*it);
        std::stable_sort(first,fields.end(),[](const Mineral& a,const Mineral& b) {
            return a.amount>b.amount;
        });
        // 8*200 + 12*150 + 10*100 + 10*40 = 4800 ore per field.
        for(int i=0;i<count;++i)
            first[i].amount=first[i].initial=i<8?200:i<20?150:i<30?100:40;
    }
}
} // namespace tc
