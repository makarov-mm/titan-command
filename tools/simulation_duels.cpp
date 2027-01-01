// Reproducible, mirrored faction trials. Write CSV to stdout for analysis.
#include "battle.hpp"
#include <algorithm>
#include <charconv>
#include <iostream>
#include <iterator>
#include <memory>
#include <string_view>

namespace {
using namespace tc;

constexpr std::string_view names[]={"Standard","Foundry Union","Caravan"};
constexpr std::string_view tactics[]={"balanced","fortress","economy","rush"};
static_assert(std::size(tactics)==int(Tactic::Count));

void run(Arena arena,int compact,int a,int b,int seconds,Tactic tactic,bool reverse=false) {
    // Same-faction runs test every geographic start at the map's full capacity.
    const bool starts=a==b;
    auto rules=preset(starts?(compact?compact:maxPlayers):2);
    rules.compact=compact;
    // Keep seat order, faction, RNG and the duel ore layer fixed. Only
    // exchange the two deployment markers, independently of swapping sides.
    if(reverse) std::swap(rules.positions[0],rules.positions[1]);
    rules.victory=VictoryRule::AllBases;
    rules.weatherMode=WeatherMode::Dynamic;
    rules.difficulty.fill(Difficulty::Hard);
    rules.tactic.fill(tactic);
    std::fill_n(rules.doctrine.begin(),rules.players,Doctrine(a));
    if(!starts) rules.doctrine[1]=Doctrine(b);
    auto world=std::make_unique<Battle>();
    world->reset(arena,rules);
    std::fill_n(world->autoplay.begin(),rules.players,true);
    while(world->winner<0 && world->ticks<seconds*tickRate) world->step();
    const auto name=compact==2?"Knife Pass":compact==4?"Fern Basin":titan::arenaCodes[int(arena)];
    const int winning=world->winner;
    if(starts) {
        for(int seat=0;seat<rules.players;++seat) {
            const auto& score=world->stats[seat];
            std::cout<<name<<','<<names[a]<<','<<seat+1<<','<<rules.startIndex(seat)+1<<','
                     <<world->ticks<<','<<score.income<<','<<world->count(seat)<<','
                     <<score.kills<<','<<int(world->defeated[seat])<<','<<winning+1<<'\n';
        }
        return;
    }
    std::cout<<name<<','<<names[a]<<','<<names[b]<<','<<world->ticks<<','
             <<(winning<0?"timeout":names[winning?b:a])<<','<<winning+1;
    for(int seat:{0,1}) {
        const auto bases=std::count_if(world->buildings.begin(),world->buildings.end(),[&](const Building& site){
            return site.team==seat && site.hp>0 && victoryTarget(site,VictoryRule::AllBases);
        });
        const auto& score=world->stats[seat];
        std::cout<<','<<world->count(seat)<<','<<bases<<','<<score.income<<','<<score.kills;
    }
    if(reverse) std::cout<<','<<rules.startIndex(0)+1<<','<<rules.startIndex(1)+1;
    std::cout<<std::endl;
}
} // namespace

int main(int argc,char** argv) {
    const std::string_view map=argc>1?argv[1]:"compact";
    const auto usage=[] {
        std::cerr<<"Usage: simulation_duels [compact|knife|fern|all|ARENA] [1..7200 seconds per game]"
                    " [balanced|fortress|economy|rush|starts] [reverse]\n";
    };
    if(map=="--help") {usage();return 0;}
    int seconds=1200;
    if(argc>5) {usage();return 2;}
    if(argc>=3) {
        const std::string_view arg=argv[2];
        const auto* end=arg.data()+arg.size();
        const auto result=std::from_chars(arg.data(),end,seconds);
        if(result.ec!=std::errc{} || result.ptr!=end || seconds<1 || seconds>7200) {usage();return 2;}
    }
    const std::string_view mode=argc>=4?argv[3]:"balanced";
    const bool reverse=argc==5;
    if(reverse && (std::string_view(argv[4])!="reverse" || mode=="starts")) {usage();return 2;}
    const auto tactic=std::find(std::begin(tactics),std::end(tactics),mode);
    if(mode!="starts" && tactic==std::end(tactics)) {usage();return 2;}
    bool ran=false;
    const auto series=[&](Arena arena,int compact) {
        if(!ran) {
            std::cout<<(mode=="starts"?"map,faction,seat,pad,ticks,income,units,kills,defeated,winning_seat":
                "map,seat1,seat2,ticks,winner,winning_seat,units1,bases1,income1,kills1,units2,bases2,income2,kills2");
            if(reverse) std::cout<<",pad1,pad2";
            std::cout<<'\n';
        }
        ran=true;
        if(mode=="starts") {
            for(int a=0;a<3;++a) run(arena,compact,a,a,seconds,Tactic::Balanced);
            return;
        }
        const auto choice=Tactic(tactic-std::begin(tactics));
        for(int a=0;a<3;++a) for(int b=a+1;b<3;++b) {
            run(arena,compact,a,b,seconds,choice,reverse);
            run(arena,compact,b,a,seconds,choice,reverse);
        }
    };
    if(map=="compact" || map=="knife" || map=="all") series(compactArena(2),2);
    if(map=="compact" || map=="fern" || map=="all") series(compactArena(4),4);
    for(int i=0;i<titan::arenaCount;++i)
        if(map=="all" || map==titan::arenaCodes[i]) series(Arena(i),0);
    if(!ran) {usage();return 2;}
}
