#include "keys.hpp"
#include "layout_ui.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <fstream>
#include <stdexcept>
using namespace tc;
namespace fs=std::filesystem;
void check(bool yes,const char* why) {
    if(!yes) throw std::runtime_error(why);
}
bool equal(Vec3 a,Vec3 b) { return std::abs(a.x-b.x)+std::abs(a.z-b.z)<.01f; }
void editableLots() {
    int hidden=0;
    for(int cap:{0,2,4}) for(int a=0;a<arenaCount;++a) {
        if(cap && compactArena(cap)!=Arena(a)) continue;
        auto map=stockMap(Arena(a),cap);
        Client::Cartography e;
        e.draft=map;
        e.mode=4;
        const auto& lots=coverFor(map.arena);
        int yards=0;
        for(int i=0;i<citySiteCount;++i) {
            if(map.depot(i)) {
                ++yards;
                check(!e.edit(lots[i].center) && e.history.empty(),"protected depot click");
                auto invalid=map;
                invalid.altered.set(i);
                check(!invalid.valid(),"protected depot record");
            }
            if(lots[i].kind==CoverKind::WestApproach)
                check(map.visibleLot(i)==map.visibleLot(i+1),"crossing endpoints share visibility");
            if(map.visibleLot(i) || lots[i].kind==CoverKind::Local) continue;
            auto invalid=map;
            invalid.altered.set(i);
            check(!invalid.valid(),"no out-of-bounds alterations");
            if(cap && lots[i].kind==CoverKind::Tenement) ++hidden;
        }
        check(yards==2,"two reserved service depots");
    }
    check(hidden>0,"compact maps have excluded lots");
}

