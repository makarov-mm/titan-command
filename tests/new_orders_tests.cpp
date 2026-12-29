#include "keys.hpp"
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
void supportSelection(Client& c) {
    start(c);
    auto& b=c.battle;
    const auto p=clearLane(b);
    c.camera.center(p);
    const auto at=[&](float x){return p+c.camera.right()*x;};
    b.units={make(Role::RepairTruck,601,at(-40)),make(Role::Harvester,602,at(-25)),
             make(Role::Harvester,603,at(-10)),make(Role::Tank,604,at(5)),
             make(Role::BunkerTruck,605,at(20)),make(Role::Crawler,606,at(35)),
             make(Role::Carrier,607,at(50))};
    b.updateSight();
    auto box=[&](float from,float to,bool shift=false) {
        const auto center=c.camera.origin();
        c.pointer(center+Vec2{from,-25}*c.camera.ppm());
        c.press(0,shift);
        c.pointer(center+Vec2{to,21}*c.camera.ppm());
        c.release(0,shift);
    };
    const std::vector<int> squad{601,604,605,606};
    box(-50,60);
    check(c.selected==squad,"mixed rectangle keeps repair and deployable trucks with tanks");
    c.key('3',true,false);
    box(-30,-5);
    check(c.selected==std::vector<int>{602,603},"a harvester-only rectangle still selects the convoy");
    c.key('3',false,false);
    check(c.selected==squad,"control group retains support vehicles");
    box(-30,-5,true);
    check(c.selected==squad,"Shift does not add harvesters to a squad");
    box(0,10);
    box(-50,-5,true);
    check(c.selected==std::vector<int>{604,601},"Shift box adds repair truck beside harvesters");
    box(0,10);
    c.pointer(c.camera.screen(centerOfUnit(b.units.front())));
    c.press(0,true);
    c.release(0,true);
    check(c.selected==std::vector<int>{604,601},"Shift-click adds the repair truck");
    c.key('G',false,false);
    check(c.selected==squad,"G keeps all commandable support vehicles");
    c.selected.clear();
    c.key('A',true,false);
    check(c.selected==squad,"Ctrl+A uses the same squad filter");
}
void deployByClick(Client& c,int buttonId) {
    start(c);
    auto& b=c.battle;
    const auto p=clearLane(b);
    b.units={make(Role::BunkerTruck,601,p)};
    b.updateSight();
    c.camera.center(p);
    const auto point=c.camera.screen(centerOfUnit(b.units.front()));
    check(c.bunkerTarget(point)<0,"unselected truck has no deployment cursor");
    click(c,point);
    check(c.selected==std::vector<int>{601} && c.bunkerTarget(point)==601,"first click only selects the truck");
    b.units.push_back(make(Role::BunkerTruck,602,p+c.camera.right()*20));
    c.press(0,false,true);
    c.release(0,false);
    check(c.selected==std::vector<int>{601,602} && c.bunkerTarget(point)<0,
          "Ctrl-double-click selects matching trucks and a group never deploys on itself");
    b.units.pop_back();
    click(c,point);
    c.hud.vertices=&c.frame.overlay;
    c.frame.overlay.clear();
    c.drawHud();
    check(c.bunkering,"hovering the selected truck displays the deployment cursor");
    c.press(0,false);
    c.pointer(point+Vec2{24,24});
    c.release(0,false);
    check(b.find(601) && c.selected==std::vector<int>{601},"dragging from the truck does not deploy");
    c.pointer(point);
    c.press(0,true);
    c.release(0,true);
    check(c.selected.empty() && b.find(601),"Shift-click toggles the truck without deploying");
    click(c,point);
    c.key('3',true,false);
    b.units.front().onPad=true;
    click(c,point,buttonId);
    check(c.notice=="Invalid order" && c.selected==std::vector<int>{601} && b.find(601),
          "blocked self-deployment reports a reason and keeps the truck selected");
    b.units.front().onPad=false;
    click(c,point,buttonId);
    const auto* bunker=b.building(c.selectedBuilding);
    check(bunker && bunker->type==Structure::FieldBunker && !b.find(601) && c.groups[3].empty() &&
          c.selected.empty(),"self-click deploys one permanent bunker and clears saved truck references");
}
void garrisonOrders(Client& c) {
    start(c);
    auto& b=c.battle;
    const auto& lots=titan::coverFor(b.arena);
    int i=0;
    while(i<citySiteCount && (!b.seats(cityTargetBase+i) || std::abs(lots[i].center.z)>350 ||
          std::abs(lots[i].center.x)>310)) ++i;
    check(i<citySiteCount,"central civilian lot");
    const auto& box=lots[i];
    const auto door=onGround(b.arena,box.center+Vec3{box.half.x+6,0,0});
    b.units={make(Role::Engineer,601,door)};
    b.updateSight();
    c.camera.center(door);
    c.selected={601};
    const auto roof=c.camera.screen(box.center);
    c.pointer(roof);
    check(!c.attackCursor() && c.entryTarget(c.aim(roof,false))==cityTargetBase+i,"infantry entry cursor");
    click(c,roof,1);
    c.tick();
    check(c.selected.empty() && b.occupants(cityTargetBase+i)==1,"right-click garrisons a civilian house");
    click(c,roof);
    check(c.selectedBuilding==cityTargetBase+i,"select occupied house");
    action(c,Disembark);
    check(c.selected==std::vector<int>{601} && b.find(601),"evacuate button selects the survivors");
    click(c,roof,1);
    c.tick();
    click(c,roof);
    const auto dest=clearLane(b);
    c.camera.center(dest);
    click(c,c.camera.screen(dest),1);
    check(b.garrisons.empty() && b.find(601) && !b.find(601)->path.empty(),"right-click orders an exit and move");
    start(c);
    const auto p=clearLane(b);
    b.units={make(Role::BunkerTruck,603,p)};
    b.updateSight();
    c.camera.center(p);
    c.selected={603};
    c.key('J',false,false);
    const auto* bunker=b.building(c.selectedBuilding);
    check(bunker && bunker->type==Structure::FieldBunker && b.units.empty(),"J deploys a one-way bunker");
    b.units={make(Role::GunnerBot,604,p+Vec3{0,0,-10})};
    c.selected={604};
    c.selectedBuilding=-1;
    const auto screen=c.camera.screen(p+Vec3{0,3,0});
    click(c,screen,1);
    c.tick();
    check(b.occupants(bunker->id)==1,"robot infantry boards bunker");
    click(c,screen);
    c.key('U',false,false);
    check(c.selected==std::vector<int>{604} && b.garrisons.empty(),"U evacuates a selected bunker");
}
void fastForward(Client& c) {
    start(c);
    c.staging=false;
    for(int speed:{1,2,4}) {
        check(c.gameSpeed==speed,"unexpected speed step");
        const int before=c.battle.ticks;
        c.advanceFrame(.05f);
        check(c.battle.ticks==before+3*speed,"fast forward skipped simulation steps");
        action(c,Pause);
        c.advanceFrame(.05f);
        check(c.battle.ticks==before+3*speed,"local pause did not stop fast forward");
        action(c,Resume);
        action(c,FastForward);
    }
    check(c.gameSpeed==1,"speed did not cycle back");
    action(c,FastForward);
    start(c);
    check(c.gameSpeed==1,"new match retained fast forward");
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
    for(auto tab:{Tab::Vehicles,Tab::Infantry,Tab::Air,Tab::Naval}) {
        action(c,Category+int(tab));
        for(int i=0;i<cardCount(tab);++i)
            check(c.action(button(c,Card+i))==Card+i,"new production card hit target");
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
    b.units={make(Role::Medic,601,p),make(Role::Rocketeer,602,p-Vec3{0,0,24}),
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
    b.units={make(Role::Medic,601,p),make(Role::FlameBot,602,p-Vec3{0,0,24}),
             make(Role::Engineer,603,p-Vec3{0,0,42})};
    b.units[1].hp-=80.f;
    check(c.support(c.aim(point(602),false))==Client::Support::None,"medic ignores a damaged robot");
    action(c,RepairTool);
    click(c,point(602));
    check(!c.tool && b.find(603)->repairId==602 && b.find(601)->repairId<0,
          "repair wrench dispatches an engineer to robot infantry");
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
        fastForward(c);
        mines(c);
        supportSelection(c);
        deployByClick(c,0);
        deployByClick(c,1);
        garrisonOrders(c);
        deploy(c,true);
        deploy(c,false);
        medics(c);
        walls(c);
    }
    std::puts("Mines, crawler deployment, control groups, medic pursuit and wall input passed at three sizes.");
}
