#include "keys.hpp"
#include "edition.hpp"
#include "launch.hpp"
#include "convoy.hpp"

#include <chrono>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace tc;
namespace fs=std::filesystem;
static_assert(demoEdition);

void check(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}

struct Scratch {
    fs::path dir=fs::temp_directory_path()/("titan-demo-"+std::to_string(processId())+"-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Scratch() { check(fs::create_directory(dir),"create isolated demo profile"); }
    ~Scratch() { std::error_code ec; fs::remove_all(dir,ec); }
};

using Args=std::initializer_list<const wchar_t*>;
Options parse(Args args) {
    std::vector<const wchar_t*> argv{L"TitanCommand"};
    argv.insert(argv.end(),args);
    return parseOptions(int(argv.size()),argv.data());
}
void rejected(Args args) {
    try { parse(args); }
    catch(const std::runtime_error&) { return; }
    throw std::runtime_error("demo accepted "+fs::path(*args.begin()).string());
}
void commandLine() {
    rejected({L"--mission",L"1"});
    rejected({L"--mission",L"1",L"--training"});
    for(auto option:{L"--lobby",L"--internet",L"--editor",L"--field-editor",L"--terrain-editor"})
        rejected({option});
    rejected({L"--host",L"34127"});
    rejected({L"--join",L"127.0.0.1",L"34127"});
    for(auto probe:{L"--smoke-duel",L"--smoke-coop",L"--smoke-migration"}) rejected({probe,L"0"});
    check(parse({L"--training"}).mission==trainingMission,"training launch");
    check(parse({L"--maps"}).maps && parse({L"--workshop"}).workshop,"offline menus");
    check(parse({L"--players",L"8"}).match.players==8,"eight-seat skirmish");
}

void click(Client& c,int id,bool disabled=false) {
    const LayoutUI layout(c);
    const auto r=layout.px(layout.box(id));
    check(r.w>0 && r.h>0 && r.x>=0 && r.y>=0 &&
          r.x+r.w<=c.camera.width && r.y+r.h<=c.camera.height,"button on screen");
    c.pointer({r.x+r.w*.5f,r.y+r.h*.5f});
    if(c.action(c.cursor)!=(disabled?int(Block):id))
        throw std::runtime_error("unexpected hit test for control "+std::to_string(id));
    if(disabled) {
        c.hud.vertices=&c.frame.overlay;
        c.frame.overlay.clear();
        if(c.panel==Panel::Main) c.drawFront();
        else c.drawPanel();
        int corners=0;
        for(const auto& v:c.frame.overlay)
            if(v.color==chrome::disabled && r.contains(v.position)) ++corners;
        if(corners<6) throw std::runtime_error("missing disabled control "+std::to_string(id));
    }
    const auto previous=c.panel;
    c.press(0,false);
    c.release(0,false);
    if(disabled) {
        check(c.panel==previous,"disabled click changed screens");
        c.activate(id);
        check(c.panel==previous && !c.addressFocused && !c.lan.active() &&
              !c.internetLobby.service && !c.networked && !c.charts.field,"disabled action activated");
    }
}

void saves(Client& c) {
    for(int i=0;i<10;++i) c.tick();
    const auto snapshot=archive::encode(c.battle,c.charts.active);
    check(!snapshot.empty(),"encode stock skirmish");
    c.key(VK_F7,false,false);
    check(c.notice=="Battle saved","save stock skirmish");
    c.tick();
    c.key(VK_F8,false,false);
    check(c.notice=="Battle loaded" && archive::encode(c.battle,c.charts.active)==snapshot,
          "restore stock skirmish");
    c.key(VK_F9,false,false);
    check(c.archive.recording,"record skirmish");
    for(int i=0;i<35;++i) c.tick();
    c.key(VK_F9,false,false);
    check(!c.archive.recording && c.notice=="Replay saved","save skirmish replay");
    c.key(VK_F11,false,false);
    check(c.archive.playing,"play skirmish replay");
}

void offlineGame() {
    Scratch scratch;
    auto client=std::make_unique<Client>();
    auto& c=*client;
    c.audio.mute(true);
    c.camera.width=1920;
    c.camera.height=1080;
    c.profile.file=scratch.dir/"profile";
    c.charts.templates=scratch.dir/"installed";
    c.charts.user=scratch.dir/"maps";
    fs::create_directory(c.charts.templates);
    fs::create_directory(c.charts.user);

    // Keep the correct map name and filename but change a resource cell.
    auto edited=stockMap(Arena::Pier);
    edited.rich[0][9]=!edited.rich[0][9];
    check(edited.valid() && edited.save(c.charts.templates/stockFilename(edited)),"replace installed map");
    c.charts.draft=edited;
    c.charts.draft.name="Custom Pier";
    check(c.charts.draft.save(c.charts.user/"extra.tcmap"),"write valid user map fixture");
    check(!c.charts.save(true),"demo editor saved a new map");
    c.reset(Arena::Pier,false,preset(2),&edited);
    check(c.charts.active==stockMap(Arena::Pier),"custom layout reached a demo match");
    c.reset(convoy::missions[0].arena,false,convoy::rules(1));
    check(!c.battle.settings.mission,"campaign entered through reset");
    c.goHome(false);
    c.key(VK_DOWN,false,false);
    c.key(VK_DOWN,false,false);
    check(FrontBattle+c.focusMenu==FrontWorkshop,"keyboard navigation must skip campaign");
    click(c,FrontCampaign,true);
    c.key('C',false,false);
    c.startMission(1);
    check(c.panel==Panel::Main && !c.battle.settings.mission,"campaign shortcut or direct launch");
    click(c,FrontWorkshop);
    check(c.panel==Panel::Workshop,"open workshop");
    click(c,Back);
    click(c,FrontTraining);
    check(c.training() && c.playing() && !archive::encode(c.battle,c.charts.active).empty(),"training");
    c.goHome(false);
    click(c,FrontBattle);
    check(c.panel==Panel::Maps && c.charts.library.size()==titan::arenaCount+2,"stock map count");
    int index=0;
    for(const auto& entry:c.charts.library) {
        const auto& map=entry.data;
        check(entry.path.empty() && stockIndex(map.arena,map.compact)==index &&
              map==stockMap(map.arena,map.compact),"unexpected map in demo");
        ++index;
    }
    click(c,Change+int(Arena::Pier));
    click(c,Preset);
    check(c.setup.players==2,"1v1 setup");
    for(int id:{NetworkSetup,EditorOpen,HostGame,PeerAddress,JoinGame}) click(c,id,true);
    for(int key:{'E','N'}) {
        c.key(key,false,false);
        check(c.panel==Panel::Maps,"restricted shortcut changed screens");
    }
    c.openEditor();
    c.togglePanel(Panel::Editor);
    c.togglePanel(Panel::Network);
    check(c.panel==Panel::Maps && !c.networked && !c.lan.active() &&
          !c.internetLobby.service && !c.charts.field,"editor or network shortcut");
    click(c,Preset+formationCount-1);
    click(c,NetworkSetup,true);
    click(c,EditorOpen,true);
    click(c,StartMatch);
    if(c.staging) click(c,Begin);
    check(c.playing() && !c.networked && !c.mainBackground && !c.battle.settings.mission &&
          c.battle.settings.players==maxPlayers && c.charts.active==stockMap(Arena::Pier),
          "launch local skirmish with seven AI opponents");
    saves(c);

    // The shared checkpoint serializer must reject both types of full-game content.
    auto source=std::make_unique<Battle>();
    source->reset(edited.arena,preset(2),&edited);
    check(archive::encode(*source,edited).empty(),"custom layout in a demo checkpoint");
    const auto arena=convoy::missions[0].arena;
    source->reset(arena,convoy::rules(1));
    check(archive::encode(*source,stockMap(arena)).empty(),"campaign in a demo checkpoint");
}
}

int main() try {
    commandLine();
    offlineGame();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