void fieldEditing(const fs::path& folder) {
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.camera.resize(1390,820);
    c.reset(Arena::Pier);
    c.setup=preset(2);
    c.setup.doctrine[1]=Doctrine::Caravan;
    auto& e=c.charts;
    e.user=folder;
    c.openEditor();
    c.key(VK_TAB,false,false);
    check(c.inField() && e.field->units.size()==10,"separate unstepped battlefield");
    auto click=[&](Vec2 p,int button=0) {
        c.pointer(p); c.press(button,false);c.release(button,false);
    };
    auto freePoint=[&](bool unit,int kind,int pad) {
        for(int x=-180;x<=180;x+=10) for(int z=-180;z<=180;z+=10) {
            const auto v=snapBuild(unit?Structure::Silo:Structure(kind),{float(x),0,float(z)});
            if(e.draft.accepts({pad,unit,kind,v})) return v;
        }
        throw std::runtime_error("No clear test plot");
    };
    click({1110,380}); // Power plant
    const auto at=freePoint(false,int(Structure::Power),0);
    e.view.center(onGround(e.draft.arena,at));
    click(e.view.origin());
    check(e.draft.pieces.size()==1 && e.field->buildings.size()==3 &&
          equal(at,e.draft.pieces[0].pos) && e.field->buildings.back().type==Structure::Power,
          "place a power plant on the world grid");
    click(e.view.origin());
    check(e.draft.pieces.size()==1 && e.message,"overlap rejected");
    click({1100,280}); // Commander 2
    click({1150,330}); // Units
    const auto troop=freePoint(true,int(Role::Rifleman),4);
    e.view.center(onGround(e.draft.arena,troop));
    click(e.view.origin());
    check(e.draft.pieces.size()==2 && e.draft.pieces.back().pad==4 && e.field->units.front().team==1,
          "field brush uses the physical starting pad");
    click(e.view.origin(),1);
    check(e.draft.pieces.size()==1,"erase an authored unit");
    c.key('Z',true,false);
    check(e.draft.pieces.size()==2,"undo field erase");
    c.key('Y',true,false);
    check(e.draft.pieces.size()==1,"redo field erase");
    c.key('Z',true,false);
    // A drag is one edit even when the preview rebuilds between clicks.
    const auto brushStart=freePoint(true,int(Role::Rifleman),4);
    e.view.center(onGround(e.draft.arena,brushStart));
    c.pointer(e.view.origin());c.press(0,false);
    const auto brushEnd=freePoint(true,int(Role::Rifleman),4);
    c.pointer(e.view.screen(onGround(e.draft.arena,brushEnd)));c.release(0,false);
    check(e.draft.pieces.size()==4 && !c.dragging,"paint two objects in one stroke");
    c.key('Z',true,false);
    check(e.draft.pieces.size()==2,"undo restores the whole brush stroke");
    click({1110,380}); // The same infantry slot changes with the commander.
    e.view.center(onGround(e.draft.arena,brushStart));
    click(e.view.origin());
    check(e.field->units[1].role==Role::Grenadier && e.field->units[1].team==1,
          "field editor deploys the current pad owner's heavy infantry");
    c.key('Z',true,false);
    click({1315,330});
    click({1060,521}); // Rich minerals
    e.view.center(onGround(e.draft.arena,e.draft.ore[0][0]));
    click(e.view.origin());
    check(e.draft.rich[0][0],"change ore from the rendered scene");
    c.key(VK_TAB,false,false);
    check(!c.inField() && c.battle.units.size()==10 && c.battle.buildings.size()==2 &&
          c.battle.ticks==0,"editor cannot change the active battle");
    const auto path=folder/"field.tcmap";
    check(e.draft.save(path) && SectorMap::read(path)==e.draft,"TCMAP 3 round trip");
    auto swap=preset(2);
    std::swap(swap.positions[0],swap.positions[1]);
    Battle game;
    game.reset(Arena::Pier,swap,&e.draft);
    check(game.units.size()==11 && game.units.front().team==0 &&
          game.buildings.back().team==1 && !game.passable(at),"placements follow swapped ownership");
    auto invalid=e.draft;
    invalid.pieces.front().kind=9999;
    check(!invalid.valid(),"invalid object catalog entry");
    invalid=e.draft;invalid.pieces.push_back(invalid.pieces.back());
    check(!invalid.valid(),"overlapping objects");
    invalid=e.draft;invalid.pieces.back().kind=int(Role::Gunboat);
    check(!invalid.valid(),"no ship on land");
    invalid=e.draft;invalid.pieces.resize(maxMapPieces+1);
    check(!invalid.valid(),"bounded object count");
    // The test power plant is centered on the same intersections as a legacy 2x2 bunker.
    std::ifstream input(path,std::ios::binary);
    std::string text(std::istreambuf_iterator<char>{input},{});
    input.close();
    const auto start=text.find("building ");
    const auto end=text.find('\n',start);
    check(start!=text.npos && end!=text.npos,"test map contains the power plant");
    const auto writeBunker=[&](Vec3 p) {
        std::ofstream out(path,std::ios::binary);
        out<<text.substr(0,start)<<"building 1 "<<int(Structure::Bunker)<<" "<<p.x<<" "<<p.z<<text.substr(end);
    };
    writeBunker(at);
    const auto old=SectorMap::read(path);
    check(old && equal(old->pieces.front().pos,snapBuild(Structure::Bunker,at)),
          "legacy 2x2 bunker remapped inside its original plot");
    writeBunker(at+Vec3{2,0,0});
    check(!SectorMap::read(path),"legacy bunker migration does not repair arbitrary coordinates");
    fs::remove(path);
}

