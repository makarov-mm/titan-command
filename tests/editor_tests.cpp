#include "keys.hpp"
#include "layout_ui.hpp"
#ifdef _WIN32
#include "pointer.hpp"
#include "graphics.hpp"
#include <thread>
#endif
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
            if(lots[i].kind==CoverKind::NorthApproach)
                check(map.visibleLot(i)==map.visibleLot(i+1),"crossing endpoints share visibility");
            if(map.visibleLot(i) || lots[i].kind==CoverKind::Local) continue;
            auto invalid=map;
            invalid.altered.set(i);
            check(!invalid.valid(),"no out-of-bounds alterations");
            if(cap && lots[i].kind==CoverKind::Tenement) ++hidden;
        }
        const bool dock=!cap && std::any_of(lots.begin(),lots.end(),[](const auto& lot){return lot.dock;});
        check(yards==2+int(dock),"land services and any visible dry dock are protected");
    }
    check(hidden>0,"compact maps have excluded lots");
}

void draftPlaytest(const fs::path& folder) {
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.camera.resize(1390,820);
    c.reset(Arena::Pier);
    c.staging=false;
    c.stepWorld();
    c.profile.file=folder/"test-profile.dat";
    c.groups[3]=c.selected;
    c.gameSpeed=2;
    const auto original=tc::archive::encode(c.battle,c.charts.active);
    check(!original.empty(),"suspended match can be compared");
    const auto originalGroup=c.groups[3];
    auto& e=c.charts;
    e.user=folder;
    c.openEditor();
    const auto click=[&](Vec2 p) {c.pointer(p);c.press(0,false);c.release(0,false);};
    c.key(VK_F8,false,false);
    check(e.isolated && !*e.isolated,"stock starts share a land route");
    const auto home=e.draft.starts[0];
    const float dir=home.z<0?1.f:-1.f;
    e.remember();
    const auto wall=[&](float x,float z) {
        const MapPiece w{0,false,int(Structure::Wall),home+Vec3{x,0,z*dir}};
        check(e.draft.accepts(w),"test wall is legal");
        e.draft.pieces.push_back(w);
    };
    for(float side:{-1.f,1.f}) {
        wall(side*20,0);
        for(int z=0;z<=5;++z) wall(side*30,z*10.f);
    }
    for(int x=-2;x<=2;++x) wall(10.f*x,50);
    click({890,724}); // Overview route check
    check(e.isolated && *e.isolated==2,"sealed deployment has no route to player two");
    c.key('Z',true,false);
    check(!e.isolated && e.draft.pieces.empty(),"undo invalidates route feedback");

    c.key(VK_TAB,false,false);
    click({1348,497}); // Wall brush
    const auto from=home+Vec3{-20,0,50*dir};
    e.view.center(onGround(e.draft.arena,home+Vec3{0,0,50*dir}));
    c.pointer(e.view.screen(from));c.press(0,false);
    c.pointer(e.view.screen(from+Vec3{40,0,0}));c.release(0,false);
    check(e.draft.pieces.size()==5 && e.history.size()==1,"continuous wall stroke in one undo step");
    c.key('Z',true,false);
    check(e.draft.pieces.empty(),"erase an entire stroke with undo");
    c.key('Y',true,false);
    click({424,31});click({424,31});click({644,31});
    check(c.inField() && e.field->night && e.field->settings.weatherMode==WeatherMode::Rain,
          "field forecast and lighting");
    e.draft.name.clear();
    const auto draft=e.draft;
    const auto camera=e.view;
    const auto field=e.field.get();
    click({90,31}); // Test map
    check(c.editorTest && c.panel==Panel::None && !c.staging && !c.mainBackground &&
          c.battle.settings.weatherMode==WeatherMode::Rain && c.battle.night &&
          c.charts.active.pieces==draft.pieces && c.charts.activeFile.empty() &&
          c.battle.buildings.size()==7,"test the draft directly even with a blank name");
    c.stepWorld();
    check(c.battle.ticks==1 && !c.battle.autoplay[0] && c.battle.autoplay[1],"live local test");
    c.key(VK_F7,false,false);
    c.key(VK_F9,false,false);
    check(!c.archive.recording && !fs::exists(folder/"saves"),"test cannot write quick saves or replays");
    c.key(VK_ESCAPE,false,false);
    check(c.panel==Panel::Pause,"pause a test game");
    const auto r=LayoutUI(c).box(ReturnHome);
    click(Vec2{r.x+10,r.y+10}*c.scale());
    check(!c.editorTest && c.inField() && e.field.get()==field && e.draft==draft &&
          equal(e.view.focus,camera.focus) && e.view.turn==camera.turn && e.history.size()==1,
          "pause returns to the intact field, brush and history");
    check(tc::archive::encode(c.battle,c.charts.active)==original && c.gameSpeed==2 &&
          c.groups[3]==originalGroup,"testing preserves the suspended match");
    c.key(VK_TAB,false,false);
    c.key(VK_F5,false,false);
    c.key(VK_F2,false,false);
    check(c.panel==Panel::Editor && !c.inField() && !c.editorTest && e.draft==draft,
          "map shortcut returns to the overview");
    click({1140,551});
    check(c.editorTest && c.battle.ticks==0,"overview test button");
    c.battle.winner=0;
    c.panel=Panel::Result;
    c.activate(Resume);
    check(c.panel==Panel::Editor && !c.editorTest && e.draft==draft,
          "return to draft after the result");
    c.key('Z',true,false);
    check(e.draft.pieces.empty() && e.chosenFile.empty(),"no implicit save on test");
}

