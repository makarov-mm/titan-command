#include "battle.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void require(bool ok,const char* why) {
    if(!ok) {std::fprintf(stderr,"Frontier: %s\n",why);std::exit(EXIT_FAILURE);}
}
void advance(Battle& b,int n) {
    for(int i=0;i<n;++i) b.step();
}
Battle field() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    return b;
}
Unit soldier(Role role,int id,Vec3 p,int team=0) {
    Unit u;
    u.role=role;
    u.id=id;
    u.team=team;
    u.pos=p;
    u.hp=u.maxHp=spec(role).hp;
    u.speed=spec(role).speed;
    u.design=spec(role).design;
    return u;
}
void walls() {
    auto b=field();
    const auto home=b.bases[0];
    const auto first=home+Vec3{-30,0,-30};
    int anchor=b.extendWall(-1,first);
    require(anchor>0 && b.buildings.size()==3 && !b.passable(first),"first wall reserves a cell");
    const auto end=first+Vec3{110,0,9};
    auto p=b.wallPlan(anchor,end);
    require(!p.issue && p.count==7 && p.cost==7*spec(Structure::Wall).cost && p.cells[6].z==first.z &&
        p.cells[6].x==first.x+70,"cardinal projection and maximum length");
    auto balance=b.credits[0];
    b.units.push_back(soldier(Role::GunnerBot,101,p.cells[4]));
    const auto blocked=b.wallPlan(anchor,end);
    require(blocked.blocked[4] && !blocked.blocked[0] && !blocked.blocked[6],"only occupied segment marked");
    require(b.extendWall(anchor,end)<0 && b.credits[0]==balance && b.buildings.size()==3,
            "a single occupied cell cancels the entire extension");
    b.units.clear();
    b.credits[0]=p.cost-1;
    require(b.extendWall(anchor,end)<0 && b.credits[0]==p.cost-1,"no partial purchase");
    b.credits[0]=balance;
    int tail=b.extendWall(anchor,end);
    require(tail>anchor && b.credits[0]==balance-p.cost && b.buildings.size()==10,"atomic extension");
    const auto remote=p.cells[6]+Vec3{10,0,0};
    require(b.extendWall(tail,remote)<0,"unfinished wall cannot chain outside the base radius");
    advance(b,3*tickRate);
    require(!b.wallPlan(tail,remote).issue,"finished wall enables the next extension");
    auto point=p.cells[3];
    for(const auto& q:b.buildings) if(q.type==Structure::Wall)
        require(q.hp==q.maxHp && q.progress==1,"independent segments finish together");
    require(!b.passable(point),"intact wall closes route");
    b.buildings[6].incoming=500;
    b.step();
    require(b.buildings[6].hp==1300 && !b.passable(point),"damaged segment is still an obstacle");
    b.buildings[6].incoming=1300;
    b.step();
    require(b.passable(point) && !b.passable(p.cells[2]) && !b.passable(p.cells[4]),"breach is navigable");
}
void deploy() {
    auto b=field();
    const int id=100;
    Vec3 target{};
    b.units.push_back(soldier(Role::Crawler,id,b.bases[0]));
    for(int x=-5;x<=5;++x) {
        target=b.bases[0]+Vec3{x*10.f,0,-80};
        b.units.front().pos=target;
        b.updateSight();
        if(!b.deployIssue(id)) break;
    }
    require(!b.deployIssue(id),"free destination for crawler");
    require(b.canBuild(Structure::HQ,target),"distant site outside construction radius");
    b.credits[0]=0;
    b.units.push_back(soldier(Role::Medic,id+1,target+Vec3{10,0,0}));
    require(b.deployHQ(id) && b.find(id) && b.buildings.size()==2,"occupied landing leaves crawler intact");
    b.units.pop_back();
    require(!b.deployHQ(id) && !b.find(id) && b.buildings.size()==3,"mobile HQ deployed");
    const auto& base=b.buildings.back();
    require(base.type==Structure::HQ && base.hp==base.maxHp && base.progress==1 &&
        b.credits[0]==0 && b.power[0]==40 && !b.passable(base.pos),"complete second headquarters");
    b.buildings[0].hp=0;
    b.step();
    require(b.winner<0 && !b.defeated[0] && b.bases[0].z==target.z,"second headquarters survives primary loss");
}
void medical() {
    auto b=field();
    auto p=b.bases[0]+Vec3{0,0,-40};
    b.units={soldier(Role::Medic,100,p),soldier(Role::Rocketeer,101,p+Vec3{5,0,0}),
             soldier(Role::Tank,102,p+Vec3{-8,0,0}),soldier(Role::Rifleman,103,p+Vec3{0,0,-5},1)};
    for(auto& u:b.units) u.hp-=150;
    require(!b.repair({100},102) && !b.repair({100},103),"no vehicle or enemy treatment");
    advance(b,72);
    require(b.find(101)->hp>b.find(101)->maxHp-105 && b.find(100)->hp==b.find(100)->maxHp-150 &&
            b.find(103)->hp==b.find(103)->maxHp-150,
            "triage heals nearby friendly infantry only");
    b.units[1].pos=p+Vec3{32,0,0};
    advance(b,18);
    require(b.units[0].path.empty(),"automatic treatment does not chase");
    require(b.repair({100},101),"ordered treatment accepts wounded infantry");
    advance(b,420);
    require(b.find(101)->hp==b.find(101)->maxHp,"explicit pursuit and treatment");
    for(Role role:{Role::GunnerBot,Role::FlameBot,Role::LaserBot}) {
        b.units={soldier(Role::Medic,100,p),soldier(role,101,p+Vec3{5,0,0}),
                 soldier(Role::Engineer,102,p+Vec3{5,0,-5})};
        auto& bot=b.units[1];
        bot.hp-=150;
        require(!b.repair({100},101),"medics cannot heal bots");
        advance(b,72);
        require(b.find(101)->hp==b.find(101)->maxHp-150,"automatic triage ignores bots");
        // Keep the automatic repair truck out of the Medic-only interval.
        b.units.push_back(soldier(Role::RepairTruck,103,p+Vec3{10,0,0}));
        require(b.repair({102},101) && b.repair({103},101),"field repairs accepted by bots");
        advance(b,3*tickRate);
        require(b.find(101)->hp==b.find(101)->maxHp,"engineer and truck repair bots");
        b.units[1].incoming=10000;
        b.step();
        require(!b.find(101) && std::any_of(b.effects.begin(),b.effects.end(),[&](const Effect& e){
            return e.kind==Fx::Wreck && e.role==role && !e.fallenSoldier();
        }),"bot destruction leaves mechanical wreckage");
    }
}
void explosives() {
    auto b=field();
    auto p=b.bases[0]+Vec3{0,0,-40};
    b.units={soldier(Role::Minelayer,100,p)};
    require(!b.layMines({100}) && b.layMines({100}) && b.mines.size()==1,"cooldown applied");
    b.units.push_back(soldier(Role::Tank,101,p+Vec3{4,0,0},1));
    advance(b,2*tickRate-1);
    require(b.mines.size()==1,"mine needs arming time");
    b.units.back().pos=p+Vec3{4,0,0};
    b.step();
    const auto* layer=b.find(100);
    require(b.mines.empty() && b.find(101)->hp==350 && layer && layer->hp==layer->maxHp &&
            layer->maxHp==spec(Role::Minelayer).hp && layer->damageDealt==900 && layer->stars==0,
            "one mine earns damage credit without promotion or friendly fire");
    advance(b,mineReload);
    b.units.pop_back();
    require(!b.layMines({100}),"renewed charge");
    advance(b,mineReload);
    require(b.mines.size()==1 && b.layMines({100}),"friendly traffic and spacing limit");
    b.reset(Arena::Pier);
    require(b.mines.empty(),"reset clears minefield");
}
}
int main() {
    walls();deploy();medical();explosives();
    std::puts("Frontier checks passed.");
}
