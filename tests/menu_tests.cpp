#include "control_checks.hpp"
#include "keys.hpp"
#include "launch.hpp"
#include "pointer.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>

using namespace tc;
namespace {
void require(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
#ifdef _WIN32
void resources() {
    HMODULE game=LoadLibraryExW(L"bin/TitanCommand.exe",nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    require(game!=nullptr,"open executable resources");
    const auto icon=static_cast<HICON>(LoadImageW(game,MAKEINTRESOURCEW(101),IMAGE_ICON,32,32,0));
    const auto wrench=static_cast<HCURSOR>(LoadImageW(game,MAKEINTRESOURCEW(102),IMAGE_CURSOR,32,32,0));
    ICONINFO info{};
    require(icon && GetIconInfo(icon,&info) && info.fIcon,"launcher icon");
    DeleteObject(info.hbmMask);
    DeleteObject(info.hbmColor);
    require(wrench && GetIconInfo(wrench,&info) && !info.fIcon && info.xHotspot==23 && info.yHotspot==9,
            "repair cursor and hotspot");
    DeleteObject(info.hbmMask);
    DeleteObject(info.hbmColor);
    DestroyIcon(icon);
    DestroyCursor(wrench);
    FreeLibrary(game);
}
#endif
struct Scratch {
    std::filesystem::path file=std::filesystem::current_path()/("menu-"+std::to_string(tc::processId())+".txt");
    ~Scratch() {
        std::error_code ec;
        std::filesystem::remove(file,ec);
        std::filesystem::remove(std::filesystem::path(file)+=".bak",ec);
    }
};
void profileRecovery() {
    Scratch scratch;
    Profile original;
    original.file=scratch.file;
    original.plans={{"Blue crane",{}}};
    original.campaign=7;
    original.prefs.minimumScale=80;
    require(original.write(),"write profile mirror");
    Profile p;
    p.read(scratch.file);
    require(!p.readOnly && !p.recovered && p.plans==original.plans,"normal primary load");
    std::filesystem::resize_file(scratch.file,std::filesystem::file_size(scratch.file)-5);
    p.read(scratch.file);
    require(p.recovered && !p.readOnly && p.campaign==7 && p.plans==original.plans &&
            p.prefs.minimumScale==80 && p.write(),"recover truncated profile from mirror");
    p.read(scratch.file);
    require(!p.recovered && p.plans==original.plans,"next save repairs primary");
    std::ofstream(scratch.file)<<"TITAN-COMMAND 1\n";
    p.read(scratch.file);
    require(p.recovered && p.plans==original.plans,"header alone is an incomplete profile");
    std::ofstream(scratch.file)<<"TITAN-COMMAND 99\nen\n";
    p.read(scratch.file);
    require(p.readOnly && !p.write(),"protect future versions even with a readable mirror");
    std::ofstream(scratch.file)<<"bad";
    std::ofstream(std::filesystem::path(scratch.file)+=".bak")<<"bad";
    p.read(scratch.file);
    require(p.readOnly && !p.write() && std::filesystem::file_size(scratch.file)==3,
            "preserve unreadable data for manual recovery");
}
#ifdef _WIN32
void profileSharing() {
    Scratch scratch;
    Profile p;
    p.file=scratch.file;
    require(p.write(),"create profile for sharing test");
    HANDLE reader=CreateFileW(p.file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                              nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    require(reader!=INVALID_HANDLE_VALUE,"open a profile reader");
    std::jthread release([reader]{Sleep(20);CloseHandle(reader);});
    p.prefs.keys[0]='I';
    require(p.write(),"retry a briefly blocked profile replacement");
    Profile saved;
    saved.read(p.file);
    require(saved.prefs==p.prefs,"read saved binding after temporary lock");
}
#endif
void click(Client& c,int button) {
    const LayoutUI layout(c);
    auto r=layout.px(layout.box(button));
    require(r.w>0 && r.h>0 && r.x>=0 && r.y>=0 &&
            r.x+r.w<=c.camera.width && r.y+r.h<=c.camera.height,"control on screen");
    c.pointer({r.x+r.w/2,r.y+r.h/2});
    if(c.action(c.cursor)!=button) throw std::runtime_error("hit test for button "+std::to_string(button));
    c.press(0,false);
    c.release(0,false);
}
void screenshotFallback() {
    namespace fs=std::filesystem;
    struct CaptureDevice {
        fs::path last;
        DrawResult result=DrawResult::Presented;
        DrawResult draw(const Frame&,const fs::path& path) {
            last=path;
            return result;
        }
    } device;
    auto client=std::make_unique<Client>();
    auto& c=*client;
    c.audio.mute(true);
    const auto temp=fs::current_path()/("f12-"+std::to_string(processId()));
    require(fs::create_directory(temp),"unique screenshot scratch directory");
    const auto root=temp/"game",user=temp/"profile";
    c.profile.file=user/"blueprints.txt";
    ScreenshotCapture shots;
    c.screenshot=true;
    device.result=DrawResult::Skipped;
    shots.draw(c,device,root);
    require(c.screenshot && device.last.parent_path()==root/"captures","resize preserves F12");
    device.result=DrawResult::CaptureFailed;
    shots.draw(c,device,root);
    require(c.screenshot && c.notice.empty(),"read-only captures directory schedules a retry");
    device.result=DrawResult::Presented;
    shots.draw(c,device,root);
    require(!c.screenshot && c.notice=="Screenshot saved" && device.last.parent_path()==user/"captures" &&
            device.last.extension()==".png","profile fallback writes PNG");
    c.screenshot=true;
    device.result=DrawResult::CaptureFailed;
    shots.draw(c,device,root);
    require(!c.screenshot && c.notice=="Cannot save screenshot","failure in both locations ends request");
    // The top-level directory may itself be inaccessible. A path below
    // a regular file reproduces the error even under an administrator.
    Scratch blocked;
    c.profile.file=blocked.file;
    require(c.profile.write(),"create file blocking the primary folder");
    c.profile.file=user/"blueprints.txt";
    c.screenshot=true;
    device.result=DrawResult::Presented;
    ScreenshotCapture{}.draw(c,device,blocked.file);
    require(!c.screenshot && device.last.parent_path()==user/"captures","directory creation fallback");
    fs::remove(root/"captures");
    fs::remove(root);
    fs::remove(user/"captures");
    fs::remove(user);
    fs::remove(temp);
}
void pointerMotion(Client& c) {
    const auto w=c.camera.width,h=c.camera.height;
    c.camera.sidebar=300;
    movePointer(c);
    require(c.cursor.x==w*.5f && c.cursor.y==h*.5f,"cursor starts in the center of the whole display");
    movePointer(c,{4,-2},2.f);
    require(c.cursor.x==w*.5f+12 && c.cursor.y==h*.5f-6,"relative motion with backing scale and sensitivity");
#ifdef _WIN32
    static_assert(physicalKey('Z',0x15<<16)=='Y' && physicalKey('Q',0x1e<<16)=='A');
    static_assert(physicalKey(VK_RIGHT,0x14d<<16)==VK_RIGHT);
    for(int i=0;i<26;++i) require(physicalKey(0,int(letterScan[i])<<16)=='A'+i,"physical letter table");
    AbsoluteMotion tablet;
    const auto initial=c.cursor;
    tablet.sample(c,nullptr,{1024,1024},{w,h});
    require(c.cursor.x==initial.x && c.cursor.y==initial.y,"absolute input rebases at first packet");
    tablet.sample(c,nullptr,{1324,1434},{w,h});
    require(std::abs(c.cursor.x-initial.x-300*(w-1)/65535.f)<.001f &&
            std::abs(c.cursor.y-initial.y-410*(h-1)/65535.f)<.001f,
            "absolute pixels do not inherit mouse speed");
    const auto previous=c.cursor;
    tablet.sample(c,nullptr,{56150,2000},{2*w,h});
    require(c.cursor.x==previous.x && c.cursor.y==previous.y,"no jump when changing desktop extent");
#endif
    movePointer(c,{-9000,9000});
    require(c.cursor.x==0 && c.cursor.y==h-1,"clamp at lower left");
    movePointer(c,{9000,-9000});
    movePointer(c);
    require(c.cursor.x==w-1 && c.cursor.y==0,"retain upper right on recapture");
    c.camera.sidebar=0;
    c.pointer({-1,-1});
}
void voiceProfiles() {
    Scratch scratch;
    Profile saved;
    const auto load=[&](const char* record) {
        std::ofstream out(scratch.file,std::ios::binary);
        out<<"TITAN-COMMAND 1\r\nfr\r\noptions 74 31 62 45 100 1 0 57 0 150 1\r\n"
           <<record<<"2 1 1 0 0 \"Ranger\"\r\n";
        out.close();
        require(bool(out),"write old preferences");
        saved.read(scratch.file);
        require(saved.language==Language::French && saved.prefs.effects==31 && saved.prefs.music==57 &&
                saved.plans.size()==1 && saved.plans.front().name=="Ranger","keep existing language, levels and plans");
    };
    load("");
    require(saved.prefs.voices==85,"existing profiles start with German voices enabled");
    load("voices -23\r\n");
    require(saved.prefs.voices==0,"voice profile floor");
    load("voices 148\r\n");
    require(saved.prefs.voices==100,"voice profile ceiling");
    load("voices invalid\r\n");
    require(saved.prefs.voices==85,"malformed voice level defaults safely");
    load("view 0 999 1 -5 1 1 0 0\r\nkeys BBBBBBBBBBBBBBBBBBBBBB\r\n");
    require(saved.prefs.keys==battleKeys && saved.prefs.uiScale==110 && saved.prefs.fpsLimit==0 &&
            !saved.prefs.edgePan && saved.prefs.colorAssist,"discard duplicate keys and bound view preferences");
    load("keys MBGHFPKLURJNQEWASDZXCV\r\nview 0 broken\r\n");
    require(saved.prefs.keys==battleKeys && saved.prefs.edgePan,"reserved shortcuts and partial records ignored");
}
void qualityChecks(Client& c) {
    using Test=QualityTest;
    static_assert(Test::presets[1].reflections && Test::presets[1].shadows && !Test::presets[1].effects);
    const auto original=c.profile.prefs;
    const auto tick=c.battle.ticks;
    const auto menuTick=c.exhibition->battle.ticks;
    click(c,QualityStart);
    require(c.quality.running() && c.qualityScene && c.profile.prefs==original,"start isolated graphics test");
    c.advanceFrame(.1f);
    c.compose();
    require(c.battle.ticks==tick && c.exhibition->battle.ticks==menuTick,"test preserves both live worlds");
    const auto oldMenuTracks=c.menuTrails.size();
    for(int i=0;i<36;++i) c.update(1.f/tickRate);
    require(!c.qualityScene->tracks.empty() && c.menuTrails.size()==oldMenuTracks,"test owns its moving vehicle history");
    c.quality.observeLighting(true);
    c.quality.observeLighting(true);
    require(!c.quality.restart,"unchanged lighting keeps the run");
    c.quality.observeLighting(false);
    require(c.quality.restart,"RT fallback invalidates earlier passes");
    c.qualityPresented();
    require(c.qualityScene->tracks.empty() && c.qualityScene->origins.empty(),"restart discards old contact samples");
    c.qualityInterrupted();
    c.qualityPresented();
    require(c.quality.frames==0 && !c.quality.restart,"interruption does not count towards score");
    click(c,QualityCancel);
    require(!c.quality.open() && !c.qualityScene && c.profile.prefs==original,"cancel without edits");
    c.key('P',false,false);
    require(c.quality.running(),"keyboard graphics test");
    auto& test=c.quality;
    auto time=Test::Clock::time_point{};
    for(int p=0;p<Test::count;++p) {
        require(p==test.pass,"quality pass order");
        if(p) c.startQualityPass();
        c.compose();
        require(c.frame.testingQuality && (c.frame.scene.limits.z<.5f)==Test::presets[p].shadows &&
                (c.frame.scene.limits.w<.5f)==Test::presets[p].reflections,"test live graphics flags");
        for(int i=1;i<=Test::warmup+Test::samples;++i) {
            // A high average with a slow tail should lose to steady 60 Hz.
            const int us=i<=Test::warmup?100000:p==0?(i%5==0?25000:10000):p==1?16667:12000;
            time+=std::chrono::microseconds(us);
            require(test.presented(time)==(i==Test::warmup+Test::samples),"warmup and sample count");
        }
    }
    c.qualityScene.reset();
    require(test.state==Test::State::Review && test.recommended==1 && test.results[0].fps>60 &&
            test.results[0].p90==25 && c.profile.prefs==original,"recommend stable preset without saving");
    c.compose();
    require(!c.frame.testingQuality,"release resolution lock after measurement");
    click(c,QualityAccept);
    Profile saved;
    saved.read(c.profile.file);
    require(test.state==Test::State::Applied && QualitySettings::read(saved.prefs)==Test::presets[1] &&
            saved.plans==c.profile.plans,"apply settings without changing designs");
    click(c,QualityCancel);
    saved.read(c.profile.file);
    require(!test.open() && saved.prefs==original && c.profile.prefs==original,"undo saved preset");
    Preferences capped;
    capped.fpsLimit=30;
    test.begin(capped);
    test.results={Test::Result{30.,33.4},Test::Result{42.,25.},Test::Result{60.,17.}};
    require(test.target==30 && test.choose()==0,"prefer full detail at user target");
    test.results={Test::Result{15.,72.},Test::Result{20.,52.},Test::Result{19.,55.}};
    require(test.choose()==1,"choose measured fastest below target");
    test.results={Test::Result{25.55,62.09},Test::Result{27.11,68.46},Test::Result{22.03,52.25}};
    require(test.choose()==0,"avoid losing sustained frame rate for a small combined gain");
    test.results={Test::Result{25.,70.},Test::Result{25.,60.},Test::Result{25.,59.}};
    require(test.choose()==1,"prefer smoother pacing, retain detail on a near tie");
    test={};
}
void settings(Client& c) {
    click(c,FrontSettings);
    require(c.panel==Panel::Settings && c.focusMenu==0,"open settings");
    qualityChecks(c);
    const Preferences defaults{};
    auto adjusted=defaults;
    adjusted.fullscreen=false;
    adjusted.graphics=1;
#ifdef __APPLE__
    adjusted.msaa=false;
    adjusted.rayQuality=2;
    require(defaults.rayQuality==1,"balanced Metal lighting by default");
    require(defaults.mouseSpeed==150 && defaults.msaa,"default sensitivity and antialiasing");
#else
    adjusted.rt=false;
    require(defaults.mouseSpeed==150 && defaults.rt,"default sensitivity and ray tracing");
#endif
    adjusted.mouseSpeed+=10;
    adjusted.panSpeed+=10;
    adjusted.fps=true;
    adjusted.shadows=adjusted.reflections=adjusted.fullEffects=false;
    adjusted.edgePan=adjusted.subtitles=false;
    adjusted.colorAssist=true;
    adjusted.uiScale=110;
    adjusted.fpsLimit=30;
    adjusted.minimumScale=70;
    adjusted.master+=10;
    adjusted.effects+=10;
    adjusted.voices+=10;
    adjusted.interfaceLevel+=10;
    adjusted.ambience+=10;
    adjusted.music+=10;
    const auto next=Language(1);
    auto key=[&](int k){ c.key(k,false,false); };
    key(VK_UP);
    require(c.focusMenu==optionCount-1,"up wraps to last setting");
    key(VK_DOWN);
    for(int i=0;i<optionCount;++i) {
        require(c.focusMenu==i,"keyboard row");
        key(VK_RIGHT);
        key(VK_DOWN);
    }
    require(c.focusMenu==0 && c.profile.prefs==adjusted && c.reportFPS && c.profile.language==next,
            "keyboard changes all preferences");
    Profile saved;
    saved.read(c.profile.file);
    require(saved.prefs==adjusted && saved.language==next && saved.plans==c.profile.plans,
            "save all options without losing blueprints");
    const wchar_t* args[]={L"TitanCommand",L"--windowed"};
    auto normal=parseOptions(1,args);
    normal.applyOverrides(saved);
    auto restarted=adjusted;
    restarted.fullscreen=true;
    require(normal.menu && saved.prefs==restarted && saved.language==next && saved.plans==c.profile.plans,
            "regular launch resets only the saved windowed mode");
    auto windowed=parseOptions(2,args);
    windowed.applyOverrides(saved);
    require(windowed.menu && saved.prefs==adjusted,"explicit windowed launch");
    for(int i=0;i<optionCount;++i) click(c,OptionLeft+i);
    require(c.profile.prefs==defaults && c.profile.language==Language::English && !c.reportFPS,"mouse decreases");
    for(int i=0;i<optionCount;++i) click(c,OptionRight+i);
    require(c.profile.prefs==adjusted && c.profile.language==next && c.reportFPS,"mouse increases");
    for(int i=optionCount-1;i>=0;--i) {
        key(VK_LEFT);
        key(VK_UP);
    }
    require(c.profile.prefs==defaults && c.profile.language==Language::English,"keyboard decreases");
    for(int i=1;i<=graphicsCount;++i) {
        click(c,OptionRight+2);
        saved.read(c.profile.file);
        require(saved.prefs.graphics==i%graphicsCount,"all renderer presets selectable and saved");
    }
#ifdef __APPLE__
    click(c,OptionLeft+int(OptRays));
    saved.read(c.profile.file);
    require(saved.prefs.rayQuality==0 && saved.prefs.msaa,"disable ray tracing independently of MSAA");
    click(c,OptionRight+int(OptRays));
#endif
    for(int i=0;i<18;i++) click(c,OptionRight+int(OptMouse));
    require(c.profile.prefs.mouseSpeed==300,"mouse speed ceiling");
    for(int i=0;i<28;i++) click(c,OptionLeft+int(OptMouse));
    require(c.profile.prefs.mouseSpeed==50,"mouse speed floor");
    for(int i=0;i<10;++i) click(c,OptionLeft+int(OptVoices));
    saved.read(c.profile.file);
    require(saved.prefs.voices==0 && saved.prefs.effects==defaults.effects &&
            saved.prefs.interfaceLevel==defaults.interfaceLevel,"mute voices independently");
    for(int i=0;i<11;++i) click(c,OptionRight+int(OptVoices));
    require(c.profile.prefs.voices==100,"voice level ceiling");
    click(c,OptionKeys);
    require(c.bindingPage,"open battle shortcuts");
    click(c,BindingFirst);
    key('B');
    require(c.bindingConflict==1 && c.profile.prefs.keys==battleKeys,"duplicate requires explicit swap");
    c.compose();
    key(VK_RETURN);
    require(c.profile.prefs.keyFor('T')=='B' && c.profile.prefs.keyFor('B')=='T' &&
            c.bindingHint("T + LMB")=="B + LMB","confirmed swap and help text");
    click(c,BindingFirst);
    key('I');
    saved.read(c.profile.file);
    require(saved.prefs.keyFor('T')=='I' && saved.prefs.actionFor('I')=='T' &&
            !saved.prefs.actionFor('B') && saved.prefs==c.profile.prefs,"rebind and persist an unused letter");
    click(c,BindingFirst+bindingCount-1);
    key('M');
    require(c.bindingEdit>=0 && !c.muted,"reserved mute key stays reserved");
    key(VK_ESCAPE);
    require(c.bindingPage && c.bindingEdit<0,"escape cancels capture");
    click(c,OptionsReset);
    require(c.profile.prefs.keys==battleKeys && c.profile.prefs.voices==100,"reset only battle shortcuts");
    key(VK_TAB);
    require(!c.bindingPage,"back to options");
    click(c,OptionLeft+int(OptFPS));
    click(c,OptionLeft+int(OptBattle));
    click(c,OptionsReset);
    saved.read(c.profile.file);
    require(c.profile.prefs==defaults && saved.prefs==defaults && saved.plans==c.profile.plans,"restore defaults");
    key(VK_ESCAPE);
    require(c.panel==Panel::Main && c.mainBackground,"settings back to main");
}
void play(int width,int height) {
    std::cout<<width<<'x'<<height<<'\n';
    Scratch scratch;
    auto client=std::make_unique<Client>();
    auto& c=*client;
    c.audio.mute(true);
    c.camera.width=float(width);
    c.camera.height=float(height);
    pointerMotion(c);
    c.profile.file=scratch.file;
    c.profile.plans={{"Ranger",{2,1,1,0,0}}};
    c.reset(Arena::Pier);
    c.goHome(false);
    require(c.mainBackground && !c.canContinue && !c.playing(),"fresh launch");
    // Switching to the keyboard with the mouse still on a different row
    // must move the visible selection and the Enter action together.
    const LayoutUI main(c);
    auto point=main.px(main.box(FrontCampaign));
    c.pointer({point.x+point.w*.5f,point.y+point.h*.5f});
    require(FrontBattle+c.focusMenu==FrontCampaign,"hover takes menu focus");
    c.key(VK_DOWN,false,false);
    c.pointer(c.cursor);
    require(FrontBattle+c.focusMenu==FrontWorkshop,"stationary cursor preserves keyboard focus");
    c.hud.vertices=&c.frame.overlay;
    c.frame.overlay.clear();
    c.drawFront();
    const auto focused=main.px(main.box(FrontWorkshop));
    require(hasFinish(c,focused,coverArt::Lit),"focused row is visible");
    const auto battleButton=main.px(main.box(FrontBattle));
    c.pointer({battleButton.x+20,battleButton.y+20});
    c.press(0,false);
    c.compose();
    require(c.panel==Panel::Main && hasFinish(c,battleButton,coverArt::Down),"held button sinks before navigation");
    c.pointer({2,2});
    c.release(0,false);
    require(c.panel==Panel::Main,"release outside cancels menu action");
    c.pointer({focused.x+20,focused.y+20});
    c.key(VK_RETURN,false,false);
    require(c.panel==Panel::Workshop,"Enter opens highlighted item");
    click(c,Back);
    click(c,FrontWorkshop);
    require(c.panel==Panel::Workshop,"main workshop");
    c.compose();
    const auto normal=c.frame.overlay.size();
    c.battle.defeated[0]=true;
    c.compose();
    require(normal && c.frame.overlay.size()==normal && c.battle.defeated[0],
            "home workshop locks are independent of defeat");
    c.battle.defeated[0]=false;
    click(c,Back);
    require(c.panel==Panel::Main,"leave workshop");
    click(c,FrontHelp);
    require(c.panel==Panel::Help,"main help");
    click(c,Resume);
    require(c.panel==Panel::Main,"leave help");
    settings(c);
    c.key(VK_F2,false,false);
    require(c.panel==Panel::Maps,"open skirmish");
    click(c,CancelMatch);
    require(c.panel==Panel::Main,"cancel skirmish");
    click(c,FrontBattle);
    click(c,Change+int(Arena::Polar));
    for(int i=0;i<formationCount;i++) {
        click(c,Preset+i);
        const auto expected=formation(i);
        require(c.setup.players==expected.players && c.setup.alliance==expected.alliance,"team preset");
    }
    require(c.setup.players==maxPlayers,"eight slots");
    auto expected=c.setup;
    constexpr int levels=int(Difficulty::Count);
    for(int i=1;i<maxPlayers;++i) {
        require(expected.difficulty[i]==Difficulty::Normal,"default difficulty");
        for(int n=0;n<i%levels+1;++n) click(c,SkillChoice+i);
        for(int n=0;n<i%4+1;++n) click(c,StyleChoice+i);
        expected.difficulty[i]=Difficulty((int(Difficulty::Normal)+i%levels+1)%levels);
        expected.tactic[i]=Tactic((i%4+1)%4);
        require(c.setup.difficulty==expected.difficulty && c.setup.tactic==expected.tactic,"individual AI settings");
    }
    click(c,StartMatch);
    auto& b=c.battle;
    require(!c.mainBackground && c.panel==Panel::None && b.arena==Arena::Polar &&
            b.settings.players==maxPlayers && b.settings.difficulty==expected.difficulty &&
            b.settings.tactic==expected.tactic,"match inherits AI settings");
    if(c.staging) click(c,Begin);
    require(c.playing(),"start playing");
    c.tick();
    c.pointer({0,0});
    require(edgeScroll(c).x<0 && edgeScroll(c).y<0,"scrolling active at screen corner");
    auto& prefs=c.profile.prefs;
    prefs.edgePan=false;
    require(edgeScroll(c).x==0 && edgeScroll(c).y==0,"edge scrolling disabled");
    const auto normalScale=c.scale(),ppm=c.camera.ppm();
    prefs.uiScale=110;
    require(c.scale()>normalScale && c.camera.ppm()==ppm,"HUD scale leaves projection unchanged");
    for(auto tab:{Tab::Base,Tab::Defense,Tab::Vehicles,Tab::Infantry,Tab::Designs,Tab::Air,Tab::Naval}) {
        c.tab=tab;
        const LayoutUI layout(c);
        auto r=layout.box(Card+cardCount(tab)-1);
        require(r.y+r.h<layout.box(Workshop).y,"large catalog leaves room for Workshop");
    }
    c.tab=Tab::Base;
    prefs.shadows=prefs.reflections=prefs.fullEffects=false;
    prefs.colorAssist=true;
    c.compose();
    require(c.frame.scene.limits.z>0 && c.frame.scene.limits.w>0 && c.frame.scene.limits.x<=reducedLamps &&
            c.frame.scene.paint[0].hull.z>c.frame.scene.paint[0].hull.x,"reduced rendering and contrast paint");
    prefs=Preferences{};
    prefs.keys[2]='I';
    c.selected.clear();
    c.key('G',false,false);
    require(c.selected.empty(),"old shortcut removed");
    c.key('I',false,false);
    require(!c.selected.empty(),"new select-all shortcut");
    prefs.keys=battleKeys;
    const auto army=c.selected;
    const auto ticks=b.ticks;
    require(ticks>0 && !army.empty(),"live match");
    click(c,Pause);
    click(c,OpenSettings);
    require(c.panel==Panel::Settings && !c.playing(),"pause settings");
    click(c,OptionsBack);
    require(c.panel==Panel::Pause,"settings back to pause");
    click(c,ReturnHome);
    require(c.panel==Panel::Main && c.canContinue && !c.playing(),"suspended match");
    click(c,FrontResume);
    require(c.playing() && !c.mainBackground && b.ticks==ticks && c.selected==army &&
            b.arena==Arena::Polar && b.settings.tactic==expected.tactic,"resume same match");
    c.tick();
    require(b.ticks>ticks,"match advances after resume");
}
}
int main() try {
#ifdef _WIN32
    resources();
    profileSharing();
#endif
    profileRecovery();
    screenshotFallback();
    voiceProfiles();
    play(960,540);
    play(1920,1080);
    play(3440,1369);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"Menu test failed: "<<e.what()<<'\n';
    return 1;
}