void exitDraftRecording(const fs::path& folder) {
    const auto profile=folder/"test-profile.dat";
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.profile.file=profile;
    c.reset(Arena::Pier);
    c.staging=false;
    c.key(VK_F9,false,false);
    check(c.archive.recording,"record the main match");
    for(int i=0;i<8;++i) c.tick();
    c.battle.credits[0]=451;
    const auto last=archive::encode(c.battle,c.charts.active);
    c.openEditor();
    c.charts.draft.name="Throwaway draft";
    c.key(VK_F5,false,false);
    check(c.editorTest && c.editorTest->archive.recording && !c.archive.recording,
          "the running preview holds a suspended recording");
    c.tick();
    c.finishSession();
    c.finishSession();
    owner.reset();

    const auto dir=folder/"replays";
    check(fs::is_directory(dir),"closing the preview saves the main replay");
    int files=0;
    for(const auto& item:fs::directory_iterator(dir)) {
        check(item.path().extension()==".tcreplay","completed replay file");
        ++files;
    }
    check(files==1,"save a single recording on shutdown");
    auto reader=std::make_unique<Client>();
    reader->audio.mute(true);
    reader->profile.file=profile;
    reader->reset(Arena::Pier);
    reader->key(VK_F11,false,false);
    check(reader->archive.playing && reader->battle.ticks==0,"open the suspended recording");
    for(int i=0;i<8;++i) reader->tick();
    check(reader->archive.ended && archive::encode(reader->battle,reader->charts.active)==last,
          "the last replay frame belongs to the suspended match");
    fs::remove(reader->archive.playback);
    fs::remove(dir);
}

