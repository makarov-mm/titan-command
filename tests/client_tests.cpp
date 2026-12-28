#include "keys.hpp"
#include "layout_ui.hpp"
#include "developed.hpp"
#include <iostream>
#include <fstream>

using namespace tc;
namespace {
void require(bool ok,const char* message) {
    if(!ok) {std::cerr << "Failed: " << message << '\n'; std::exit(1);}
}
void click(Client& c,Vec2 point,int button=0,bool shift=false,bool ctrl=false) {
    c.pointer(point);
    c.press(button,shift,ctrl);
    c.release(button,shift);
}
Vec2 buttonCenter(Client& c,int id) {
    LayoutUI layout(c);
    auto r=layout.px(layout.box(id));
    return {r.x+r.w/2,r.y+r.h/2};
}
Vec3 distantOre(const Battle& b) {
    return std::max_element(b.fields.begin(),b.fields.end(),[&](const auto& a,const auto& z) {
        return lengthSq(a.pos-b.bases[0])<lengthSq(z.pos-b.bases[0]);
    })->pos;
}
void scout(Client& c,Vec3 p) {
    // The camera is not a sensor. A forward friendly unit must cover the target.
    auto& units=c.battle.units;
    auto it=std::find_if(units.rbegin(),units.rend(),[](const auto& u) {
        return !u.team && u.role!=Role::Harvester;
    });
    require(it!=units.rend(),"a scout is available");
    it->pos=onGround(c.battle.arena,p+Vec3{43,0,0});
    c.battle.updateSight();
}
void yard(Client& c,Arena map=Arena::Pier) {
    c.reset(map);
    BattleFixture::develop(c.battle);
    c.selectAll();
}
void specialistControls(Client& c) {
    c.reset(Arena::Pier);
    c.staging=false;
    auto& b=c.battle;
    b.autoplay={};
    const auto p=b.units.front().pos;
    b.units.resize(4);
    auto& apc=b.units[0];
    const int truck=apc.id,tank=b.units[1].id,soldier=b.units[2].id;
    apc.role=Role::APC;
    apc.design=spec(Role::APC).design;
    apc.range=0;
    b.units[1].role=Role::Bastion;
    b.units[2].role=Role::Rifleman;
    for(float a=0;a<6.28f;a+=.1f) {
        const auto q=p+Vec3{std::sin(a)*7,0,std::cos(a)*7};
        if(b.traversable(p,q)) { b.units[2].pos=q;break; }
    }
    b.units[3].role=Role::Carrier;
    b.units[3].pos=p+Vec3{27,32,8};
    c.camera.center(p);
    c.selectAll();
    require(c.selected.size()==3,"automatic carrier excluded from army selection");
    b.units.resize(3);
    c.selected={soldier};
    click(c,c.camera.screen(centerOfUnit(apc)),1);
    require(b.find(soldier)->boarding==truck,"RMB sends infantry to transport");
    for(int i=0;i<60 && b.find(soldier);++i)c.stepWorld();
    require(!b.find(soldier) && passengerCount(*b.find(truck))==1,"passenger leaves world");
    c.selected={truck};
    require(c.action(buttonCenter(c,Disembark))==Disembark,"contextual unload button");
    c.key('U',false,false);
    require(b.find(soldier) && !passengerCount(*b.find(truck)),"unload shortcut");
    c.selected={tank};
    click(c,buttonCenter(c,SiegeMode));
    require(b.find(tank)->deploying,"contextual deploy action");
    c.key('R',false,false);
    require(!b.find(tank)->deploying,"pack shortcut");
    b.units[0].role=Role::Submarine;
    b.units[0].team=1;
    b.updateSight();
    const auto contact=c.camera.screen(centerOfUnit(b.units.front()));
    require(c.hit(contact,-1)!=truck,"submarine hidden from mouse");
    b.units[0].revealedUntil=b.ticks+150;
    require(c.hit(contact,-1)==truck,"submarine target after firing");
}
void groundHistory(Client& c) {
    yard(c);
    c.battle.autoplay.fill(false);
    for(int tick=0;tick<4*tickRate;++tick) c.stepWorld();
    const auto marked=[&](int drive) {
        return std::any_of(c.trails.begin(),c.trails.end(),[&](const auto& m){return m.drive==drive;});
    };
    require(marked(0),"moving harvesters leave tire tracks");
    auto& b=c.battle;
    auto& foot=b.units[2];
    foot.role=Role::Rifleman;
    foot.design=spec(foot.role).design;
    foot.kit=spec(foot.role).kit;
    b.move({b.units[0].id,b.units[1].id,foot.id},b.relays[2].pos);
    for(int tick=0;tick<3*tickRate;++tick) c.stepWorld();
    require(marked(1) && marked(2) && marked(3),"tracks, walkers and infantry have distinct prints");
    for(const auto& mark:c.trails) {
        const auto ground=surfaceAt(b.arena,mark.mid);
        require(ground!=Surface::Water && mark.strength==
                (ground==Surface::Mud?1.f:ground==Surface::Soil?.71f:.37f),"wrong ground imprint");
        require(lengthSq(mark.delta)<49.f && lengthSq(mark.delta)>0,"invalid mark packing");
    }
    c.battle.units.clear();
    for(int tick=0;tick<10*tickRate;++tick) c.stepWorld();
    require(c.trails.empty() && c.trailOrigins.empty(),"tread history expires");
    c.reset(Arena::Polar);
    require(c.trails.empty(),"clear old sector tracks");
}
void groupOrders(Client& c,Arena map) {
    yard(c,map);
    auto& units=c.battle.units;
    const auto& truck=*std::find_if(units.begin(),units.end(),[](const auto& u) {
        return !u.team && u.role==Role::Harvester;
    });
    c.camera.center(c.battle.bases[0]+Vec3{0,0,-18});
    const Vec2 mid=c.camera.origin();
    auto box=[&](bool shift) {
        c.pointer({.2f*mid.x,.33f*mid.y});
        c.press(0,shift);
        c.pointer({1.8f*mid.x,1.66f*mid.y});
        c.release(0,shift);
    };
    auto army=[&]() {
        return c.selected.size()==6 && std::find(c.selected.begin(),c.selected.end(),truck.id)==c.selected.end();
    };
    const Vec2 atTruck=c.camera.screen(centerOfUnit(truck));
    require(c.hit(atTruck,0)==truck.id && atTruck.y>.33f*mid.y && atTruck.y<1.66f*mid.y &&
            atTruck.x>.2f*mid.x && atTruck.x<1.8f*mid.x,"truck inside selection box");
    box(false);
    require(army(),"box selection protects the mining route");
    c.key('2',true,false);
    click(c,atTruck,0,true);
    require(army(),"shift click cannot add a truck to a group");
    click(c,atTruck);
    require(c.selected.size()==1 && c.selected.front()==truck.id,"direct selection of truck");
    const auto prior=units[5].pos;
    scout(c,c.battle.bases[1]);
    c.pointer(c.mini(c.battle.bases[1]));
    require(!c.attackCursor(),"a truck has no attack cursor");
    click(c,c.cursor,1);
    require(c.staging && c.markerAge>=2 && c.notice=="Invalid order","unarmed order keeps clock paused");
    units[5].pos=prior;
    c.battle.updateSight();
    box(true);
    require(army(),"adding a rectangle to a truck keeps combat units only");
    click(c,atTruck);
    c.key('2',false,true);
    require(army(),"group recall keeps harvesters separate");
    c.key('A',true,false);
    require(army(),"select all excludes the truck");
    const auto& enemy=units[7];
    c.camera.center(enemy.pos);
    c.pointer(c.camera.screen(centerOfUnit(enemy)));
    require(c.hit(c.cursor,-1)<0 && !c.attackCursor(),"unscouted enemy cannot be targeted");
    scout(c,enemy.pos);
    require(c.attackCursor(),"armed group points at a spotted enemy");
    c.placing=Structure::Turret;
    require(!c.attackCursor(),"placing a turret suppresses attack");
    c.placing=Structure::Count;
    c.panel=Panel::Pause;
    require(!c.attackCursor(),"no attack cursor while paused");
    c.panel=Panel::None;
    // The opening squad overlaps the spotted HQ icon at radar scale.
    require(c.aim(c.mini(enemy.pos),true).enemy!=enemy.id,"an offline radar cannot reveal a unit");
    units[7].pos=onGround(map,distantOre(c.battle)+Vec3{13,0,0});
    c.pointer(c.mini(enemy.pos));
    require(!c.attackCursor(),"no attack cursor over an isolated hidden unit");
    units[5].pos=prior;
    c.battle.updateSight();
    c.battle.radar[0]=true;
    require(!c.attackCursor(),"radar cannot target a hidden unit");
    scout(c,enemy.pos);
    for(int turn=0;turn<4;++turn) {
        c.camera.turn=turn;
        c.pointer(c.mini(enemy.pos));
        require(c.attackCursor(),"visible hostile on rotated minimap");
        click(c,c.cursor,1);
        require(units[0].focus==enemy.id,"attack cursor and order agree on target");
        c.pointer(c.mini(c.battle.bases[0]));
        require(!c.attackCursor(),"friendly headquarters has no attack cursor");
        const auto bounds=c.minimap();
        const Vec2 corner{bounds.x+1,bounds.y+1};
        require(c.action(corner)==Block && !c.onMap(corner),"radar corners do not issue commands");
        click(c,corner,1);
        require(units[0].focus==enemy.id,"empty corner keeps orders intact");
    }
    require(truck.focus<0 && truck.gathering,"truck stays on its route");
}
void checkControls(Client& c,Arena map) {
    yard(c,map);
    require(c.staging && c.selected.size()==6,"combined arms selection");
    auto& units=c.battle.units;
    const auto at=[&](int i) {
        const auto& u=units[i];
        return c.camera.screen(centerOfUnit(u));
    };
    click(c,at(0));
    require(c.selected.size()==1 && c.selected[0]==units[0].id,"select by mouse");
    click(c,at(1),0,true);
    require(c.selected.size()==2,"extend selection");
    c.key('3',true,false);
    c.key('G',false,false);
    require(c.selected.size()==6,"select all hotkey");
    c.key('3',false,false);
    require(c.selected.size()==2,"recall group");
    const auto home=c.camera.focus;
    const auto fixed=c.camera.span();
    for(int key:{int('O'),VK_HOME,VK_TAB,VK_TAB}) {
        c.key(key,false,false);
        require(c.camera.span()==fixed && length(c.camera.focus-home)<.01f,"no alternate camera");
    }
    for(int i=0;i<drillCount;++i) {
        click(c,buttonCenter(c,DrillGo+i));
        require(length(c.camera.screen(c.battle.relays[i].pos)-c.camera.origin())<.05f,"jump to drill");
    }
    c.key('H',false,false);
    auto p=c.mini(c.battle.relays[1].pos);
    click(c,p,1,true);
    require(c.playing() && units[0].attackMove && !units[0].path.empty(),"minimap attack-move");
    const Vec3 farField=distantOre(c.battle);
    click(c,c.mini(farField),1);
    require(!units[0].path.empty() && length(units[0].path.back()-farField)<35,
            "minimap sends a squad to the far side of the battlefield");
    c.key('B',false,false);
    require(units[0].path.empty(),"stop");
    click(c,buttonCenter(c,DrillGo+1));
    Vec2 mid=c.camera.origin();
    require(length(c.camera.screen(c.battle.relays[1].pos)-mid)<.05f,"jump on uneven terrain");
    c.key('E',false,false);
    require(length(c.camera.screen(c.battle.relays[1].pos)-mid)<.05f,"rotate about terrain");
    require(c.camera.span()==fixed,"rotation keeps camera height");
    const Vec2 off=mid+Vec2{.22f*mid.x,.21f*mid.y};
    const auto anchor=c.camera.pick(off,map);
    const Vec2 dragged=off+Vec2{47,-33};
    c.pointer(off);
    c.press(2,false);
    c.pointer(dragged);
    c.release(2,false);
    require(length(c.camera.screen(anchor)-dragged)<.03f,"middle drag keeps terrain under the pointer");
    require(c.camera.span()==fixed,"drag keeps camera height");
    scout(c,units[7].pos);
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
    require(c.panel==Panel::Maps && c.battle.arena==map,"previewing another arena preserves match");
    click(c,buttonCenter(c,StartMatch));
    require(c.battle.arena!=map && c.battle.ticks==0 && c.staging,"switch arena");
}
void harvesterRectangles(Client& c) {
    c.reset(Arena::Pier);
    c.staging=false;
    c.battle.autoplay={};
    auto& units=c.battle.units;
    units.clear();
    const auto middle=c.battle.bases[0]-Vec3{0,0,45};
    c.camera.center(middle);
    auto add=[&](Role role,int id,float offset) -> Unit& {
        auto& u=units.emplace_back();
        u.id=id;
        u.role=role;
        u.pos=middle+c.camera.right()*offset;
        u.design=spec(role).design;
        u.range=spec(role).range;
        u.hp=u.maxHp=spec(role).hp;
        return u;
    };
    for(int drive=0;drive<4;++drive)
        add(Role::Harvester,301+drive,-60.f+15.f*drive).design={drive,drive%2,0,0,0,true};
    add(Role::Carrier,305,-37).pos.y=24;
    add(Role::Tank,306,-21).team=1;
    add(Role::Medic,307,5);
    add(Role::Engineer,308,20);
    add(Role::Tank,309,40);
    add(Role::Rifleman,310,55);
    c.battle.updateSight();
    auto box=[&](float from,float to,bool shift=false) {
        const auto center=c.camera.origin();
        c.pointer(center+Vec2{from,-38}*c.camera.ppm());
        c.press(0,shift);
        c.pointer(center+Vec2{to,21}*c.camera.ppm());
        c.release(0,shift);
    };
    const std::vector<int> trucks{301,302,303,304},support{307,308},fighters{309,310};
    box(-68,-52);
    require(c.selected==std::vector<int>{301},"rectangle around a single harvester");
    box(-52,-8,true);
    box(-68,-8,true);
    require(c.selected==trucks,"Shift extends industrial selection without duplicates");
    box(-8,-68);
    require(c.selected==trucks,"all harvester drives selected despite enemy tank and friendly Carrier");
    c.key('8',true,false);
    box(-68,64);
    require(c.selected==fighters,"combat takes priority in a mixed rectangle");
    box(-68,-8,true);
    c.key('8',false,true);
    require(c.selected==fighters,"Shift rectangle and group recall cannot add trucks to combat");
    box(0,27,true);
    require(c.selected==std::vector<int>{309,310,307,308},"Shift adds an intentional support escort");
    box(0,27);
    require(c.selected==support,"support-only selection is preserved");
    box(-68,27);
    require(c.selected==support,"support units do not divert harvesters");
    c.key('8',false,false);
    require(c.selected==trucks,"recall harvesters saved from a rectangle");
    box(33,64,true);
    require(c.selected==fighters,"adding fighters removes previously selected harvesters");
    units.resize(6);
    c.key('G',false,false);
    require(c.selected==trucks,"army shortcut falls back to the remaining harvesters");
    c.selected.clear();
    c.key('A',true,false);
    require(c.selected==trucks,"Ctrl+A uses the same industrial fallback");
}
void typeAndGroupSelection(Client& c) {
    yard(c);
    c.staging=false;
    auto& b=c.battle;
    b.autoplay.fill(false);
    const auto truck=b.units[6];
    auto second=truck;
    second.id=200;
    second.design={3,1,0,0,0,true};
    second.pos+=Vec3{0,0,-38};
    b.units.push_back(second);
    auto remote=truck;
    remote.pos=b.bases[1];
    remote.id=201;
    b.units.push_back(remote);
    c.camera.center(truck.pos);
    const auto pos=c.camera.screen(centerOfUnit(truck));
    click(c,pos);
    click(c,pos);
    require(c.selected==std::vector<int>{truck.id,second.id},"double-click gathers only visible harvesters of any design");
    require(c.composition().size()==1 && c.composition().front().count==2,"collector portrait count");
    c.key('0',true,false);
    c.key('G',false,false);
    c.key('2',true,false);
    require(c.action(buttonCenter(c,Group))==Group,"clickable group zero");
    click(c,buttonCenter(c,Group));
    require(c.selected==std::vector<int>{truck.id,second.id},"recall industrial group by mouse");
    c.key('2',false,false);
    const auto roster=c.composition();
    require(roster.size()>1,"army has multiple portraits");
    const LayoutUI layout(c);
    auto r=layout.px(layout.selectionBox(0,int(roster.size())));
    const auto kind=roster.front().kind;
    click(c,{r.x+r.w/2,r.y+r.h/2});
    const auto subset=c.composition();
    require(subset.size()==1 && subset.front().kind==kind,"portrait isolates one selected type");
    b.units.pop_back();
    b.units.pop_back();
    c.tick();
    require(c.groups[0].size()==1 && c.groups[0][0]==truck.id,"saved group drops casualties");
    c.selected.clear();
    c.key('0',true,false);
    c.key('2',true,false);
    require(c.action({c.camera.origin().x,c.camera.height-50*c.scale()})==None,
            "no command panel blocks empty battlefield");
}
void matchSetup(Client& c) {
    c.reset(Arena::Pier);
    require(std::abs(c.camera.height/c.camera.ppm()-208.f)<.001f,"fixed camera height");
    auto choose=[&](int a) {
        const auto center=buttonCenter(c,a);
        require(c.action(center)==a,"setup hit areas");
        click(c,center);
    };
    choose(SetupGame);
    choose(Fewer);
    require(c.setup.players==2,"minimum of two players");
    choose(TeamChoice+2);
    choose(StartMatch);
    require(c.panel==Panel::Maps && !c.setup.valid(),"require an opponent");
    choose(Preset+2);
    require(c.setup.players==4 && c.setup.alliance[0]!=c.setup.alliance[1] &&
        c.setup.alliance[1]==c.setup.alliance[2] && c.setup.alliance[1]==c.setup.alliance[3],"one against three");
    choose(Preset+3);
    for(int i=0;i<4;i++) require(c.setup.alliance[i]==i,"free for all");
    choose(Preset+4);
    choose(More);
    require(c.setup.players==8 && c.setup.alliance[3]!=c.setup.alliance[4],"four against four");
    for(int i=0;i<maxPlayers;++i) {
        choose(Swatch+i*maxPlayers+maxPlayers-1-i);
        require(c.setup.colors[i]==maxPlayers-1-i && c.setup.valid(),"unique color swap");
    }
    choose(Fewer);
    require(c.setup.players==7,"seven participants");
    choose(Preset+1);
    choose(TeamChoice+3);
    choose(TeamChoice+4);
    require(c.setup.alliance[0]!=c.setup.alliance[1] && c.setup.alliance[0]==c.setup.alliance[2],
        "custom non-adjacent allies");
    c.key('3',false,false);
    c.key(VK_RETURN,false,false);
    auto& b=c.battle;
    require(c.staging && c.panel==Panel::None && b.arena==Arena(2) && b.settings.players==4 &&
        b.allied(0,2) && b.allied(1,3) && b.color(0)==7,"apply match settings");
    for(int slot:{2,3}) {
        const bool enemy=slot==3;
        c.pointer(c.mini(b.bases[slot]));
        require(!c.attackCursor(),"never-seen headquarters is hidden");
        scout(c,b.bases[slot]);
        require(c.attackCursor()==enemy,"alliance-aware HQ icons");
        const auto& u=*std::find_if(b.units.begin(),b.units.end(),[&](const Unit& unit){return unit.team==slot;});
        c.camera.center(u.pos);
        c.pointer(c.camera.screen(centerOfUnit(u)));
        require(c.attackCursor()==enemy,"alliance-aware unit cursor");
        if(enemy) {
            click(c,c.cursor,1);
            require(b.units[0].focus==u.id && c.markerTeam==slot,"focus a third opponent");
        }
    }
    c.key(VK_F2,false,false);
    choose(Preset);
    choose(CancelMatch);
    require(c.playing() && b.settings.players==4,"discard skirmish edits");
    c.key(VK_ESCAPE,false,false);
    choose(Restart);
    require(c.staging && b.settings.players==4 && b.allied(0,2) && b.color(0)==7,"restart preserves settings");
    auto imported=preset(4,2);
    imported.colors={2,3,6,0,4,5,6,7};
    c.reset(Arena::Pier,false,imported);
    choose(SetupGame);
    choose(Swatch+1);
    choose(Preset+4);
    require(c.setup.valid() && c.setup.colors[0]==1,"expand a custom four-color roster to eight players");
}
void buildingTools(Client& c) {
    yard(c);
    auto& b=c.battle;
    auto& factory=*std::find_if(b.buildings.begin(),b.buildings.end(),[](const auto& building) {
        return !building.team && building.type==Structure::Factory;
    });
    const auto id=factory.id;
    const auto roof=[&](const Building& site){return c.camera.screen(site.pos+Vec3{0,spec(site.type).half.y,0});};
    const auto point=roof(factory);
    require(c.hitBuilding(point,0)==id,"factory hit");
    const auto command=[&](int a){click(c,buttonCenter(c,a));require(c.tool==a,"choose building command");};
    command(RepairTool);
    click(c,point);
    require(!factory.repairing && !c.tool,"repair disarms after full-health target");
    command(RepairTool);
    c.key(VK_ESCAPE,false,false);
    require(!c.tool,"escape cancels wrench");
    command(RepairTool);
    click(c,buttonCenter(c,Category+2));
    require(!c.tool && c.tab==Tab::Units,"toolbar click puts wrench away");
    command(RepairTool);
    click(c,point,1);
    require(!c.tool,"right click cancels wrench");
    command(RepairTool);
    factory.hp-=100;
    click(c,point,0,true);
    require(c.playing() && factory.repairing && !c.tool,"wrench remains one-shot with Shift");
    command(RepairTool);
    click(c,point);
    require(!factory.repairing && !c.tool,"stop repairs");
    command(PowerTool);
    click(c,point);
    require(factory.disabled && !c.tool,"disable factory");
    command(PowerTool);
    click(c,point);
    require(!factory.disabled,"restore factory power");
    command(SellTool);
    click(c,point,1);
    require(!c.tool && b.building(id),"right click cancels sale");
    command(SellTool);
    c.key(VK_ESCAPE,false,false);
    require(!c.tool && c.playing(),"escape cancels tool");
    command(SellTool);
    click(c,roof(b.buildings.front()));
    require(c.tool==SellTool && b.saleValue(b.buildings.front().id)==0,"protect the last HQ");
    c.selectedBuilding=id;
    const int refund=b.saleValue(id),before=b.credits[0];
    click(c,point);
    require(!c.tool && !b.building(id) && c.selectedBuilding<0 && b.credits[0]==before+refund,
        "sell selected structure");
}
void shopping(Client& c) {
    yard(c);
    auto& b=c.battle;
    const auto a=Role::Brawler,z=Role::Flanker;
    click(c,buttonCenter(c,Category+int(Tab::Units)));
    auto buy=[&](Role r,bool shift,bool ctrl){click(c,buttonCenter(c,Card+int(r)),0,shift,ctrl);};
    const int initial=b.credits[0];
    buy(a,true,false);
    buy(z,true,false);
    buy(a,false,false);
    require(b.pending(a)==6 && b.pending(z)==5 && b.queue[0].size()==11,"mixed five-unit batches");
    buy(z,false,true);
    require(b.pending(a)==6 && b.pending(z)==4 && c.busyBuilding()->queue.back().role==a,
            "Ctrl cancels a matching job within a mixed queue");
    buy(a,true,true);
    require(b.pending(a)==1 && b.pending(z)==4 && c.busyBuilding()->queue.front().role==a,
            "Ctrl+Shift removes the newest five matching jobs");
    buy(a,true,true);
    buy(z,true,true);
    require(b.queue[0].empty() && b.credits[0]==initial,"batch cancellation refunds");
    c.profile.plans={{"First",{1,0,1,0,0}},{"Second",{1,0,1,0,0}}};
    click(c,buttonCenter(c,Category+int(Tab::Designs)));
    auto order=[&](int i,bool shift,bool ctrl) {
        LayoutUI ui(c);
        auto box=ui.px(ui.planBox(i));
        click(c,{box.x+box.w/2,box.y+box.h/2},0,shift,ctrl);
    };
    order(0,true,false); order(1,false,false); order(0,false,true);
    const auto& d=c.profile.plans.front().design;
    require(b.pending(Role::Custom,d,"First")==4 && b.pending(Role::Custom,d,"Second")==1,
            "identical parts retain distinct named order counters");
    order(1,true,true); order(0,true,true);
    require(b.credits[0]==initial && !c.busyBuilding(),"design refund");
    c.profile.plans.clear();
}
void garageOrders(Client& c) {
    yard(c);
    auto& b=c.battle;
    b.autoplay={};
    auto& u=b.units.front();
    u.hp-=150;
    auto& helper=b.units[1];helper.role=Role::RepairTruck;
    const auto point=c.camera.screen(centerOfUnit(u));
    click(c,buttonCenter(c,RepairTool));
    click(c,point);
    require(!c.tool && helper.repairId==u.id,"wrench finds idle field crew");
    b.stop({helper.id});
    Building pad{};
    pad.id=501; pad.type=Structure::Repair;pad.hp=pad.maxHp=1150;pad.progress=1;
    pad.pos=b.bases[0]+Vec3{0,0,-66};
    b.buildings.push_back(pad);
    click(c,buttonCenter(c,RepairTool));
    click(c,point);
    require(!c.tool && !u.path.empty() && helper.repairId<0,"wrench prefers ready repair site");
    b.stop({u.id});
    Design next=u.design;
    next.left=1-next.left;next.right=0;next.roof=0;
    c.profile.plans={{"Refit test",next},{"Incompatible",{0,0,0,0,0,true}}};
    c.selected={u.id};
    c.camera.center(pad.pos);
    click(c,c.camera.screen(pad.pos+Vec3{0,4,0}),1);
    require(u.repairPad==pad.id && !c.refitTarget(),"right clicking a repair pad queues repairs");
    c.key('B',false,false);
    require(u.repairPad<0,"stop leaves the service queue");
    click(c,c.camera.screen(pad.pos+Vec3{0,4,0}),1,false,true);
    require(c.refitTarget()==&u && c.refitPad==pad.id,"control right click opens refit");
    c.key(VK_ESCAPE,false,false);
    require(!c.refitTarget(),"escape cancels refit picker");
    click(c,buttonCenter(c,Refit));
    require(c.refitTarget()==&u && c.refitPad<0,"refit toggle uses nearest available pad");
    auto order=[&](int i) {
        LayoutUI ui(c);
        auto box=ui.px(ui.planBox(i));
        click(c,{box.x+.5f*box.w,box.y+.5f*box.h});
    };
    order(1);
    require(u.refitPad<0 && c.refitTarget()==&u,"incompatible blueprint stays locked");
    order(0);
    require(u.refitPad==pad.id && u.refitName=="Refit test" && !c.refitTarget() && b.queue[0].empty(),
            "choose compatible plan without buying a new vehicle");
    c.profile.plans.clear();
    const int id=u.id;
    for(int i=0;i<20*tickRate && b.find(id) && b.find(id)->refitPad>=0;++i) c.tick();
    require(b.find(id) && b.find(id)->design==next && c.notice=="Refit complete",
            "equipment change has a distinct completion notice");
}
void urbanOrders(Client& c) {
    c.reset(Arena::Wind);
    auto& b=c.battle;
    auto& u=b.units.front();
    c.selected={u.id};
    const auto& lots=coverFor(b.arena);
    int home=-1,yard=-1,ramp=-1;
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=b.city[i];
        if(site.depot) yard=i;
        else if(site.hp>0) home=i;
        else if(site.bridge) ramp=i;
    }
    require(home>=0 && yard>=0 && ramp>=0,"city interaction targets");
    auto point=[&](int i) {
        c.camera.center(lots[i].center);
        scout(c,lots[i].center);
        auto p=c.camera.screen(lots[i].center);
        require(c.hitCity(p)==i && c.aim(p,false).city==i,"select urban facade");
        return p;
    };
    const auto block=point(home);
    c.pointer(block);
    require(c.attackCursor(),"cursor targets destructible building");
    click(c,block,1);
    require(u.focus==cityTargetBase+home,"direct city attack");
    b.stop(c.selected);
    const auto depot=point(yard);
    c.pointer(depot);
    require(!c.attackCursor(),"capture has priority over demolition");
    click(c,depot,1);
    require(!u.path.empty() && u.focus<0,"depot approach order");
    c.key('T',false,false);
    require(c.attackCursor(),"explicit depot demolition cursor");
    click(c,depot);
    require(u.focus==cityTargetBase+yard,"forced depot attack");
    b.stop(c.selected);
    u.role=Role::Engineer;u.range=0;
    const auto crossing=point(ramp);
    click(c,crossing,1);
    require(u.crossing==ramp,"order a bridge rebuild");
    b.autoplay={};
    u.pos=lots[ramp].center+Vec3{0,0,lots[ramp].half.z+4.f};
    u.path.clear();
    for(int i=0;i<10*tickRate && !b.city[ramp].open;++i) c.tick();
    require(b.city[ramp].open && c.notice=="Crossing open","crossing ready cue");
    b.units.front().pos=lots[yard].center+Vec3{16,0,0};
    for(int i=0;i<7*tickRate && b.city[yard].owner<0;++i) c.tick();
    require(b.city[yard].owner==0 && c.notice=="Repair depot captured","allied depot cue");
}
void blueprintTest(Client& c) {
    namespace fs=std::filesystem;
    const auto path=fs::current_path()/("blueprints-test-"+std::to_string(tc::processId())+".txt");
    yard(c);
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
    require(!c.busyBuilding() && c.notice=="Requires radar","saved plan is locked until radar is online");
    auto& b=c.battle;
    Building radar{};
    radar.id=300;radar.type=Structure::Radar;radar.progress=1;radar.hp=radar.maxHp=1300;
    radar.pos=b.bases[0]+Vec3{0,0,44};
    b.buildings.push_back(radar);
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
    std::ofstream(path,std::ios::app)<<"8 1 1 1 1 \"bad drive\"\n0 0 0 7 0 \"bad weapon\"\n"
        <<"0 1 1 0 0 \"armed truck\" harvester\n0 0 0 0 0 \"unknown\" drone\n";
    restored.read(path);
    require(restored.plans.size()==1,"invalid parts ignored");
    yard(c);
    c.battle.autoplay.fill(false);
    c.profile=restored;
    click(c,buttonCenter(c,Workshop));
    click(c,buttonCenter(c,HarvesterPlan));
    click(c,buttonCenter(c,Part+3));
    click(c,buttonCenter(c,Part+5));
    require(c.action(buttonCenter(c,Part+8))==Block,"truck plans have no weapon slots");
    const Design truck{3,1,0,0,0,true};
    require(c.draft.design==truck,"heavy hover harvester design");
    click(c,buttonCenter(c,Save));
    restored.read(path);
    require(restored.plans.size()==2 && restored.plans[1].design==truck &&
            restored.plans[0].role()==Role::Custom,"combat and harvester plans coexist");
    const auto card2=ui.px(ui.planBox(1));
    click(c,{card2.x+12,card2.y+12});
    require(c.busyBuilding() && c.busyBuilding()->type==Structure::Refinery &&
            c.busyBuilding()->queue.front().design==truck,"truck plan routed to refinery");
    for(int i=0;i<tickRate*22;++i) c.tick();
    const auto& deployedTruck=c.battle.units.back();
    require(deployedTruck.role==Role::Harvester && deployedTruck.design==truck &&
            deployedTruck.planName==restored.plans[1].name,"deployed truck preserves design");
    c.selected={deployedTruck.id};
    c.key(VK_F4,false,false);
    require(c.draft.design==truck,"selected harvester opens in workshop");
    // Naval, aircraft and mobile jammer blueprints can be planned before tech unlocks.
    for(const int category:{ShipPlan,AirPlan,CombatPlan}) {
        c.openWorkshop();
        click(c,buttonCenter(c,category));
        if(category==CombatPlan) click(c,buttonCenter(c,Part+12));
        else {
            click(c,buttonCenter(c,Part+1));
            click(c,buttonCenter(c,Part+4));
        }
        const auto plan=c.draft;
        require(validDesign(plan.design) && c.battle.partIssue(plan.design),"locked design preview");
        click(c,buttonCenter(c,Save));
        restored.read(path);
        require(restored.plans.back().design==plan.design,"new modules survive profile reload");
        const auto role=category==ShipPlan?Role::Gunboat:category==AirPlan?Role::Helicopter:Role::Custom;
        require(restored.plans.back().role()==role,"right production platform");
        const auto index=int(restored.plans.size())-1;
        const auto rect=ui.px(ui.planBox(index));
        click(c,{rect.x+12,rect.y+12});
        require(!c.busyBuilding() && c.notice=="Requires radar","cannot order a locked blueprint");
    }
    // Profiles edited with a Windows text editor can have CRLF and a BOM.
    std::string full;
    for(int i=0;i<48;++i) full+="Щ";
    std::ofstream(path,std::ios::binary)<<"\xef\xbb\xbfTITAN-COMMAND 1\r\nuk\r\n0 0 0 0 0 \""<<full<<"\"\r\n";
    c.profile.read(path);
    require(c.profile.language==Language::Ukrainian && c.profile.plans.size()==1 &&
            c.profile.plans.front().name==full,"CRLF and UTF-8 BOM profile");
    for(int i=0;i<12;++i) {
        c.openWorkshop(i);
        c.savePlan(true);
        require(c.profile.plans.size()==size_t(i+2),"save copy");
    }
    restored.read(path);
    require(restored.plans==c.profile.plans,"copied UTF-8 names survive reload");
    c.profile.plans={{"Hero",{}},{"Hero #3",{}}};
    c.openWorkshop(0);
    c.savePlan(true);
    restored.read(path);
    require(restored.plans.size()==3 && restored.plans.back().name=="Hero #4","skip occupied suffixes");
    c.openWorkshop(0);
    c.savePlan(false);
    require(c.profile.plans[0].name=="Hero","editing preserves the original name");
    c.openWorkshop(1);
    c.draft.name="Hero";
    c.savePlan(false);
    require(c.profile.plans[0].name=="Hero" && c.profile.plans[1].name=="Hero #5","rename avoids collisions");
    fs::remove(path);
}
void commandDeck(Client& c) {
    yard(c);
    for(auto tab:{Tab::Base,Tab::Defense,Tab::Units}) {
        click(c,buttonCenter(c,Category+int(tab)));
        const LayoutUI layout(c);
        for(int i=0;i<cardCount(tab);++i) {
            const auto card=layout.box(Card+i);
            require(c.action(buttonCenter(c,Card+i))==Card+i &&
                    card.y+card.h<layout.box(Queue).y,"card is clickable above queue");
            require(std::abs(card.w-card.h)<4.f,"compact square purchase portraits");
        }
    }
    click(c,buttonCenter(c,Card+int(Role::Strider)));
    require(!c.busyBuilding() && c.notice=="Requires radar","locked unit card");
    for(auto role:{Role::RepairTruck,Role::FlameTank}) {
        click(c,buttonCenter(c,Card+int(role)));
        require(c.busyBuilding() && c.busyBuilding()->queue.back().role==role,"specialist production");
    }
    click(c,buttonCenter(c,Category+int(Tab::Defense)));
    click(c,buttonCenter(c,Card+int(Structure::FlameTurret)-baseCards));
    require(c.placing==Structure::FlameTurret,"flame turret card");
}
void oreOrders(Client& c) {
    yard(c);
    auto& fields=c.battle.fields;
    auto& truck=c.battle.units[6];
    require(truck.role==Role::Harvester,"starting harvester");
    c.selected={truck.id};
    for(size_t i=1;i<fields.size();++i) {
        auto& cell=fields[i];
        const auto neighbor=std::find_if(fields.begin(),fields.begin()+i,[&](const auto& other) {
            return other.pos.x==cell.pos.x-buildCell && other.pos.z==cell.pos.z;
        });
        if(neighbor==fields.begin()+i || !c.battle.canSee(0,cell.pos)) continue;
        const auto p=cell.pos-Vec3{buildCell*.49f,0,0};
        c.camera.center(p);
        click(c,c.camera.origin(),1);
        require(truck.field==int(i),"harvester targets the clicked cell, not a nearby deposit");
        cell.amount=0;
        require(!c.oreAt(p),"depleted cell no longer selectable");
        return;
    }
    require(false,"adjacent ore cells");
}
void serviceOrders(Client& c) {
    c.reset(Arena::Pier);
    auto& helper=c.battle.units[0];
    auto& target=c.battle.units[1];
    helper.range=0;
    target.hp*=.5f;
    c.selected={helper.id};
    c.camera.center(centerOfUnit(target));
    for(auto role:{Role::Engineer,Role::RepairTruck}) {
        helper.role=role;
        const auto cursor=c.camera.origin();
        require(c.support(c.aim(cursor,false))==Client::Support::RepairUnit,"vehicle repair cursor");
        click(c,cursor,1);
        require(helper.repairId==target.id && !helper.capturing,"vehicle repair order");
        c.key('B',false,false);
    }
    auto& home=c.battle.buildings[0];
    const auto& enemy=c.battle.buildings[1];
    home.hp-=100;
    require(c.support(c.aim(c.mini(home.pos),true))==Client::Support::None,"truck cannot enter a building");
    helper.role=Role::Engineer;
    click(c,c.mini(home.pos),1);
    require(helper.repairId==home.id && !helper.capturing,"engineer building repair from radar");
    c.selected.push_back(target.id);
    scout(c,enemy.pos);
    c.pointer(c.mini(enemy.pos));
    require(!c.attackCursor() && c.support(c.aim(c.cursor,true))==Client::Support::Capture,"capture over attack");
    click(c,c.cursor,1);
    require(helper.repairId==enemy.id && helper.capturing && target.focus<0,"capture order");
    click(c,c.cursor,1,true);
    require(target.focus==enemy.id,"explicit attack overrides support");
}
void captureAndInput(Client& c) {
    yard(c);
    c.hud.vertices=&c.frame.overlay;
    c.key(VK_F3,false,false);
    c.drawHud();
    c.key(VK_F3,false,false);
    c.key('T',false,false);
    require(c.attackMode,"attack mode active");
    c.key(VK_F5,false,false);
    require(c.hideUI && !c.attackMode,"hiding the HUD cancels targeting");
    c.key(VK_F5,false,false);
    auto& b=c.battle;
    b.autoplay.fill(false);
    b.units.front().role=Role::FlameTank;
    b.units[7].role=Role::Helicopter;
    c.selected={b.units.front().id};
    scout(c,b.units[7].pos);
    c.camera.center(centerOfUnit(b.units[7]));
    click(c,c.camera.origin(),1);
    require(c.staging && c.markerAge>=2 && c.notice=="Invalid order","ground-only attack rejected");
    b.units.resize(2);
    int index=0;
    for(const auto& site:b.buildings) {
        if(!site.team || (site.type!=Structure::Factory && site.type!=Structure::Refinery)) continue;
        auto& helper=b.units[index++];
        helper.role=Role::Engineer;
        helper.range=0;
        helper.pos=site.pos+Vec3{0,0,-20};
        helper.servicing=helper.capturing=true;
        helper.repairId=site.id;
        helper.serviceTicks=index==1?5*tickRate-1:0;
    }
    c.tick();
    require(index==2 && b.units.size()==1 && c.notice=="Building captured",
            "earlier Engineer finishes while the next keeps capturing");
}
void closingBlast(Client& c) {
    c.reset(Arena::Pier);
    c.panel=Panel::Result;
    c.battle.winner=0;
    Effect blast{Fx::Wreck,{},{},1,0,2.4f};
    blast.structure=Structure::HQ;
    c.battle.effects.push_back(blast);
    c.update(.5f);
    require(c.battle.ticks==0 && c.showingFinalBlast() && c.action(buttonCenter(c,Restart))==Block,
            "final blast plays before result, commands locked");
    c.update(1.3f);
    require(!c.showingFinalBlast() && c.action(buttonCenter(c,Restart))==Restart,"show results");
    c.update(1.f);
    require(c.battle.effects.empty(),"expire final blast");
}
void navalOrders(Client& c,Arena arena) {
    yard(c,arena);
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
    click(c,c.mini({side*555,0,-265}),1);
    require(!boat.path.empty(),"minimap sea move");
}
void roofTest(Client& c) {
    c.reset(Arena::Pier);
    const auto hq=c.battle.bases[0],half=spec(Structure::HQ).half;
    for(int turn=0;turn<4;++turn) {
        c.camera.turn=turn;
        const Vec3 eye=c.camera.eyeDir();
        const Vec3 roof=hq+Vec3{-std::copysign(half.x-.1f,eye.x),2*half.y,-std::copysign(half.z-.1f,eye.z)};
        for(float offset:{-42.f,42.f}) {
            c.camera.center(hq+c.camera.right()*offset);
            const Vec2 p=c.camera.screen(roof);
            const auto* b=c.battle.building(c.hitBuilding(p,0));
            require(b && b->type==Structure::HQ,"pick the far roof corner away from screen center");
        }
    }
}
void buildingTest(Client& c) {
    c.reset(Arena::Pier);
    click(c,buttonCenter(c,Card+3));
    require(c.placing==Structure::Barracks,"barracks placement");
    click(c,c.camera.origin(),1);
    require(!c.buildingMode(),"cancel placement");
    click(c,buttonCenter(c,Card+3));
    Vec2 target{};
    for(int z=-55;z<40;z+=2) for(int x=-45;x<45;x+=2) {
        Vec3 p=c.battle.bases[0]+Vec3{float(x),0,float(z)};
        if(c.battle.canBuild(Structure::Barracks,p)) continue;
        auto at=c.camera.screen(p);
        if(c.action(at)==None && at.x>0 && at.y>75 && at.y<c.camera.height-125*c.scale()) target=at;
    }
    require(target.x!=0,"a reachable build site");
    c.pointer(target);
    const auto snapped=c.buildPoint();
    require(length(snapped-snapBuild(Structure::Barracks,snapped))<.001f,"aligned construction preview");
    click(c,target);
    require(!c.staging && !c.buildingMode() && c.battle.buildings.back().type==Structure::Barracks,"build by click");
    require(length(c.battle.buildings.back().pos-snapped)<.001f,"preview matches placed foundation");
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
        matchSetup(c);
        buildingTools(c);
        shopping(c);
        garageOrders(c);
        urbanOrders(c);
        commandDeck(c);
        harvesterRectangles(c);
        typeAndGroupSelection(c);
        serviceOrders(c);
        for(int i=0;i<arenaCount;++i) {
            groupOrders(c,Arena(i));
            checkControls(c,Arena(i));
            navalOrders(c,Arena(i));
        }
    }
    specialistControls(c);
    groundHistory(c);
    roofTest(c);
    oreOrders(c);
    buildingTest(c);
    captureAndInput(c);
    blueprintTest(c);
    closingBlast(c);
    std::cout << "Input checks passed on six arenas at three sizes.\n";
}