int main(int argc,char** argv) try {
    if(argc!=2 && argc!=3) return 2;
    const fs::path templates=argv[1];
    if(argc==3 && std::string_view(argv[2])=="--export") {
        for(int i=0;i<titan::arenaCount;++i) {
            if(!stockMap(Arena(i)).save(templates/mapFiles[i])) {
                std::cerr<<"Invalid stock sector "<<i<<'\n';
                return 1;
            }
        }
        for(int cap:{2,4}) {
            const auto m=stockMap(compactArena(cap),cap);
            if(!m.save(templates/stockFilename(m))) return 1;
        }
        return 0;
    }
    const auto folder=fs::temp_directory_path()/("tc-editor-"+std::to_string(processId()));
    check(fs::create_directory(folder),"test folder in use");
    const auto installed=folder/"installed";
    check(fs::create_directory(installed),"temporary map install");
    for(int i=0;i<arenaCount;++i) {
        fs::copy_file(templates/mapFiles[i],installed/mapFiles[i]);
        const auto m=SectorMap::read(installed/mapFiles[i]);
        check(m && m->arena==Arena(i) && m->valid(),"missing stock sector");
        const auto original=stockMap(m->arena);
        check(m->rich==original.rich && m->altered.none(),"changed stock grades or damage");
        for(int p=2;p<=8;++p) for(int j=0;j<p;++j)
            check(equal(m->starts[deploymentSeat(p,j)],startPoint(m->arena,p,j)),"start mismatch");
        for(int j=0;j<drillCount;++j) check(equal(m->drills[j],original.drills[j]),"rig mismatch");
        for(int layer:{0,1}) for(int j=0;j<24;++j)
            check(equal(m->ore[layer][j],original.ore[layer][j]),"ore mismatch");
        auto invalid=*m;
        invalid.starts[1]=invalid.starts[0];
        check(!invalid.valid(),"overlapping start");
        invalid=*m;
        invalid.drills[3].x=100000;
        check(!invalid.valid(),"out-of-bounds rig");
    }
    constexpr int standardCount=arenaCount+2;
    for(int cap:{2,4}) {
        const auto layout=stockMap(compactArena(cap),cap);
        const auto filename=stockFilename(layout);
        fs::copy_file(templates/filename,installed/filename);
        check(layout.valid() && SectorMap::read(installed/filename)==layout,"compact template differs");
        auto invalid=layout;
        invalid.drills[1].x=sectorLimit(cap)+10;
        check(!invalid.valid(),"compact drill outside battlefield");
    }
    editableLots();
    fieldEditing(folder);
    const auto bad=folder/"bad.tcmap";
    { std::ofstream out(bad);out<<"TCMAP 3 pier\nname No\n"; }
    check(!SectorMap::read(bad),"unknown version");
    check(stockMap(Arena::Pier).save(bad),"write");
    { std::ofstream out(bad,std::ios::app); out<<"drill 5 1"; }
    check(!SectorMap::read(bad),"junk after end");
    { std::ofstream out(bad);out<<std::string(17000,'x'); }
    check(!SectorMap::read(bad),"oversized input");

    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.camera.width=1390;c.camera.height=820;
    auto& e=c.charts;
    e.templates=installed;
    e.user=folder;
    c.reset(Arena::Pier);
    c.togglePanel(Panel::Maps);
    check(e.library.size()==standardCount && e.current==0 && e.chosenFile.empty(),"packaged map catalog");
    auto click=[&](Vec2 p,int button=0) {
        c.pointer(p); c.press(button,false); c.release(button,false);
    };
    const LayoutUI panel(c);
    auto press=[&](int action) {
        const auto box=panel.px(panel.box(action));
        click({box.x+box.w*.5f,box.y+box.h*.5f});
    };
    press(PageForward);
    check(e.current==8 && e.choice.arena==Arena::Industrial,"second map page");
    for(int i=8;i<standardCount;++i) {
        press(Change+i-8);
        check(e.current==i && e.chosenFile.empty() && stockIndex(e.choice.arena,0)==i,"biome card");
    }
    for(auto mode:{WeatherMode::Clear,WeatherMode::Rain,WeatherMode::Snow}) {
        press(WeatherChoice);
        check(c.setup.weatherMode==mode,"cycle forecast");
    }
    press(NightMode);
    press(StartMatch);
    check(c.battle.arena==Arena::Archipelago && c.battle.night &&
          c.battle.weather.snow>0 && c.battle.settings.weatherMode==WeatherMode::Snow,"night snowfall on islands");
    c.togglePanel(Panel::Maps);
    press(WeatherChoice);
    press(NightMode);
    press(PageBack);
    check(e.current==0 && !c.setup.night && c.setup.weatherMode==WeatherMode::Dynamic,"return to dynamic weather");
    for(int cap:{2,4}) {
        const int index=cap==2?6:7;
        c.key('1'+index,false,false);
        check(e.choice.compact==cap && c.setup.compact==cap && c.setup.players==cap,"compact card");
        c.activate(More);
        c.activate(Preset+4);
        check(c.setup.players==cap,"compact map roster cap");
        c.activate(EditorOpen);
        check(e.edit(e.draft.starts[4]) && e.selected==4,"compact start selection");
        c.key(VK_ESCAPE,false,false);
        c.key(VK_ESCAPE,false,false);
        check(c.panel==Panel::Maps,"return to compact setup");
        const auto original=c.setup;
        const LayoutUI controls(c);
        click(controls.startMarker(c,0));
        check(e.swapPlayer==0,"select a numbered circle");
        click(controls.startMarker(c,cap-1));
        check(c.setup.positions[0]==cap-1 && c.setup.positions[cap-1]==0 &&
              c.setup.colors==original.colors && c.setup.alliance==original.alliance,"swap starts alone");
        const auto starts=c.setup.positions;
        c.activate(Swatch+1);
        check(c.setup.positions==starts && c.setup.colors[0]==original.colors[1],"independent color change");
        c.activate(Swatch);
        c.activate(StartMatch);
        const auto& battle=c.battle;
        check(c.panel==Panel::None && battle.settings.compact==cap &&
              equal(battle.bases[0],e.active.starts[original.startIndex(cap-1)]),"deploy on chosen pad");
        const float edge=sectorLimit(cap);
        const Vec3 outside{edge+10,0,edge+10};
        c.camera.center(outside);
        check(c.camera.focus.x==edge && !battle.passable(outside) && !battle.passable(outside,Mobility::Air) &&
              !battle.passable(outside,Mobility::Hover) && !battle.passable(outside,Mobility::Water),"compact limits");
        check(battle.fields.size()==size_t(e.active.deposits()*40),"compact mineral patches");
        c.togglePanel(Panel::Maps);
        check(e.current==index && c.setup.positions==starts,"reopen exact compact map");
    }
    c.activate(Change);
    c.activate(Preset);
    const auto preview=LayoutUI(c);
    const auto destination=e.choice.starts[c.setup.startIndex(6)];
    click(preview.startMarker(c,0));
    click(preview.startMarker(c,6));
    check(c.setup.valid() && c.setup.oreLayer()==1 && c.setup.positions[0]==6,"duel on vacant squad pad");
    c.activate(EditorOpen);
    click({811,210});
    const auto layer=e.rules(c.setup);
    check(e.layer==0 && layer.startIndex(0)==0 && layer.startIndex(1)==4 &&
          c.setup.positions[0]==6,"duel edit layer highlights only the supplied pads");
    c.key(VK_ESCAPE,false,false);
    c.activate(StartMatch);
    check(equal(destination,c.battle.bases[0]) && c.battle.settings.players==2,"vacant pad deployment");
    c.togglePanel(Panel::Maps);
    click(preview.startMarker(c,6));
    click(preview.startMarker(c,0));
    check(c.setup.valid() && c.setup.oreLayer()==0 && c.setup.positions==Skirmish{}.positions,"return home");
    const auto r=LayoutUI(c).box(EditorOpen);
    click({r.x+10,r.y+10});
    check(c.panel==Panel::Editor && e.layer==0,"open editor");
    auto board=[&](Vec3 p) {click({51+30+330+p.x*.55f,36+56+330+p.z*.55f});};
    auto original=e.draft;
    board(original.starts[0]);
    board({580,0,500});
    check(e.message && e.selected==0 && e.history.empty(),"water blocked");
    board(original.starts[0]+Vec3{-10,0,0});
    check(!e.message && e.history.size()==1 && e.draft.starts[0].x==240,"move start");
    c.key('Z',true,false);
    check(e.history.empty() && equal(original.starts[0],e.draft.starts[0]),"undo");
    board(original.starts[0]);board({240,0,460});
    c.key('2',false,false);
    board(original.drills[0]);board({-450,0,20});
    check(e.draft.drills[0].x==-450,"move rig");
    c.key('3',false,false);
    board(original.ore[0][0]); board({160,0,490});
    check(e.draft.ore[0][0].z==490,"move seam");
    c.key('4',false,false);
    board(e.draft.ore[0][0]);
    check(e.draft.rich[0][0] && !e.draft.rich[1][0],"independent rich ore");
    const auto& lots=coverFor(Arena::Pier);
    int tenement=-1,bridge=-1;
    for(int i=0;i<citySiteCount;++i) {
        if(lots[i].kind==CoverKind::Tenement && original.editableLot(i)) tenement=i;
        if(lots[i].kind==CoverKind::WestApproach) bridge=i;
    }
    check(tenement>=0 && bridge>=0,"missing urban lots");
    c.key('5',false,false);
    board(lots[tenement].center); board(lots[bridge+1].center);
    check(e.draft.altered[tenement] && e.draft.altered[bridge],"ruin and open bridge");
    click({876,146});
    for(auto ch:std::wstring_view(L"Pier / 02")) c.character(ch);
    c.key(VK_RETURN,false,false);
    c.key('S',true,false);
    check(c.panel==Panel::Maps && e.library.size()==standardCount+1 && e.current==standardCount && e.firstCard()==8 &&
          e.choice.name=="Pier / 02" && e.writable(),"save and show the custom card");
    // Match the exact team marker drawn on page two to the edited start.
    c.hud.vertices=&c.frame.overlay;
    c.drawPanel();
    const LayoutUI layout(c);
    Camera camera;
    camera.turn=1;
    camera.mapLimit=sectorLimit(e.choice.compact);
    const RadarProjection projection(camera,layout.px(layout.sectorBox()));
    const auto start=projection.project(e.choice.starts[0]);
    check(std::any_of(c.frame.overlay.begin(),c.frame.overlay.end(),[&](const OverlayVertex& v) {
        return v.color==faction(c.setup.colors[0]) && length(v.position-start)<.001f;
    }),"preview uses edited deployment position");
    const auto file=e.chosenFile;
    c.activate(EditorOpen);
    click({1150,210});
    check(e.layer==1,"switch to squad layer");
    c.key('4',false,false);board(e.draft.ore[1][0]);
    check(e.draft.rich[1][0],"edit squad layer");
    c.key(VK_ESCAPE,false,false);
    check(c.panel==Panel::Editor && e.discard,"discard prompt");
    c.key(VK_ESCAPE,false,false);
    check(c.panel==Panel::Maps && !e.choice.rich[1][0],"discard isolated changes");
    check(file.parent_path()==folder && fs::is_regular_file(file),"safe path");
    c.key(VK_LEFT,true,false);
    c.activate(Change+1);
    check(e.choice.arena==Arena::Canyon && e.chosenFile.empty(),"numbered card on first page");
    c.activate(MapLeft);
    check(e.chosenFile.empty() && e.choice.arena==Arena::Pier,"stock select");
    c.activate(MapLeft);
    check(e.chosenFile==file && e.choice.rich[0][0],"reload from library");
    c.activate(EditorOpen);
    e.draft.name="Dockland";
    c.key('S',true,false);
    check(e.library.size()==standardCount+1 && e.choice.name=="Dockland","save changes");
    c.activate(StartMatch);
    check(c.panel==Panel::None && c.mapTitle()=="Dockland","launch custom");
    const auto& b=c.battle;
    check(b.bases[0].x==240 && b.relays[0].pos.x==-450,"custom simulation");
    check(!b.city[tenement].hp && b.city[bridge].open && b.city[bridge+1].open,"lot state");
    check(std::any_of(b.fields.begin(),b.fields.end(),[](auto& f){return !f.deposit && f.rich;}),"custom ore");
    c.togglePanel(Panel::Maps);
    c.activate(MapRight);
    c.activate(Change+1);c.activate(CancelMatch);c.restart(false);
    check(c.mapTitle()=="Dockland" && b.bases[0].x==240,"restart ignores abandoned selection");
    c.togglePanel(Panel::Maps);
    c.key(VK_RIGHT,true,false);
    c.activate(Change);
    c.activate(StartMatch);
    check(c.charts.activeFile.empty() && b.bases[0].x==250 && b.city[tenement].hp>0,"stock restored");
    const auto extra=installed/"wharf.tcmap";
    auto variant=*SectorMap::read(file);
    variant.name="West Wharf";
    check(variant.save(extra),"extra installed layout");
    fs::remove(installed/mapFiles[1]);
    // A changed layout under a stock name cannot be sent by arena ID.
    variant.name="pier";
    check(variant.save(installed/mapFiles[0]),"replace stock fixture");
    c.togglePanel(Panel::Maps);
    check(e.library.size()==standardCount+1 && e.choice.arena==Arena::Polar,"removed maps leave no cards");
    c.key(VK_RIGHT,true,false);
    c.key('1'+(standardCount-2)%Client::Cartography::pageSize,false,false);
    check(e.chosenFile==installed/mapFiles[0] && !c.directSetup(),"modified stock treated as local");
    c.key('1'+(standardCount-1)%Client::Cartography::pageSize,false,false);
    check(e.chosenFile==extra && !e.writable() && e.choice.name=="West Wharf","installed variant selected");
    c.activate(EditorOpen);
    e.draft.name="Harbor";
    c.key('S',true,false);
    check(e.writable() && e.choice.name=="Harbor" && SectorMap::read(extra)->name=="West Wharf",
          "editing an installed layout writes a profile copy");
    fs::remove(e.chosenFile);
    fs::remove(extra);
    for(const auto& name:mapFiles) fs::remove(installed/name);
    for(int cap:{2,4}) fs::remove(installed/stockFilename(stockMap(compactArena(cap),cap)));
    fs::remove(installed);fs::remove(file);fs::remove(bad);fs::remove(folder);
    std::cout<<standardCount<<" sector templates and custom skirmish round trip passed.\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"Editor check failed: "<<e.what()<<'\n';
    return 1;
}
