#include "exhibition.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
namespace {
constexpr int platoon=24;
constexpr Role wave[]={Role::Brawler,Role::Flanker,Role::Brawler,Role::FlameTank,
    Role::Marksman,Role::Helicopter,Role::Artillery,Role::Rocketeer,Role::Flanker,
    Role::Brawler,Role::Strider,Role::Rifleman,Role::Flanker,Role::Marksman};
float sign(int team) {return team?-1.f:1.f;}
}
Exhibition::Exhibition(Arena sector) {
    // Own a separate skirmish on the same baked sector. There are no HQs,
    // construction orders or victory objectives in this demonstration.
    battle.reset(sector,preset(2));
    battle.autoplay={};
    battle.units.clear();
    battle.buildings.clear();
    battle.effects.clear();
    battle.buildGraph();
    // Look for a wide, unobstructed stretch running along world X, which
    // projects from the upper left to the lower right with camera turn 0.
    float best=-1.e9f;
    for(int z=-272;z<=272;z+=16) for(int x=-168;x<=168;x+=16) {
        const Vec3 p{float(x),0,float(z)};
        if(!battle.passable(p)) continue;
        float score=-.017f*(std::abs(x)+std::abs(z));
        for(int lane=-2;lane<=2;lane++) for(int j=-12;j<=12;j++) {
            Vec3 q=p+Vec3{j*16.f,0,lane*14.f};
            if(!battle.passable(q)) score-=std::abs(j)<=3?12.f:1.f;
        }
        for(const auto& r:battle.relays) if(lengthSq(p-r.pos)<60*60) score-=18;
        if(score>best) {best=score;focus=onGround(sector,p);}
    }
    for(int i=0;i<platoon;i++) for(int team:{0,1})
        reinforce(team,19.f+float(i/5)*42.f+float((i*7)%11));
    battle.effects.clear();
    for(int t=0;t<72;++t) step();
}
void Exhibition::march(Unit& u,float lane) {
    const auto m=mobility(u);
    auto dest=battle.slot(focus+Vec3{sign(u.team)*10.f,0,lane}, {},m);
    u.path=battle.route(u.pos,dest,m);
    u.attackMove=true;
}
void Exhibition::reinforce(int team,float back) {
    const int n=serial[team]++;
    const float lane=float((n*3+team)%5-2)*15.f;
    const auto role=wave[(n+team*2)%std::size(wave)];
    auto p=focus+Vec3{-sign(team)*back,0,lane};
    if(role!=Role::Helicopter) p=battle.slot(p,{},Mobility::Land);
    battle.deploy(role,team,p);
    auto& u=battle.units.back();
    u.yaw=u.baseYaw=sign(team)*1.57079633f;
    // Shorter-lived actors keep both reinforcement lanes in motion.
    u.hp=u.maxHp*=.53f;
    march(u,lane*.76f);
    born[u.id]=battle.ticks;
}
void Exhibition::step() {
    battle.step();
    std::fill(battle.sight.begin(),battle.sight.end(),static_cast<unsigned char>(3));
    if(battle.ticks%15) return;
    std::erase_if(born,[&](const auto& pair){return !battle.find(pair.first);});
    int count[2]{},front[2]{};
    for(auto& u:battle.units) {
        ++count[u.team];
        const float progress=(u.pos.x-focus.x)*sign(u.team);
        if(progress>-70) ++front[u.team];
        if(u.path.empty() && u.target<0 && (progress<-25 || progress>18))
            march(u,float((u.id%5)-2)*9.f);
        // Keep stalled stragglers from filling the roster indefinitely.
        if(battle.ticks-born[u.id]>38*tickRate || progress>48)
            u.incoming+=u.maxHp*.12f;
    }
    for(int team:{0,1}) {
        // A side losing the centre gets a closer reserve. Reinforcements
        // normally approach from the edge and never target the far spawn.
        const int deficit=front[1-team]-front[team];
        const bool relief=front[team]<3 || deficit>4;
        if(count[team]<platoon || (relief && count[team]<platoon+3))
            reinforce(team,(relief?78.f:218.f)+float(serial[team]%5)*8.f);
    }
}
void Exhibition::advance(float seconds) {
    accumulator+=std::clamp(seconds,0.f,.15f);
    while(accumulator>=1.f/tickRate) {
        accumulator-=1.f/tickRate;
        step();
    }
}
} // namespace tc
