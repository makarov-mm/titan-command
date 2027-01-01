#ifdef _WIN32
#include <windows.h>
#else
#include "launch.hpp"
#endif
#include "graphics.hpp"
#include "recovery.hpp"
#include "adaptive.hpp"
#include "pointer.hpp"
#include <iostream>
#include <stdexcept>
using namespace tc;
namespace {
void require(bool valid,const char* why) {if(!valid)throw std::runtime_error(why);}
void selection() {
#ifdef __APPLE__
    const wchar_t* args[]={L"game",L"--metal",L"--rt",L"full",L"--windowed"};
    auto options=parseOptions(5,args);
    require(options.graphics.api==Api::Metal && options.graphics.rt && options.graphics.fullRT &&
            options.windowed,"Metal full resolution in a window");
    const wchar_t* raster[]={L"game",L"--opengl",L"--rt",L"off"};
    options=parseOptions(4,raster);
    require(options.graphics.api==Api::OpenGL && !options.graphics.rt,"OpenGL raster");
    const wchar_t* switches[]={L"--infantry",L"--vehicles",L"--naval",L"--air",L"--units"};
    const Tab expected[]={Tab::Infantry,Tab::Vehicles,Tab::Naval,Tab::Air,Tab::Vehicles};
    for(size_t i=0;i<std::size(switches);++i) {
        const wchar_t* launch[]={L"game",switches[i]};
        require(parseOptions(2,launch).tab==expected[i],"production tab command line");
    }
    options=parseOptions(1,args);
    require(options.graphics.api==Api::Auto && options.graphics.rt && !options.graphics.fullRT &&
            !options.windowed,"automatic fullscreen with balanced rays");
#else
    require(compatibilityGpu("AMD Radeon(TM) Vega 3 Graphics",0x1002,4096),"Vega 3 before VRAM heuristics");
    require(compatibilityGpu("AMD Radeon(TM) 610M",0x1002,512),"low memory 610M");
    require(compatibilityGpu("Intel(R) UHD Graphics",0x8086,4096),"shared integrated graphics");
    require(!compatibilityGpu("NVIDIA GeForce RTX 4060 Laptop GPU",0x10de,7956),"discrete path");
    Graphics request{};
    require(request.rt,"automatic startup requests ray tracing");
    constexpr Api expected[]={Api::Auto,Api::Safe,Api::Safe,Api::Vulkan,Api::DX12,Api::OpenGL,Api::Warp};
    for(int i=0;i<int(std::size(expected));++i) {
        applyPreset(request,i);
        require(request.api==expected[i] && request.lite==(i==2),"preset clears stale Lite flag");
    }
    const std::vector<Api> safe{Api::DX11,Api::Warp}, full{Api::Vulkan,Api::DX11,Api::Warp};
    require(sequence(Api::Auto,false)==full && sequence(Api::Auto,true)==safe,"ordered fallback");
    require(sequence(Api::Safe,false)==safe && sequence(Api::Safe,true)==safe,"Safe bypasses Vulkan on both GPU tiers");
    for(auto api:{Api::DX11,Api::Warp,Api::Vulkan,Api::DX12,Api::OpenGL})
        require(sequence(api,false)==std::vector{api} && sequence(api,true)==std::vector{api},"forced backend isolation");
    require(sequence(Api::Auto,compatibilityGpu("AMD Radeon(TM) Vega 3 Graphics",0x1002,4096))==safe,
            "Vega 3 starts with hardware DX11 and retains WARP");
#endif
}
void recovery() {
    AdaptiveResolution scale;
    scale.reset(1920,1080);
    scale.setMinimum(40);
    require(scale.world().width==1491 && scale.world().height==839 && scale.shadow()==3072,"initial RT budget");
    require(!scale.sample(50.) && !scale.sample(35.) && scale.sample(28.),"three GPU misses reduce scale");
    require(scale.world().width==1067 && scale.shadow()==1536,"severe overload drops two levels");
    for(int i=0;i<6;++i) scale.sample(20.);
    require(scale.world().width==960 && scale.world().height==540,"minimum pixel budget");
    for(int i=0;i<89;++i) require(!scale.sample(8.),"raise quality only after sustained headroom");
    require(scale.sample(8.) && scale.world().width==1067,"recover one level at a time");
    scale.reset(800,600);
    for(int i=0;i<100;++i) require(!scale.sample(8.),"no supersampling or redundant resize");
    require(scale.world().width==800 && scale.world().height==600 && scale.shadow()==3072,"native after resize");
    scale.setMinimum(60);
    scale.reset(3440,1440);
    for(int i=0;i<100;++i) scale.sample(28.);
    require(scale.world().width==2064 && scale.world().height==864,"ultrawide protects fine detail");
    require(scale.setMinimum(100) && scale.world().width==3440,"native RT scale applies in place");
    scale.setMinimum(60);
    scale.reset(1920,1080);
    for(int i=0;i<90;++i) scale.sample(i%24==23?29.:12.);
    require(scale.world().width==1491,"isolated stalls do not force a downshift");
    Graphics cfg;
#ifdef __APPLE__
    cfg.api=Api::Metal;
    cfg.fullRT=true;
#else
    cfg.api=Api::Vulkan;
    cfg.adapter=2;
    cfg.luidLow=42;
    for(auto hr:{DXGI_ERROR_DEVICE_REMOVED,DXGI_ERROR_DEVICE_RESET,DXGI_ERROR_DEVICE_HUNG,
                 DXGI_ERROR_DRIVER_INTERNAL_ERROR})
        require(dxgiDeviceLost(hr),"recognized DXGI removal status");
    for(auto hr:{S_OK,E_INVALIDARG,E_OUTOFMEMORY,DXGI_ERROR_INVALID_CALL,DXGI_ERROR_WAIT_TIMEOUT})
        require(!dxgiDeviceLost(hr),"ordinary failures and timeouts are not device removal");
#endif
    const auto path=recoveryPath(cfg,true);
    require(path[0].api==cfg.api && path[0].rt && path[1].api==cfg.api && path[1].lite && !path[1].rt,
            "retry current graphics then drop optional features");
    require(recoveryPath(cfg,false).size()==2 && recoveryPath(path[1],false).size()==1,
            "forced API never switches renderer or retries an identical reduced configuration");
#ifdef __APPLE__
    require(path.size()==3 && path[2].api==Api::OpenGL && !path[1].fullRT && !path[2].fullRT,
            "Metal loss falls back to OpenGL");
#else
    require(path.size()==4 && path[2].api==Api::DX11 && path[2].adapter<0 && !path[2].luidLow &&
            path[3].api==Api::Warp && recoveryPath(path[3],true).size()==1,
            "forget missing hardware on fallback and stop at WARP");
#endif
    struct Game {
        struct Sheet { Atlas makeAtlas() {return {};} } hud;
        bool software{};
        int uploads{},interrupts{};
        void reloadScene() {++uploads;}
        void qualityInterrupted() {++interrupts;}
    } game;
    struct Display {
        std::vector<Graphics> attempts;
        std::string gpuName() const {return "test device";}
        void recreate(NativeWindow,const std::filesystem::path&,const Atlas&,Graphics request) {
            attempts.push_back(request);
        }
    } display;
    LiveRecovery live(cfg,1,true);
    int composed=0;
    const auto draw=[&](auto present) {
        return live.draw(game,display,nullptr,{},[&]{++composed;},present);
    };
    const auto good=[] {return DrawResult::Presented;};
    draw([] {return DrawResult::Skipped;});
    draw(good);
    require(display.attempts.empty(),"injection counts only presented frames");
    draw(good);
    require(game.interrupts==1 && game.uploads==1 && composed==1 && display.attempts.size()==1,
            "recreate, reupload and compose once on injected loss");
    bool unrelated=false;
    try {draw([]()->DrawResult {throw std::runtime_error("unrelated failure");});}
    catch(const std::runtime_error&) {unrelated=true;}
    require(unrelated && display.attempts.size()==1,"unrelated draw failure propagates");
    const auto loseOnce=[first=true]() mutable {
        if(first) {first=false;throw DeviceLost("repeat loss");}
        return DrawResult::Presented;
    };
    draw(loseOnce);
    require(display.attempts.back().lite && !display.attempts.back().rt,"early loss advances retry budget");
    for(int i=1;i<120;++i) draw(good);
    draw(loseOnce);
    require(display.attempts.back().api==cfg.api && display.attempts.back().lite,
            "a stable period restores the budget on the working configuration");
    bool stopped=false;
    try {draw([]()->DrawResult {throw DeviceLost("persistent loss");});}
    catch(const std::runtime_error&) {stopped=true;}
    require(stopped && display.attempts.size()==path.size()+1,"persistent loss has bounded retries");
}
void mouse() {
    auto ptr=std::make_unique<Client>();
    auto& c=*ptr;
    c.audio.mute(true);
    require(c.profile.prefs.fullscreen,"fullscreen by default");
#ifdef _WIN32
    for(RECT screen:{RECT{0,0,3440,1440},RECT{-1921,0,0,1081},RECT{120,-1080,2040,0}}) {
        const RECT clip=centerPixel(screen);
        require(clip.right==clip.left+1 && clip.bottom==clip.top+1 &&
                clip.left-screen.left==(screen.right-screen.left)/2 &&
                clip.top-screen.top==(screen.bottom-screen.top)/2,"single center pixel on any monitor");
    }
#endif
    for(Vec2 size:{Vec2{960,540},Vec2{1920,1080},Vec2{3440,1369}}) {
        c.camera.resize(size.x,size.y);
        auto edge=[&](float x,float y){c.pointer({x,y});return edgeScroll(c);};
        require(edge(0,200).x==-1 && edge(size.x-1,200).x==1,"left/right");
        require(edge(200,0).y==-1 && edge(200,size.y-1).y==1,"top/bottom");
        require(!length(edge(-1,-1)) && !length(edge(size.x/2,size.y/2)),"outside and center");
        c.panel=Panel::Main;
        require(!length(edge(0,0)),"menu suppresses panning");
        c.panel=Panel::None;
        c.dragging=true;
        require(!length(edge(0,0)),"selection rectangle suppresses panning");
        c.dragging=false;
        c.hud.vertices=&c.frame.overlay;
        for(int i=0;i<3;i++) {
            c.targeting=i==1;
            c.tool=i==2?RepairTool:None;
            c.frame.overlay.clear(); drawPointer(c);
            require(!c.frame.overlay.empty(),"fullscreen software cursor");
        }
    }
}
void exhibition() {
    for(int i=0;i<arenaCount;i++) {
        Exhibition show{Arena(i)};
        int action=0,shots=0,casualties=0,central=0;
        constexpr int seconds=90;
        for(int t=0;t<seconds*10;t++) {
            show.advance(.1f);
            const auto& b=show.battle;
            require(b.winner==-1 && b.count(0)>0 && b.count(1)>0 && b.units.size()<=54,"no title victory or runaway spawning");
            bool busy=false;
            for(const auto& e:b.effects) {
                if(e.kind==Fx::Spawn) continue;
                if(e.kind==Fx::Wreck) {++casualties; continue;}
                ++shots;
                if(length(e.to-show.focus)<86) {++central;busy=true;}
            }
            action+=int(busy);
        }
        std::cout<<"Sector "<<i<<" reinforcements "<<show.serial[0]-24<<"/"<<show.serial[1]-24
            <<", central fighting "<<action/10.f<<" s, central effects "<<100*central/std::max(1,shots)<<"%\n";
        require(action>seconds*4 && shots && central>.75f*shots && casualties>0,"continuous fighting near the center");
        require(show.serial[0]>35 && show.serial[1]>35,"reinforcements on both sides");
    }
}
}
int main() try {selection();recovery();mouse();exhibition();}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