void terrainEditing() {
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.camera.resize(960,540);
    c.reset(Arena::Pier);
#ifdef _WIN32
    auto& keys=c.profile.prefs.keys;
    std::swap(keys[battleKeys.find('W')],keys[battleKeys.find('S')]);
    check(panScan(c,'W')==0x1f,"battle camera follows custom bindings");
#endif
    c.openEditor();
    c.key(VK_TAB,false,false);
    auto& e=c.charts;
#ifdef _WIN32
    check(panScan(c,'W')==0x11 && panScan(c,'A')==0x1e &&
          panScan(c,'S')==0x1f && panScan(c,'D')==0x20,"fixed field camera scan codes");
    const int turn=e.view.turn;
    c.key(keyFromMessage(c,'Q',0x1e<<16),false,false);
    check(e.view.turn==turn,"AZERTY left pan must not turn the field camera");
    c.key(keyFromMessage(c,'A',0x10<<16),false,false);
    check(e.view.turn==(turn+3)%4,"physical Q rotates left on AZERTY");
    c.key(keyFromMessage(c,VK_OEM_PERIOD,0x12<<16),false,false);
    check(e.view.turn==turn,"physical E rotates right on Dvorak");
    c.typing=true;
    check(keyFromMessage(c,'A',0x10<<16)=='A',"text input keeps the current layout");
    c.typing=false;
#endif
    const auto click=[&](Vec2 p,int button=0) {
        c.pointer(p);c.press(button,false);c.release(button,false);
    };
    const auto sidebar=[&](float x,float y) {
        click({c.camera.width-(360-x)*c.scale(),c.camera.height*.5f+(y-410)*c.scale()});
    };
    sidebar(244,330); // Terrain
    for(int i=0;i<7;++i) {
        sidebar(96.f+168*(i%2),387.f+54*(i/2));
        check(e.brush==i,"all terrain tools fit the compact sidebar");
    }
    sidebar(264,441); // Road
    const auto ground=[&](Vec3 p) {return e.view.screen(onGround(e.field->ground(),p));};
    click(ground(e.draft.starts[0]));
    check(e.history.empty() && e.draft.terrain.empty(),"a protected start consumes no undo step");
    const auto strip=[&] {
        for(int x=-180;x<180;x+=10) for(int z=-180;z<=180;z+=10) {
            Vec3 start{float(x),0,float(z)};
            bool legal=true;
            for(int i=0;i<5 && legal;++i) legal=e.draft.canPaint(TerrainTool::Road,start+Vec3{10.f*i,0,0});
            if(legal) return start;
        }
        throw std::runtime_error("No clear road test strip");
    }();
    const auto finish=strip+Vec3{40,0,0};
    e.view.center(onGround(e.field->ground(),strip+Vec3{20,0,0}));
    c.pointer(ground(strip));c.press(0,false);
    c.pointer(ground(finish));
    check(c.dragging && e.terrainStroke.size()==5 && e.history.size()==1 && !e.field->ground().layer,
          "fast drag fills gaps without rebuilding the ground");
    c.release(0,false);
    check(e.terrainStroke.empty() && e.field->ground().layer && e.field->ground().layer->stamps.size()==5,
          "releasing applies the entire terrain stroke");
    click(ground(finish),1);
    check(e.draft.terrain.size()==4 && e.history.size()==2,"right-click erases a terrain edit");
    c.key('Z',true,false);
    check(e.draft.terrain.size()==5,"undo terrain erase");
    c.key('Z',true,false);
    check(e.draft.terrain.empty() && !e.field->ground().layer,"undo restores the stock ground");
    c.key('Y',true,false);
    check(e.draft.terrain.size()==5 && e.field->ground().layer,"redo restores all tiles");
    sidebar(96,549); // Erase terrain
    c.pointer(ground(finish));c.press(0,false);
    c.pointer(ground(strip));c.release(0,false);
    check(e.draft.terrain.empty() && !e.field->ground().layer && e.redo.empty(),
          "eraser drag shares history with the other tools");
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
    // A dock can miss the foundation and still run into a fixed obstacle.
    const auto mill=freePoint(false,int(Structure::Refinery),0);
    const MapPiece refinery{0,false,int(Structure::Refinery),mill};
    auto trial=e.draft;
    trial.starts[0]=mill+Vec3{0,0,30};
    check(!trial.accepts(refinery),"HQ obstructs unloading bay");
    trial=e.draft;
    trial.drills[0]=mill+Vec3{0,0,22};
    check(!trial.accepts(refinery),"drill obstructs unloading bay");
    const MapPiece air{0,true,int(Role::Helicopter),snapBuild(Structure::Silo,mill)};
    trial=e.draft;
    trial.pieces={air};
    check(!trial.accepts(air) && trial.accepts(refinery),"separate air and ground footprints");
    trial.pieces={refinery};
    check(trial.accepts(air),"air and ground placement order independent");

    const auto user=e.user;
    e.user.clear();
    auto* before=e.field.get();
    c.key('S',true,false);
    check(c.inField() && e.field.get()==before && e.message,"failed Ctrl+S preserves field");
    click({1270,786});
    check(c.inField() && e.field.get()==before && e.message,"failed save button preserves field");
    e.user=user;
    c.key('8',false,false);
    check(e.owner==7 && c.setup.players==2,"edit a vacant pad from duel setup");
    click({1150,330}); // Units
    const auto unused=freePoint(true,int(Role::Rifleman),e.field->settings.startIndex(7));
    e.view.center(onGround(e.draft.arena,unused));
    c.pointer(e.view.origin());c.press(0,false);
    check(c.dragging && e.draft.pieces.size()==1 && e.draft.pieces.back().pad==e.field->settings.startIndex(7)
          && e.field->units.size()==10,"vacant pad retains its placement without spawning a new army");
    c.press(1,false);
    check(!c.dragging && e.draft.pieces.size()==1,"right-click stops painting without erasing");
    c.release(1,false);c.release(0,false);
    c.key('Z',true,false);
    click({1315,280});
    check(e.owner==6,"inactive owners are clickable");
    click({1060,280});
    click({1060,330}); // Buildings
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
    // Both detector types survive a saved map. The same mobile slot must
    // become a Surveyor when a Caravan player takes this starting pad.
    auto sensors=e.draft;
    sensors.pieces.front().kind=int(Structure::CounterBattery);
    sensors.pieces.front().pos=freePoint(false,int(Structure::CounterBattery),0);
    sensors.pieces.back().kind=int(Role::Listener);
    const auto sensorPath=folder/"detectors.tcmap";
    check(sensors.save(sensorPath) && SectorMap::read(sensorPath)==sensors,"detector map round trip");
    game.reset(Arena::Pier,swap,&sensors);
    check(game.units.front().role==Role::Listener && game.buildings.back().type==Structure::CounterBattery,
          "station and Listener available in map editor");
    swap.doctrine[0]=Doctrine::Caravan;
    game.reset(Arena::Pier,swap,&sensors);
    check(game.units.front().role==Role::Surveyor,"Caravan receives its dual-purpose Surveyor");
    sensors.pieces.back().kind=int(Role::Resonator);
    for(auto side:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        auto setup=swap;
        setup.doctrine[0]=side;
        game.reset(Arena::Pier,setup,&sensors);
        check(game.units.front().role==specialistTank(side),"map specialist follows start doctrine");
    }
    fs::remove(sensorPath);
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
    c.key(VK_TAB,false,false);
    c.key('S',true,false);
    check(!c.inField() && c.panel==Panel::Maps && SectorMap::read(e.chosenFile)==e.draft,
          "successful field save returns to the selected map");
    fs::remove(e.chosenFile);
}

