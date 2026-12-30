// Reproducible, mirrored faction trials. Write CSV to stdout for analysis.
#include "battle.hpp"
#include <algorithm>
#include <charconv>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
using namespace tc;

void run(Arena arena,int compact,int a,int b,int seconds) {
    constexpr std::string_view names[]={"Standard","Foundry Union","Caravan"};
    auto rules=preset(2);
    rules.compact=compact;
    rules.victory=VictoryRule::AllBases;
    rules.weatherMode=WeatherMode::Dynamic;
    rules.difficulty.fill(Difficulty::Hard);
    rules.tactic.fill(Tactic::Balanced);
    rules.doctrine[0]=Doctrine(a);
    rules.doctrine[1]=Doctrine(b);
    auto world=std::make_unique<Battle>();
    world->reset(arena,rules);
    world->autoplay={true,true};
    while(world->winner<0 && world->ticks<seconds*tickRate) world->step();
    const auto name=compact==2?"Knife Pass":compact==4?"Fern Basin":titan::arenaCodes[int(arena)];
    const int winning=world->winner;
    std::cout<<name<<','<<names[a]<<','<<names[b]<<','<<world->ticks<<','
             <<(winning<0?"timeout":names[winning?b:a])<<','<<winning+1;
    for(int seat:{0,1}) {
        const auto bases=std::count_if(world->buildings.begin(),world->buildings.end(),[&](const Building& site){
            return site.team==seat && site.hp>0 && victoryTarget(site,VictoryRule::AllBases);
        });
        const auto& score=world->stats[seat];
        std::cout<<','<<world->count(seat)<<','<<bases<<','<<score.income<<','<<score.kills;
    }
    std::cout<<std::endl;
}
} // namespace

int main(int argc,char** argv) {
    const std::string_view map=argc>1?argv[1]:"compact";
    const auto usage=[] {
        std::cerr<<"Usage: simulation_duels [compact|knife|fern|all|ARENA] [1..7200 seconds per game]\n";
    };
    if(map=="--help") {usage();return 0;}
    int seconds=1200;
    if(argc>3) {usage();return 2;}
    if(argc==3) {
        const std::string_view arg=argv[2];
        const auto* end=arg.data()+arg.size();
        const auto result=std::from_chars(arg.data(),end,seconds);
        if(result.ec!=std::errc{} || result.ptr!=end || seconds<1 || seconds>7200) {usage();return 2;}
    }
    bool ran=false;
    const auto series=[&](Arena arena,int compact) {
        if(!ran) std::cout<<"map,seat1,seat2,ticks,winner,winning_seat,units1,bases1,income1,kills1,units2,bases2,income2,kills2\n";
        ran=true;
        for(int a=0;a<3;++a) for(int b=a+1;b<3;++b) {
            run(arena,compact,a,b,seconds);
            run(arena,compact,b,a,seconds);
        }
    };
    if(map=="compact" || map=="knife" || map=="all") series(compactArena(2),2);
    if(map=="compact" || map=="fern" || map=="all") series(compactArena(4),4);
    for(int i=0;i<titan::arenaCount;++i)
        if(map=="all" || map==titan::arenaCodes[i]) series(Arena(i),0);
    if(!ran) {usage();return 2;}
}
