#include <windows.h>
#include "layout_ui.hpp"
#include <iostream>
#include <fstream>

using namespace tc;
namespace {
void require(bool ok,const char* message) {
    if(!ok) {std::cerr << "Failed: " << message << '\n'; std::exit(1);}
}
void click(Client& c,Vec2 point,int button=0,bool shift=false) {
    c.pointer(point);
    c.press(button,shift);
    c.release(button,shift);
}
Vec2 buttonCenter(Client& c,int id) {
    LayoutUI layout(c);
    auto r=layout.px(layout.box(id));
    return {r.x+r.w/2,r.y+r.h/2};
}
void checkControls(Client& c,Arena map) {
    c.reset(map);
    require(c.staging && c.selected.size()==6,"starting squad");
    auto& units=c.battle.units;
    c.camera.span=150;
    const auto at=[&](int i) {
        const auto& u=units[i];
        return c.camera.screen(centerOfUnit(u));
    };
    click(c,at(0));
    require(c.selected.size()==1 && c.selected[0]==units[0].id,"select by mouse");
    click(c,at(1),0,true);
    require(c.selected.size()==2,"extend selection");
    c.key('3',true,false);
    click(c,buttonCenter(c,All));
    require(c.selected.size()==6,"select all button");
    c.key('3',false,false);
    require(c.selected.size()==2,"recall group");
    auto p=c.mini(c.battle.relays[1].pos);
    click(c,p,1,true);
    require(c.playing() && units[0].attackMove && !units[0].path.empty(),"minimap attack-move");
    click(c,buttonCenter(c,Stop));
    require(units[0].path.empty(),"stop");
    click(c,buttonCenter(c,DrillGo+1));
    Vec2 mid=c.camera.origin();
    require(length(c.camera.screen(c.battle.relays[1].pos)-mid)<.05f,"jump on uneven terrain");
    c.key('E',false,false);
    require(length(c.camera.screen(c.battle.relays[1].pos)-mid)<.05f,"rotate about terrain");
    c.camera.zoom(mid,3,map);
    require(length(c.camera.screen(c.battle.relays[1].pos)-mid)<.05f,"zoom to cursor");
    c.camera.center(units[7].pos);
    click(c,at(7),1);
    require(units[0].focus==units[7].id,"focus a rival");
    click(c,buttonCenter(c,Category+2));
    click(c,buttonCenter(c,Card+1));
    require(c.battle.queue[0].size()==1 && c.battle.queue[0][0]==Role::Flanker,"foundry card");
    c.key(VK_SPACE,false,false);
    c.key(VK_F1,false,false);
    click(c,mid);
    require(c.panel==Panel::Pause,"opening help preserves a pause");
    c.key(VK_F2,false,false);
    c.key(VK_ESCAPE,false,false);
    require(c.panel==Panel::Pause,"cancel map change");
    c.key(VK_SPACE,false,false);
    c.key(VK_TAB,false,false);
    c.key('T',false,false);
    require(!c.attackMode && c.battle.autoplay[0] && units[0].focus<0,"autopilot owns orders");
    c.key(VK_TAB,false,false);
    require(!c.battle.autoplay[0] && c.selected.size()==6,"return to manual");
    c.key(VK_F2,false,false);
    click(c,buttonCenter(c,Change+(int(map)+1)%arenaCount));
    require(c.battle.arena!=map && c.battle.ticks==0 && c.staging,"switch arena");
}
void blueprintTest(Client& c) {
    namespace fs=std::filesystem;
    const auto path=fs::current_path()/("blueprints-test-"+std::to_string(GetCurrentProcessId())+".txt");
    c.reset(Arena::Pier);
    c.profile.read(path);
    click(c,buttonCenter(c,Languages));
    click(c,buttonCenter(c,LanguageChoice+int(Language::Ukrainian)));
    click(c,buttonCenter(c,Workshop));
    require(c.panel==Panel::Workshop,"open workshop");
    for(int k:{3,5,7,9,11}) click(c,buttonCenter(c,Part+k));
    click(c,buttonCenter(c,Name));
    for(auto ch:std::wstring(L"Буревій 7")) c.character(ch);
    click(c,buttonCenter(c,Save));
    require(c.tab==Tab::Designs && c.profile.plans.size()==1,"save through workshop UI");
    const Plan expected{"Буревій 7",{3,1,1,1,1}};
    Profile restored;
    restored.read(path);
    require(restored.plans.size()==1 && restored.plans[0]==expected &&
        restored.language==Language::Ukrainian,"UTF-8 persistence and language");
    c.profile=restored;
    LayoutUI ui(c);
    auto card=ui.px(ui.planBox(0));
    click(c,{card.x+12,card.y+12});
    require(c.busyBuilding() && c.busyBuilding()->queue.front().design==expected.design,"produce custom blueprint");
    click(c,buttonCenter(c,Edit));
    click(c,buttonCenter(c,Part+0));
    click(c,buttonCenter(c,Name));
    c.character(L'A');
    click(c,buttonCenter(c,Save));
    require(c.profile.plans[0].design.drive==0 && c.busyBuilding()->queue.front().design==expected.design,
        "editing keeps production snapshot");
    require(c.profile.plans[0].name=="A" && c.busyBuilding()->queue.front().planName==expected.name,
        "renaming keeps production label");
    click(c,buttonCenter(c,Edit));
    click(c,buttonCenter(c,CopyPlan));
    require(c.profile.plans.size()==2,"save as new");
    click(c,buttonCenter(c,Edit+1));
    click(c,buttonCenter(c,DeletePlan));
    require(c.profile.plans.size()==2,"delete confirmation");
    click(c,buttonCenter(c,DeletePlan));
    require(c.profile.plans.size()==1,"confirmed delete");
    for(int i=0;i<tickRate*22;++i)c.tick();
    bool deployed=false;
    for(auto& u:c.battle.units) if(u.role==Role::Custom && u.design==expected.design && u.planName==expected.name) deployed=true;
    require(deployed,"factory deployed the original blueprint");
    std::ofstream(path,std::ios::app)<<"8 1 1 1 1 \"bad drive\"\n0 0 0 7 0 \"bad weapon\"\n";
    restored.read(path);
    require(restored.plans.size()==1,"invalid parts ignored");
    fs::remove(path);
}
void navalOrders(Client& c,Arena arena) {
    c.reset(arena);
    c.battle.autoplay.fill(false);
    click(c,buttonCenter(c,Card+int(Structure::Shipyard)));
    require(!c.berths.empty() && c.placing==Structure::Shipyard,"shipyard from sidebar");
    int yard=-1;
    for(Vec3 site:c.berths) {
        auto pos=c.camera.screen(site);
        if(c.action(pos)!=None || pos.x<=0 || pos.y<=0 || pos.y>=c.camera.height) continue;
        click(c,pos);
        require(!c.buildingMode(),"shore click confirmed");
        yard=c.battle.buildings.back().id;
        break;
    }
    require(yard>=0 && c.battle.building(yard)->type==Structure::Shipyard,"visible opening berth");
    for(int i=0;i<tickRate*11;++i) c.tick();
    click(c,buttonCenter(c,Category+int(Tab::Units)));
    click(c,buttonCenter(c,Card+int(Role::Gunboat)));
    for(int i=0;i<tickRate*10;++i) c.tick();
    const auto& boat=c.battle.units.back();
    require(boat.role==Role::Gunboat,"gunboat production card");
    c.camera.center(boat.pos);
    click(c,c.camera.screen(centerOfUnit(boat)));
    require(c.selected.size()==1 && c.selected.front()==boat.id,"select boat");
    c.key('B',false,false);
    click(c,c.mini({0,0,50}),1);
    require(c.notice=="Water route only" && boat.path.empty(),"minimap rejects landing a ship");
    const auto side=titan::coasts[int(arena)].side;
    click(c,c.mini({side*109,0,-38}),1);
    require(!boat.path.empty(),"minimap sea move");
}
void buildingTest(Client& c) {
    c.reset(Arena::Pier);
    c.camera.span=192;
    click(c,buttonCenter(c,Card+3));
    require(c.placing==Structure::Barracks,"barracks placement");
    click(c,c.camera.origin(),1);
    require(!c.buildingMode(),"cancel placement");
    click(c,buttonCenter(c,Card+3));
    Vec2 target{};
    for(int z=45;z<109;z+=2) for(int x=-45;x<45;x+=2) {
        Vec3 p{float(x),0,float(z)};
        if(c.battle.canBuild(Structure::Barracks,p)) continue;
        auto at=c.camera.screen(p);
        if(c.action(at)==None && at.x>0 && at.y>75 && at.y<c.camera.height-125*c.scale()) target=at;
    }
    require(target.x!=0,"a reachable build site");
    click(c,target);
    require(!c.staging && !c.buildingMode() && c.battle.buildings.back().type==Structure::Barracks,"build by click");
    for(int i=0;i<tickRate*8;++i)c.tick();
    click(c,buttonCenter(c,Category+2));
    int credits=c.battle.credits[0];
    click(c,buttonCenter(c,Card+4));
    require(c.busyBuilding() && c.busyBuilding()->queue.front().role==Role::Rifleman,"order infantry");
    click(c,buttonCenter(c,Queue),1);
    require(c.battle.credits[0]==credits && !c.busyBuilding(),"cancel order refund");
}
}
int main() {
    Client c;
    c.audio.mute(true);
    for(Vec2 size : {Vec2{1600,900},{960,540},{2560,1080}}) {
        c.camera.width=size.x;
        c.camera.height=size.y;
        for(int i=0;i<arenaCount;++i) {
            checkControls(c,Arena(i));
            navalOrders(c,Arena(i));
        }
    }
    buildingTest(c);
    blueprintTest(c);
    std::cout << "Input checks passed on six arenas at three sizes.\n";
}
