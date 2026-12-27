#include <windows.h>
#include "layout_ui.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool ok,const char* why) {
    if(!ok) {
        std::fprintf(stderr,"New orders: %s\n",why);
        std::exit(EXIT_FAILURE);
    }
}
Vec2 button(const Client& c,int id) {
    const LayoutUI layout(c);
    auto r=layout.px(layout.box(id));
    return {r.x+r.w*.5f,r.y+r.h*.5f};
}
void click(Client& c,Vec2 point,int mouse=0) {
    c.pointer(point);
    c.press(mouse,false);
    c.release(mouse,false);
}
void action(Client& c,int id) {
    const auto p=button(c,id);
    check(c.action(p)==id,"unreachable or overlapping HUD button");
    click(c,p);
}
void start(Client& c) {
    c.reset(Arena::Pier);
    c.battle.autoplay={};
    c.battle.units.clear();
    c.selected.clear();
}
Unit make(Role role,int id,Vec3 at) {
    Unit u;
    const auto& bp=spec(role);
    u.id=id;
    u.role=role;
    u.design=bp.design;
    u.kit=bp.kit;
    u.speed=bp.speed;
    u.range=bp.range;
    u.hp=u.maxHp=bp.hp;
    u.pos=at;
    return u;
}
Vec3 clearLane(const Battle& b) {
    for(float x=-250;x<200;x+=10) for(float z=-310;z<300;z+=20) {
        const Vec3 p{x,0,z};
        if(b.traversable(p+Vec3{0,0,20},p-Vec3{0,0,50})) return p;
    }
    check(false,"open lane");
    return {};
}
void mines(Client& c) {
    start(c);
    auto& b=c.battle;
    const auto p=clearLane(b);
    b.units={make(Role::Minelayer,601,p),make(Role::Minelayer,602,p+Vec3{0,0,14}),
             make(Role::Tank,603,p-Vec3{0,0,20})};
    b.updateSight();
    c.camera.center(p);
    c.selected={603};
    check(c.action(button(c,MineDrop))!=MineDrop && c.action(button(c,DeployHQ))!=DeployHQ,
          "no specialist buttons on a line tank");
    c.key('N',false,false);
    c.key('J',false,false);
    check(b.mines.empty() && c.staging,"non-specialists ignore both shortcuts");
    c.selected={601,603,602};
    c.key(VK_F1,false,false);
    check(c.panel==Panel::Help,"open controls");
    c.key('N',false,false);
    check(b.mines.empty(),"controls panel blocks orders");
    c.key(VK_ESCAPE,false,false);
    b.autoplay[0]=true;
    c.key('N',false,false);
    check(c.panel==Panel::None && b.mines.empty(),"observer cannot lay mines");
    b.autoplay[0]=false;
    c.key('N',false,false);
    check(!c.staging && b.mines.size()==2 && b.mines[0].source==601 && b.mines[1].source==602,
          "N places one mine per selected minelayer");
    action(c,MineDrop);
    check(b.mines.size()==2 && c.notice=="Reloading","reload prevents duplicate placement");
    for(int i=0;i<mineReload;++i) c.stepWorld();
    b.units.front().pos=p-Vec3{0,0,40};
    c.selected={601};
    action(c,MineDrop);
    check(b.mines.size()==3 && b.mines.back().source==601,"context button lays a mine after reload");
    action(c,Category+int(Tab::Units));
    for(auto role:{Role::Tank,Role::Medic,Role::Heavy,Role::Minelayer,Role::Crawler}) {
        const int id=Card+int(role);
        check(c.action(button(c,id))==id,"new production card hit target");
    }
}
void deploy(Client& c,bool keyboard) {
    start(c);
    auto& b=c.battle;
    const auto p=clearLane(b);
    b.units={make(Role::Crawler,601,b.bases[0]),make(Role::Tank,602,p)};
    c.selected={601};
    c.key('0',true,false);
    c.selected={601,602};
    c.key('7',true,false);
    const auto balance=b.credits[0];
    const auto sites=b.buildings.size();
    c.key('J',false,false);
    check(c.staging && b.find(601) && c.groups[0].size()==1 && c.groups[7].size()==2 &&
          b.buildings.size()==sites && b.credits[0]==balance,"blocked deployment preserves selection and groups");
    auto& crawler=b.units[0];
    for(float x=-300;x<300 && b.deployIssue(crawler.id);x+=30)
        for(float z=-300;z<300 && b.deployIssue(crawler.id);z+=30) {
            crawler.pos=onGround(b.arena,{x+1,0,z-2});
            b.updateSight();
        }
    check(!b.deployIssue(crawler.id),"remote site available");
    const auto site=snapBuild(Structure::HQ,crawler.pos);
    c.camera.center(crawler.pos);
    b.autoplay[0]=true;
    c.key('J',false,false);
    check(b.find(601) && c.action(button(c,DeployHQ))!=DeployHQ,"observer cannot deploy a crawler");
    b.autoplay[0]=false;
    if(keyboard) c.key('J',false,false);
    else action(c,DeployHQ);
    const auto* hq=b.building(c.selectedBuilding);
    check(!c.staging && !b.find(601) && b.buildings.size()==sites+1 && hq &&
          hq->type==Structure::HQ && hq->progress==1.f && hq->pos==site &&
          b.credits[0]==balance,"deploy selects a completed snapped HQ without double billing");
    check(c.selected==std::vector<int>{602} && c.groups[0].empty() &&
          c.groups[7]==c.selected,"deployment cleans up every group and retains escorts");
    c.selected.clear();
    c.key('7',false,false);
    check(c.selected==std::vector<int>{602},"surviving group member recalled");
    c.key('J',false,false);
    check(b.buildings.size()==sites+1,"cannot deploy twice");
}
void medics(Client& c) {
    start(c);
    auto& b=c.battle;
    const auto p=clearLane(b);
    b.units={make(Role::Medic,601,p),make(Role::Heavy,602,p-Vec3{0,0,24}),
             make(Role::Tank,603,p-Vec3{0,0,42})};
    b.units[1].hp-=96.f;
    b.units[2].hp-=120.f;
    b.updateSight();
    c.camera.center(b.units[1].pos);
    auto point=[&](int id){return c.camera.screen(centerOfUnit(*b.find(id)));};
    click(c,point(601));
    check(c.selected==std::vector<int>{601},"select medic from terrain");
    const auto patient=point(602);
    c.pointer(patient);
    check(c.support(c.aim(patient,false))==Client::Support::RepairUnit && !c.attackCursor(),
          "friendly wounded infantry receives support cursor priority");
    click(c,patient,1);
    check(!c.staging && b.find(601)->repairId==602 && !b.find(601)->triage,
          "right-click orders explicit pursuit");
    for(int i=0;i<6*tickRate;++i) c.stepWorld();
    check(b.find(602)->hp==b.find(602)->maxHp && b.find(601)->repairId<0 &&
          b.find(603)->hp==b.find(603)->maxHp-120.f,"medic reaches and heals infantry only");
    check(c.support(c.aim(point(603),false))==Client::Support::None,"medic ignores vehicle damage");
    click(c,point(603),1);
    check(b.find(601)->repairId<0 && !b.find(601)->path.empty(),"vehicle click issues movement");
}
void walls(Client& c) {
    start(c);
    auto& b=c.battle;
    const int cost=spec(Structure::Wall).cost;
    const int card=Card+int(Structure::Wall)-baseCards;
    const auto before=b.buildings.size();
    const int balance=b.credits[0];
    Vec3 anchor{};
    bool found=false;
    for(int z=-40;z<=40 && !found;z+=10) for(int x=-50;x<=20 && !found;x+=10) {
        anchor=b.bases[0]+Vec3{float(x),0,float(z)};
        found=true;
        for(int i=0;i<4;++i)
            if(b.canBuild(Structure::Wall,anchor+Vec3{buildCell*i,0,0})) found=false;
    }
    check(found,"four legal wall segments");
    c.camera.center(anchor+Vec3{15,0,0});
    auto point=[&](int i){return c.camera.screen(anchor+Vec3{buildCell*i,0,0});};
    action(c,Category+int(Tab::Defense));
    action(c,card);
    check(c.placing==Structure::Wall && c.wallAnchor<0,"start wall placement");
    click(c,point(0));
    const int initial=c.wallAnchor;
    check(initial>=0 && c.wallAt(anchor)==initial && !c.staging && c.placing==Structure::Wall &&
          b.buildings.size()==before+1 && b.credits[0]==balance-cost,"first click anchors the wall");
    click(c,point(0));
    check(c.wallAnchor==initial && b.credits[0]==balance-cost,"click existing anchor without charge");
    c.pointer(point(3));
    const auto plan=b.wallPlan(c.wallAnchor,c.buildPoint());
    check(!plan.issue && plan.count==3 && plan.cost==3*cost,"snapped mouse preview");
    b.credits[0]=cost;
    click(c,point(3));
    check(c.wallAnchor==initial && b.buildings.size()==before+1 && b.credits[0]==cost &&
          c.placing==Structure::Wall,"rejected segment chain is atomic");
    b.credits[0]=balance-cost;
    click(c,point(3));
    check(c.wallAnchor==b.buildings.back().id && c.wallAnchor!=initial &&
          b.buildings.size()==before+4 && b.credits[0]==balance-4*cost,"extend from anchor by mouse");
    for(int i=0;i<4;++i)
        check(c.wallAt(anchor+Vec3{buildCell*i,0,0})>=0,"contiguous segments");
    click(c,point(1),1);
    check(!c.buildingMode() && b.credits[0]==balance-4*cost,"right-click cancels without another order");
    action(c,card);
    check(c.wallAnchor<0,"fresh tool drops old anchor");
    click(c,point(0));
    check(c.wallAnchor==initial && b.credits[0]==balance-4*cost,"resume at an unfinished segment");
    c.key(VK_ESCAPE,false,false);
    check(c.panel==Panel::None && !c.buildingMode() && b.buildings.size()==before+4,
          "Escape cancels wall placement without pausing");
}
}
int main() {
    Client c;
    c.audio.mute(true);
    for(Vec2 size:{Vec2{960,540},Vec2{1920,1080},Vec2{3440,1440}}) {
        c.camera.resize(size.x,size.y);
        mines(c);
        deploy(c,true);
        deploy(c,false);
        medics(c);
        walls(c);
    }
    std::puts("Mines, crawler deployment, control groups, medic pursuit and wall input passed at three sizes.");
}