#ifdef _WIN32
// Optional hardware check. Keep one Vulkan device alive across rapid choices,
// F2, a custom layer on the same biome and the return to a suspended match.
void landscapeTour(const fs::path& templates) {
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    Graphics request{};
    request.api=Api::Vulkan;
    Renderer renderer(nullptr,templates.parent_path(),c.hud.makeAtlas(),candidates(request).front());
    c.renderer=&renderer;
    c.audio.mute(true);
    c.camera.resize(1920,1080);
    c.charts.templates=templates;
    c.reset(Arena::Pier,false,preset(4,2));
    c.compose();
    c.togglePanel(Panel::Maps);
    const auto out=fs::current_path()/"map-tour";
    fs::create_directories(out);
    auto capture=[&](const char* name) {
        const auto start=std::chrono::steady_clock::now();
        c.compose();
        while(c.pendingMesh.valid()) {
            check(std::chrono::steady_clock::now()-start<std::chrono::seconds(30),"mesh worker timeout");
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            c.compose();
        }
        check(c.worldReady(c.charts.landscape->ground()) && c.renderedArena==c.charts.choice.arena &&
              c.frame.scene.sun.w==float(c.renderedArena),"stale world after changing map");
        check(renderer.draw(c.frame,out/(std::string(name)+".png"))==DrawResult::Presented,"preview capture");
    };
    c.activate(Change+1);
    c.compose();
    check(c.pendingMesh.valid(),"first request runs asynchronously");
    c.activate(Change+2);
    c.compose();
    c.activate(Change+3);
    capture("fast-switch");
    for(int i=0;i<customMapCode;++i) {
        c.charts.select(i);
        c.applyMapChoice();
        const auto& map=c.charts.choice;
        capture(stockFilename(map));
    }
    auto variant=c.charts.choice;
    for(int z=-90;z<=90 && variant.terrain.empty();z+=10)
        for(int x=-90;x<=90 && variant.terrain.empty();x+=10)
            variant.paint(TerrainTool::House,{float(x),0,float(z)});
    check(!variant.terrain.empty() && variant.valid(),"find site for preview edit");
    c.charts.library.push_back({variant,"test.tcmap"});
    c.charts.select(customMapCode);
    c.applyMapChoice();
    capture("edited");
    check(c.renderedTerrain==variant.terrain,"preview must apply custom terrain on the same biome");
    c.activate(CancelMatch);
    c.compose();
    check(c.renderedArena==Arena::Pier && c.renderedTerrain.empty() && !c.charts.landscape &&
          renderer.draw(c.frame,out/"resumed.png")==DrawResult::Presented,"restore previous match geometry");
    c.renderer=nullptr;
}
#endif

