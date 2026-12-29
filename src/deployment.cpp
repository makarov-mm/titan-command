#include "battle.hpp"
#include "arena/district.hpp"
#include <algorithm>
#include <bitset>
#include <cmath>

namespace tc {
namespace {
// Keep allies together when slots are grouped. Use opposite corners before
// filling inner rows, preserving the original pair of bases for a duel.
constexpr int seats[][maxPlayers]{
    {0,4},             // Duel
    {0,3,4},
    {0,1,4,5},         // Two southern and two northern corners
    {0,1,3,4,5},
    {0,1,3,4,5,7},
    {0,1,2,3,4,5,7},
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
        sites[i+maxPlayers]=p+Vec3{-90*shore,0,p.z>0?100.f:-100.f};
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

SectorMap stockMap(Arena arena) {
    SectorMap map;
    map.arena=arena;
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

void Battle::reset(Arena location,Skirmish options,const SectorMap* custom) {
    const auto map=(custom && custom->arena==location && custom->valid())?*custom:stockMap(location);
    *this=Battle{};
    arena=location;
    weather=weatherAt(arena,0);
    settings=options.valid()?options:Skirmish{};
    const int players=settings.players;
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
    for(int i=0;i<drillCount;i++) relays[i].pos=onGround(arena,drills[i]);
    for(int t=0;t<players;++t) {
        credits[t]=1400;
        nextRaid[t]=firstRaid(t);
        autoplay[t]=t!=0;
        bases[t]=onGround(arena,map.starts[deploymentSeat(players,t)]);
        place(Structure::HQ,t,bases[t],true);
    }
    initCity();
    initDepots();
    for(int i=0;i<citySiteCount;++i) if(map.altered[i]) {
        if(city[i].bridge) {
            city[i].open=city[i+1].open=true;
            city[i].progress=1.f;
        } else city[i].hp=0;
    }
    buildGraph();
    refresh();
    seedMinerals(map);
    std::vector<Vec3> taken;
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
    updateSight();
}

void Battle::initDepots() {
    // Reuse two existing building lots near opposite flanks of the center.
    // Prefer compact lots with space for a patrol around the service apron.
    const auto& lots=titan::coverFor(arena);
    for(const float sign:{-1.f,1.f}) {
        const float side=titan::coasts[int(arena)].side;
        const Vec3 ideal{sign*175*side,0,sign*45};
        int best=-1;
        float score=1.e6f;
        for(int i=0;i<citySiteCount;++i) {
            const auto& lot=lots[i];
            if(lot.kind!=titan::CoverKind::Tenement || city[i].depot) continue;
            const auto size=std::max(lot.half.x,lot.half.z);
            // A service hall cannot fill a high-rise or a whole row of flats.
            if(titan::cityForm(arena,lot)!=titan::CityForm::Compact) continue;
            const float distance=length(lot.center-ideal)+std::max(0.f,size-17)*55.f;
            if(distance<score) { score=distance; best=i; }
        }
        if(best<0) continue;
        auto& yard=city[best];
        yard.depot=true;
        yard.hp=yard.maxHp=1400;
    }
}

void Battle::seedMinerals(const SectorMap& map) {
    // Grow irregular patches from the center out. Reserve dry cells only
    // once, including when a tight inlet forces neighboring seams to spread.
    constexpr int cellCount=40;
    constexpr int side=int(2*titan::kLimit/buildCell)+1;
    std::bitset<side*side> occupied;
    const auto& sites=map.ore[settings.players>2];
    const int starts=settings.players==2?2:maxPlayers;
    fields.reserve(sites.size()*cellCount);
    int deposit=0;
    for (Vec3 seed:sites) {
        const auto center=snapBuild(Structure::Silo,seed);
        std::vector<std::pair<float,int>> offsets;
        for(int z=-6;z<=6;++z) for(int x=-6;x<=6;++x) {
            const int key=(z+6)*13+x+6;
            const float edge=std::sin(key*17.f+deposit*93.f)*2.6f;
            offsets.emplace_back(1.05f*x*x+z*z+edge,key);
        }
        std::sort(offsets.begin(),offsets.end());
        int count=0;
        for (auto [priority,key]:offsets) {
            Vec3 p=center+Vec3{(key%13-6)*buildCell,0,(key/13-6)*buildCell};
            if (deposit<starts) {
                const auto home=settings.players==2?bases[deposit]:
                    map.starts[deposit];
                const float bayX=home.x-40*titan::coasts[int(arena)].side;
                if (std::abs(p.x-bayX)<30) continue;
            }
            if (!passable(p) || waterDepth(arena,p)>-7.1f) continue;
            const auto idx=int((p.z+titan::kLimit)/buildCell)*side+int((p.x+titan::kLimit)/buildCell);
            if(occupied.test(idx)) continue;
            occupied.set(idx);
            // High-value seams are in symmetric pairs, away from starting docks.
            const bool rich=map.rich[settings.players>2][deposit];
            fields.push_back({onGround(arena,p),0,0,deposit,rich});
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
        ++deposit;
    }
}
} // namespace tc
