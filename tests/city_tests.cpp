#include "battle.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool ok,const char* what) {
    if(!ok) {
        std::fprintf(stderr,"City test failed: %s\n",what);
        std::exit(EXIT_FAILURE);
    }
}
void advance(Battle& b,int n) {
    while(n-->0) b.step();
}

void exercise(Arena map) {
    Battle b;
    b.reset(map);
    b.autoplay={};
    const auto& lots=titan::coverFor(map);
    int house=-1,ramp=-1,total=0;
    for(int i=0;i<citySiteCount;++i) {
        if(lots[i].kind==titan::CoverKind::Tenement && !b.city[i].depot) house=i;
        if(lots[i].kind==titan::CoverKind::WestApproach) {
            ++total;
            check(b.city[i].bridge && b.city[i+1].bridge,"missing span");
            ramp=i;
        }
    }
    check(house>=0 && total==4,"sector cover");
    const auto& box=lots[house];
    auto& site=b.city[house];
    b.units.resize(1);
    auto& gun=b.units.front();
    gun.pos=onGround(map,box.center+Vec3{0,0,box.half.z+6});
    b.updateSight();
    check(b.cityAt(box.center)==house && !b.passable(box.center),"initial house");
    check(!b.cityOrder({gun.id},-1) && !b.cityOrder({gun.id},citySiteCount),"invalid site");
    const float roof=2*box.half.y-.8f;
    const Vec3 from{box.center.x-box.half.x-1,roof,box.center.z};
    const Vec3 to{box.center.x+box.half.x+1,roof,box.center.z};
    check(!b.visible(from,to),"upper floors block fire");
    check(b.cityOrder({gun.id},house),"order demolition");
    int observed=0;
    for(int i=0;i<tickRate*22 && site.hp>0;++i) {
        b.step();
        observed|=1<<site.stage();
        if(site.hp>0) check(!b.passable(box.center),"damaged houses still obstruct movement");
        if(site.stage()==1) check(b.visible(from,to),"missing upper floor no longer blocks fire");
    }
    check(observed==15 && site.hp==0 && site.knownStage==3,"demolition progression");
    check(b.passable(box.center) && b.cityAt(box.center)<0 && !b.coverActive(house,true),
          "cleared footprint");
    check(std::any_of(b.effects.begin(),b.effects.end(),[](auto& e){
        return e.kind==Fx::Explosion && e.phase==3;
    }),"collapse effects");
    check(!b.cityOrder({gun.id},house),"collapsed site untargetable");
    b.reset(map);
    b.autoplay={};
    b.units.clear();
    auto& target=b.city[house];
    b.effects.push_back({Fx::Shell,box.center,box.center,0,0,.01f});
    b.step();
    check(target.hp==target.maxHp-180,"indirect fire damages tenements");

    const auto west=lots[ramp].center, east=lots[ramp+1].center;
    const auto a=onGround(map,west-Vec3{23,0,0}), d=onGround(map,east+Vec3{23,0,0});
    check(!b.traversable(a,d) && !b.passable(east),"broken crossing");
    Unit engineer;
    engineer.id=222;
    engineer.team=0;
    engineer.pos=a;
    engineer.role=Role::Engineer;
    engineer.hp=engineer.maxHp=190;
    engineer.speed=9;
    b.units={engineer};
    b.updateSight();
    check(b.cityAt(west)==ramp && b.cityOrder({engineer.id},ramp),"begin restoration");
    advance(b,2*tickRate);
    auto& left=b.city[ramp];
    auto& right=b.city[ramp+1];
    check(left.progress>.23f && left.progress==right.progress,"paired repairs");
    b.stop({engineer.id});
    b.step();
    check(left.progress==0 && !left.open,"stop interrupts");
    check(b.cityOrder({engineer.id},ramp),"resume order");
    advance(b,tickRate);
    Unit enemy=engineer;
    enemy.team=1;
    enemy.id++;
    enemy.pos=d;
    enemy.role=Role::Submarine;
    b.units.push_back(enemy);
    const auto progress=left.progress;
    b.step();
    check(!b.canSeeUnit(0,b.units.back()) && !left.contested && left.progress>progress,
          "no hidden submarine contact from a bridge repair");
    b.units.back().role=Role::Engineer;
    b.step();
    check(left.contested && left.progress==0,"hostile patrol interrupts work");
    b.units.pop_back();
    advance(b,tickRate);
    b.units.front().incoming=1000;
    b.step();
    check(!left.open && !right.open && left.progress==0,"dead engineer cannot finish");
    b.units={engineer};
    b.units.front().pos=onGround(map,a-Vec3{0,0,24});
    b.updateSight();
    check(b.cityOrder({engineer.id},ramp),"route engineer to ramp");
    advance(b,14*tickRate);
    check(left.open && right.open && !left.contested,"restore crossing");
    check(b.traversable(a,d) && b.traversable(d,a,Mobility::Hover) && b.passable(west) &&
          b.passable(east) && b.cityAt(east)<0,"new direct route");
    check(b.find(engineer.id) && b.find(engineer.id)->crossing<0,"crew survives repair");
    b.reset(map);
    check(!b.city[ramp].open && b.city[house].hp==site.maxHp,"reset restores city");
}
}
int main() {
    for(int i=0;i<titan::arenaCount;++i) exercise(Arena(i));
    std::puts("Urban demolition, blast damage, Engineer interruptions and route openings passed.");
}