int main(int argc,char** argv) try {
    if(argc!=2 && argc!=3) return 2;
    const fs::path templates=argv[1];
#ifdef _WIN32
    if(argc==3 && std::string_view(argv[2])=="--preview") {
        landscapeTour(templates);
        return 0;
    }
#endif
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
    draftPlaytest(folder);
    exitDraftRecording(folder);
    terrainEditing();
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
    {
        const auto match=archive::encode(c.battle,e.active);
        const auto view=c.camera;
        const auto scale=c.profile.prefs.uiScale;
        c.profile.prefs.uiScale=80;
        const LayoutUI ui(c);
        c.compose();
        check(e.landscape && e.landscape->arena==Arena::Pier && e.landscape->fog(0,e.choice.starts[4])==0,
              "unobscured skirmish preview without a renderer");
        const auto landmark=e.survey.focus;
        const Vec3 point{0,0,110};
        const auto inspect=[&] {
            click(ui.sectorProjection(c).project(point)*c.scale());
            c.compose();
            check(e.landscape && e.inspection && equal(*e.inspection,point) && e.swapPlayer<0 &&
                  length(e.survey.screen(onGround(e.landscape->ground(),point))-e.survey.origin())<.01f,
                  "scaled sector click centers the preview on the terrain");
        };
        inspect();
        const auto window=ui.px(ui.landscapeBox());
        click({window.x+window.w*.5f,window.y+window.h*.5f});
        c.compose();
        check(!e.inspection && equal(e.survey.focus,landmark),"preview click restores the landmark");
        inspect();
        c.activate(Change+1);
        c.compose();
        check(!e.inspection && e.landscape && e.landscape->arena==Arena::Canyon,"new map clears inspection");
        inspect();
        c.activate(CancelMatch);
        c.compose();
        check(!e.inspection && !e.landscape && !match.empty() && archive::encode(c.battle,e.active)==match &&
              equal(c.camera.focus,view.focus) && c.camera.turn==view.turn,"leaving preview preserves the match and camera");
        c.profile.prefs.uiScale=scale;
        c.togglePanel(Panel::Maps);
    }
    const LayoutUI panel(c);
    auto press=[&](int action) {
        const auto box=panel.px(panel.box(action));
        click({box.x+box.w*.5f,box.y+box.h*.5f});
    };
    press(PageForward);
    check(e.current==8 && e.choice.arena==Arena::Industrial,"second map page");
    for(int i=8;i<standardCount;++i) {
        if(i%Client::Cartography::pageSize==0 && i!=8) press(PageForward);
        press(Change+i%Client::Cartography::pageSize);
        check(e.current==i && e.chosenFile.empty() && stockIndex(e.choice.arena,0)==i,"biome card");
    }
    for(auto mode:{WeatherMode::Clear,WeatherMode::Rain,WeatherMode::Snow}) {
        press(WeatherChoice);
        check(c.setup.weatherMode==mode,"cycle forecast");
    }
    press(NightMode);
    c.compose();
    check(e.landscape && e.landscape->night && e.landscape->weather.snow>0 &&
          e.landscape->arena==Arena::Pripyat && !e.landscape->ticks,"preview follows light and weather without simulation");
    press(StartMatch);
    check(c.battle.arena==Arena::Pripyat && c.battle.night &&
          c.battle.weather.snow>0 && c.battle.settings.weatherMode==WeatherMode::Snow,"night snowfall in Pripyat");
    c.togglePanel(Panel::Maps);
    press(WeatherChoice);
    press(NightMode);
    for(int page=(standardCount-1)/Client::Cartography::pageSize;page>0;--page) press(PageBack);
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
        c.compose();
        check(!e.inspection && e.landscape && e.survey.mapLimit==sectorLimit(cap) &&
              equal(e.landscape->bases[0],e.choice.starts[original.startIndex(cap-1)]),"compact preview uses swapped starts");
        c.setup.alliance.fill(0);
        press(NightMode);
        c.activate(DoctrineChoice);
        c.compose();
        check(!c.setup.valid() && e.landscape->settings.compact==cap && e.landscape->night &&
              e.landscape->settings.doctrine[0]==c.setup.doctrine[0],"incomplete teams retain the selected layout");
        c.setup.doctrine=original.doctrine;
        c.setup.alliance=original.alliance;
        press(NightMode);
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
        if(lots[i].kind==CoverKind::NorthApproach) bridge=i;
    }
    check(tenement>=0 && bridge>=0,"missing urban lots");
    c.key('5',false,false);
    board(lots[tenement].center); board(lots[bridge+1].center);
    check(e.draft.altered[tenement] && e.draft.altered[bridge],"ruin and open bridge");
    click({876,146});
    for(auto ch:std::wstring_view(L"Pier / 02")) c.character(ch);
    c.key(VK_RETURN,false,false);
    c.key('S',true,false);
    constexpr int finalPage=standardCount/Client::Cartography::pageSize;
    check(c.panel==Panel::Maps && e.library.size()==standardCount+1 && e.current==standardCount &&
          e.firstCard()==finalPage*Client::Cartography::pageSize &&
          e.choice.name=="Pier / 02" && e.writable(),"save and show the custom card");
    // Match the exact team marker drawn on the new card to the edited start.
    c.compose();
    check(e.landscape && e.landscape->bases[0].x==240 && e.landscape->relays[0].pos.x==-450 &&
          !e.landscape->city[tenement].hp && e.landscape->city[bridge].open,"preview loads the edited map");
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
    for(int page=finalPage; page>0; --page) c.key(VK_LEFT,true,false);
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
    for(int page=0;page<(standardCount-2)/Client::Cartography::pageSize;++page) c.key(VK_RIGHT,true,false);
    c.key('1'+(standardCount-2)%Client::Cartography::pageSize,false,false);
    check(e.chosenFile==installed/mapFiles[0] && !c.directSetup(),"modified stock treated as local");
    if((standardCount-1)%Client::Cartography::pageSize==0) c.key(VK_RIGHT,true,false);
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
