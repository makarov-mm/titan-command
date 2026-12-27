#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <shellapi.h>
#include <chrono>
#include <fstream>
#include <optional>
#include <memory>
#include <type_traits>
#include "layout_ui.hpp"
#include <format>
#include <psapi.h>
#include "graphics.hpp"
#include "pointer.hpp"

namespace {
using namespace tc;
namespace fs = std::filesystem;
struct Options {
    fs::path capture;
    Graphics graphics;
    int benchmark=0;
    bool simulate=false,explicitRT=false,explicitAPI=false,windowed=false;
    Arena arena=Arena::Pier;
    Skirmish match{};
    int ticks=0, turn=-1, smoke=0, width=1600, height=900;
    bool demo=false, clean=false, maps=false, help=false, workshop=false;
    std::optional<Language> language;
    Tab tab=Tab::Base;
    std::optional<Vec3> focus;
    bool shipyard=false, menu=false, options=false;
};
Options arguments() {
    int count{};
    std::unique_ptr<LPWSTR[],decltype(&LocalFree)> argv(CommandLineToArgvW(GetCommandLineW(),&count),LocalFree);
    if(!argv) throw std::runtime_error("Cannot read command line.");
    Options options;
    bool launchMatch=false;
    for(int i=1;i<count;++i) {
        std::wstring arg=argv[i];
        auto next=[&](){
            if(++i>=count) throw std::runtime_error("Missing option value.");
            return std::wstring(argv[i]);
        };
        if(arg==L"--dx11" || arg==L"--warp" || arg==L"--dx12" || arg==L"--vulkan" ||
           arg==L"--opengl" || arg==L"--safe" || arg==L"--auto") {
            options.explicitAPI=true;
            options.graphics.api=arg==L"--dx11"?Api::DX11:arg==L"--warp"?Api::Warp:arg==L"--dx12"?Api::DX12:
                arg==L"--vulkan"?Api::Vulkan:arg==L"--opengl"?Api::OpenGL:arg==L"--safe"?Api::Safe:Api::Auto;
            continue;
        }
        if(arg==L"--lite") {options.graphics.lite=true;continue;}
        if(arg==L"--windowed") {options.windowed=true;continue;}
        if(arg==L"--adapter") {
            if((options.graphics.adapter=std::stoi(next()))<0) throw std::runtime_error("Adapter indices start at zero.");
            continue;
        }
        if(arg==L"--rt") {
            auto value=next();
            if(value!=L"on" && value!=L"off") throw std::runtime_error("Expected --rt on or off.");
            options.explicitRT=true;
            options.graphics.rt=value==L"on";
            continue;
        }
        if(arg==L"--simulate-gpu-failure") {options.simulate=true;continue;}
        if(arg==L"--benchmark") {
            options.benchmark=std::clamp(std::stoi(next()),5,3600);
            options.smoke=options.benchmark+5;
            continue;
        }
        if(arg!=L"--width" && arg!=L"--height" && arg!=L"--lang" && arg!=L"--menu" && arg!=L"--options")
            launchMatch=true;
        if(arg==L"--menu") options.menu=true;
        else if(arg==L"--options") options.menu=options.options=true;
        else if(arg==L"--capture") options.capture=next();
        else if(arg==L"--demo") options.demo=true;
        else if(arg==L"--players") options.match=preset(std::stoi(next()));
        else if(arg==L"--teams" || arg==L"--colors") {
            const auto digits=next();
            const auto size=int(digits.size());
            if(size<2 || size>maxPlayers) throw std::runtime_error("Specify 2 to 8 seats.");
            if(arg==L"--teams") options.match.players=size;
            else if(options.match.players!=size) throw std::runtime_error("Specify a color for every player.");
            auto& out=arg==L"--teams" ? options.match.alliance : options.match.colors;
            for(int j=0;j<size;++j) {
                if(digits[j]<L'1' || digits[j]>L'8') throw std::runtime_error("Expected slot digits 1 to 8.");
                out[j]=int(digits[j]-L'1');
            }
        }
        else if(arg==L"--clean") options.clean=true;
        else if(arg==L"--workshop") options.workshop=true;
        else if(arg==L"--shipyard") options.shipyard=true;
        else if(arg==L"--focus") {
            const float x=std::stof(next()),z=std::stof(next());
            if(!std::isfinite(x) || !std::isfinite(z)) throw std::runtime_error("Invalid map coordinates.");
            options.focus=Vec3{x,0,z};
        }
        else if(arg==L"--units") options.tab=Tab::Units;
        else if(arg==L"--defense") options.tab=Tab::Defense;
        else if(arg==L"--designs") options.tab=Tab::Designs;
        else if(arg==L"--lang") {
            auto language=next();
            for(int j=0;j<int(Language::Count);++j)
                if(language==fs::path(localeCodes[j]).wstring()) options.language=Language(j);
            if(!options.language) throw std::runtime_error("Unknown language code.");
        }
        else if(arg==L"--maps") options.maps=true;
        else if(arg==L"--help") options.help=true;
        else if(arg==L"--ticks") options.ticks=std::clamp(std::stoi(next()),0,36000);
        else if(arg==L"--turn") options.turn=std::stoi(next())&3;
        else if(arg==L"--width") options.width=std::clamp(std::stoi(next()),960,4096);
        else if(arg==L"--height") options.height=std::clamp(std::stoi(next()),540,2160);
        else if(arg==L"--smoke") options.smoke=std::max(1,std::stoi(next()));
        else if(arg==L"--arena") {
            auto code=next();
            int a=0;
            while(a<arenaCount && fs::path(arenaCodes[a]).wstring()!=code) ++a;
            if(a==arenaCount) throw std::runtime_error("Unknown arena code.");
            options.arena=Arena(a);
        } else throw std::runtime_error("Unknown command-line argument.");
    }
    if(!launchMatch) options.menu=true;
    if(!options.match.valid()) throw std::runtime_error("Choose distinct colors and at least two opposing sides.");
    return options;
}
bool down(int key) { return (GetAsyncKeyState(key)&0x8000)!=0; }
HCURSOR gameCursor(const Client& c) {
    static HCURSOR wrench=LoadCursorW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(102));
    if(c.panel==Panel::None && c.tool==RepairTool && wrench) return wrench;
    return LoadCursorW(nullptr,c.panel==Panel::None && c.targeting?IDC_CROSS:IDC_ARROW);
}
struct DisplayMode {
    bool fullscreen=false;
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    void apply(HWND wnd,bool request) {
        if(request==fullscreen) return;
        if(request) {
            MONITORINFO m{sizeof(MONITORINFO)};
            if(!GetMonitorInfoW(MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST),&m) ||
               !GetWindowPlacement(wnd,&saved)) return;
            SetWindowLongPtrW(wnd,GWL_STYLE,GetWindowLongPtrW(wnd,GWL_STYLE)&~LONG_PTR(WS_OVERLAPPEDWINDOW));
            SetWindowPos(wnd,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,
                         m.rcMonitor.bottom-m.rcMonitor.top,SWP_FRAMECHANGED|SWP_NOOWNERZORDER);
        } else {
            SetWindowLongPtrW(wnd,GWL_STYLE,GetWindowLongPtrW(wnd,GWL_STYLE)|WS_OVERLAPPEDWINDOW);
            SetWindowPlacement(wnd,&saved);
            SetWindowPos(wnd,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER);
        }
        fullscreen=request;
    }
};
struct WindowState {
    Client* client{};
    PointerLock pointer;
};
LRESULT CALLBACK procedure(HWND wnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto* state=reinterpret_cast<WindowState*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
    auto* c=state?state->client:nullptr;
    if(msg==WM_CLOSE) { if(c) c->quit=true; return 0; }
    if(msg==WM_GETMINMAXINFO) {
        auto& m=*reinterpret_cast<MINMAXINFO*>(lp);
        m.ptMinTrackSize={976,595};
        return 0;
    }
    if(!c) return DefWindowProcW(wnd,msg,wp,lp);
    auto& mouse=state->pointer;
    auto point=[&](){ if(!mouse.locked()) c->pointer({float(GET_X_LPARAM(lp)),float(GET_Y_LPARAM(lp))}); };
    switch(msg) {
        case WM_INPUT:
            mouse.motion(reinterpret_cast<HRAWINPUT>(lp),*c);
            break; // Let DefWindowProc release the raw input packet.
        case WM_ACTIVATEAPP:
            if(!wp) mouse.release();
            break;
        case WM_SIZE:
            if(wp==SIZE_MINIMIZED) mouse.release();
            break;
        case WM_SETCURSOR:
            if(LOWORD(lp)==HTCLIENT) { SetCursor(mouse.locked()?nullptr:gameCursor(*c));return TRUE; }
            break;
        case WM_MOUSELEAVE:
            if(!mouse.locked() && GetCapture()!=wnd) c->pointer({-1,-1});
            return 0;
        case WM_KILLFOCUS:
            mouse.release();
            c->cancelDrag();
            if(c->playing() && !c->battle.autoplay[0]) c->panel=Panel::Pause;
            return 0;
        case WM_CAPTURECHANGED: c->cancelDrag(); return 0;
        case WM_KEYDOWN:
            if(!(lp&(1LL<<30))) c->key(int(wp),down(VK_CONTROL),down(VK_SHIFT));
            return 0;
        case WM_CHAR: c->character(wchar_t(wp)); return 0;
        case WM_MOUSEMOVE: {
            if(mouse.locked()) return 0;
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,wnd,0};
            TrackMouseEvent(&track);
            point();
            return 0;
        }
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
            point();
            SetCapture(wnd);
            c->press(msg==WM_LBUTTONDOWN?0:msg==WM_RBUTTONDOWN?1:2, (wp&MK_SHIFT)!=0, (wp&MK_CONTROL)!=0);
            return 0;
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
            point();
            c->release(msg==WM_LBUTTONUP?0:msg==WM_RBUTTONUP?1:2,(wp&MK_SHIFT)!=0);
            if(!(wp&(MK_LBUTTON|MK_MBUTTON|MK_RBUTTON))) ReleaseCapture();
            return 0;
    }
    return DefWindowProcW(wnd,msg,wp,lp);
}

HWND createWindow(HINSTANCE inst,const Options& options) {
    WNDCLASSW cls{};
    cls.style=CS_OWNDC;
    cls.hInstance=inst;
    cls.lpszClassName=L"TitanCommand";
    cls.lpfnWndProc=procedure;
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    cls.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(101));
    if(!RegisterClassW(&cls) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Window class registration failed.");
    RECT desk{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&desk,0);
    int w=options.benchmark?options.width:std::min(options.width,int(desk.right-desk.left)-32);
    int h=options.benchmark?options.height:std::min(options.height,int(desk.bottom-desk.top)-65);
    RECT r{0,0,w,h};
    const DWORD style=options.benchmark?WS_POPUP:WS_OVERLAPPEDWINDOW;
    AdjustWindowRect(&r,style,FALSE);
    auto hwnd=CreateWindowW(cls.lpszClassName,L"Titan Command",style,
        (desk.left+desk.right-w)/2,(desk.top+desk.bottom-h-40)/2,r.right-r.left,r.bottom-r.top,
        nullptr,nullptr,inst,nullptr);
    if(!hwnd) throw std::runtime_error("Window creation failed.");
    auto smallIcon=LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),
                          GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    SendMessageW(hwnd,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(smallIcon));
    return hwnd;
}

int run(HINSTANCE inst,const Options& opts,const fs::path& root) {
    using Clock=std::chrono::steady_clock;
    const bool offscreen=!opts.capture.empty();
    auto client=std::make_unique<Client>();
    // Keep the native window alive until the Vulkan surface has been released.
    const auto releaseWindow=[](HWND window) {
        SetWindowLongPtrW(window,GWLP_USERDATA,0);
        DestroyWindow(window);
    };
    std::unique_ptr<std::remove_pointer_t<HWND>,decltype(releaseWindow)>
        window(offscreen?nullptr:createWindow(inst,opts),releaseWindow);
    const auto wnd=window.get();
    auto& c=*client;
    gpuLog("Building HUD atlas");
    Renderer renderer(wnd,root,c.hud.makeAtlas(root),opts.graphics);
    c.renderer=&renderer;
    if(!opts.smoke && !offscreen) c.profile.read(Profile::defaultPath());
    if(opts.windowed) c.profile.prefs.fullscreen=false;
    if(opts.language) c.profile.language=*opts.language;
    c.audio.mute(offscreen || opts.smoke);
    c.applyPreferences();
    if(!offscreen && !opts.smoke) c.audio.theme(root/"assets"/"command.pcm");
    c.camera.width=float(opts.width);
    c.camera.height=float(opts.height);
    gpuLog("Building arena and models");
    c.reset(opts.arena,opts.demo,opts.match);
    if(opts.turn>=0) c.camera.turn=opts.turn;
    c.hideUI=opts.clean;
    c.tab=opts.tab;
    c.camera.sidebar=c.hideUI?0:330*c.scale();
    if(opts.ticks>0 && !opts.menu) {
        c.staging=false;
        for(int i=0;i<opts.ticks && c.battle.winner<0;++i) c.stepWorld();
        if(c.battle.winner>=0) c.panel=Panel::Result;
    }
    if(opts.shipyard && c.panel==Panel::None) {
        // Only the explicit shoreline preview advances a fresh opening.
        if(offscreen && !opts.ticks && c.battle.berths().empty()) {
            const float side=titan::coasts[int(c.battle.arena)].side;
            if(c.battle.build(Structure::Factory,c.battle.bases[0]+Vec3{40*side,0,0}))
                for(int i=0;i<14*tickRate;++i) c.stepWorld();
        }
        c.tab=Tab::Base;
        c.activate(Card+int(Structure::Shipyard));
    }
    if(opts.focus) c.camera.center(onGround(opts.arena,*opts.focus));
    if(offscreen && opts.shipyard && !c.berths.empty())
        c.pointer(c.camera.screen(c.berths.front()));
    if(opts.workshop) c.openWorkshop();
    if(opts.maps) c.panel=Panel::Maps;
    if(opts.help) c.panel=Panel::Help;
    if(opts.menu) {
        c.goHome(false);
        for(int i=0;i<opts.ticks;++i) c.update(1.f/tickRate);
    }
    c.software=opts.graphics.api==Api::Warp;
    if(opts.menu && opts.maps) c.togglePanel(Panel::Maps);
    if(opts.options) c.showSettings();
    if(offscreen) {
        c.compose();
        if(renderer.draw(c.frame,opts.capture)!=DrawResult::Presented)
            throw std::runtime_error("Image capture failed.");
        return 0;
    }
    WindowState state{&c,{}};
    SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&state));
    struct Disconnect {
        HWND handle;
        ~Disconnect(){SetWindowLongPtrW(handle,GWLP_USERDATA,0);}
    } disconnect{wnd};
    DisplayMode mode;
    if(!opts.smoke) {
        mode.apply(wnd,c.profile.prefs.fullscreen);
        ShowWindow(wnd,SW_SHOWNORMAL);
    }
    HCURSOR lastCursor{};
    auto prev=Clock::now();
    double accumulator=0;
    int frames=0;
    auto benchStart=prev;
    while(!c.quit) {
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if(msg.message==WM_QUIT) c.quit=true;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if(c.quit) break;
        if(!opts.smoke) {
            mode.apply(wnd,c.profile.prefs.fullscreen);
            state.pointer.update(wnd,c,mode.fullscreen && hasFrame());
        }
        RECT rect;
        GetClientRect(wnd,&rect);
        if(IsIconic(wnd) || rect.right==0 || rect.bottom==0) {
            WaitMessage();
            prev=Clock::now();
            continue;
        }
        c.camera.resize(float(rect.right),float(rect.bottom));
        c.camera.sidebar=c.hideUI?0:330*c.scale();
        auto now=Clock::now();
        float elapsed=std::min(.15f,std::chrono::duration<float>(now-prev).count());
        prev=now;
        if(elapsed>.00001f) c.fps=lerp(c.fps,1.f/elapsed,damp(3.f,elapsed));
        if(c.panel==Panel::None && GetForegroundWindow()==wnd && !down(VK_CONTROL)) {
            float x=float(down('D')||down(VK_RIGHT))-float(down('A')||down(VK_LEFT));
            float y=float(down('S')||down(VK_DOWN))-float(down('W')||down(VK_UP));
            const auto edge=edgeScroll(c);
            if(!x) x=edge.x;
            if(!y) y=edge.y;
            c.camera.scroll({x,y},elapsed*(c.profile.prefs.panSpeed*.01f),down(VK_SHIFT));
        }
        c.update(elapsed);
        accumulator=c.playing()?accumulator+elapsed:0.;
        while(accumulator>=1./tickRate && c.playing()) {
            c.tick();
            accumulator-=1./tickRate;
        }
        c.compose();
        if(state.pointer.locked()) drawPointer(c);
        const auto activeCursor=state.pointer.locked()?nullptr:gameCursor(c);
        // A unit can move under a stationary pointer without WM_SETCURSOR.
        if(!opts.smoke && lastCursor!=activeCursor) {
            lastCursor=activeCursor;
            POINT pt;
            if(GetCursorPos(&pt) && WindowFromPoint(pt)==wnd &&
               ScreenToClient(wnd,&pt) && PtInRect(&rect,pt)) SetCursor(activeCursor);
        }
        fs::path save;
        if(c.screenshot) {
            std::error_code ec;
            fs::create_directories(root/"captures",ec);
            if(ec) {
                c.screenshot=false;
                c.commandMessage("Cannot save screenshot",true);
            } else save=root/"captures"/("Titan-"+std::to_string(GetTickCount64())+".png");
        }
        const auto result=renderer.draw(c.frame,save);
        // Keep the request alive across swapchain changes. A presented frame
        // with a capture path means the encoder finished writing the file.
        if(c.screenshot && result!=DrawResult::Skipped) {
            c.screenshot=false;
            if(result==DrawResult::CaptureFailed) c.commandMessage("Cannot save screenshot",true);
            else c.commandMessage("Screenshot saved");
        }
        if(opts.smoke) {
            if(++frames==5) benchStart=Clock::now();
            if(frames==opts.smoke) {
                if(opts.benchmark) {
                    const double seconds=std::chrono::duration<double>(Clock::now()-benchStart).count();
                    PROCESS_MEMORY_COUNTERS pm{};
                    GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm));
                    gpuLog(std::format("Benchmark: {} frames, {:.2f} FPS, {:.2f} ms/frame, {:.1f} MiB working set, {:.1f} MiB peak",
                        frames-5,(frames-5)/seconds,1000*seconds/(frames-5),pm.WorkingSetSize/1048576.,pm.PeakWorkingSetSize/1048576.));
                }
                break;
            }
            if(!opts.benchmark && frames==opts.smoke/2)
                SetWindowPos(wnd,nullptr,0,0,1024,640,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    if(opts.smoke && !hasFrame()) throw std::runtime_error("No frame was presented");
    return 0;
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int) {
    SetProcessDPIAware();
    const auto com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,DWORD(std::size(file)));
    const fs::path root=fs::path(file).parent_path();
    int result=1;
    try {
        if(FAILED(com)) throw std::runtime_error("COM initialization failed.");
        auto opts=arguments();
        const bool interactive=opts.capture.empty() && !opts.smoke;
        const auto filePath=Profile::defaultPath();
        startLog(root,filePath.parent_path(),interactive);
        if(interactive) {
            Profile profile;
            profile.read(filePath);
            if(!opts.explicitRT) opts.graphics.rt=profile.prefs.rt;
            if(!opts.explicitAPI && !opts.graphics.lite)
                applyPreset(opts.graphics,profile.prefs.graphics);
        }
        auto order=candidates(opts.graphics);
        // A saved API might disappear after a driver change. A command-line
        // override still isolates that API for driver diagnostics.
        if(interactive && !opts.explicitAPI && order.size()==1 &&
           (order[0].api==Api::Vulkan || order[0].api==Api::DX12 || order[0].api==Api::OpenGL)) {
            Graphics safe;
            safe.api=Api::Safe;
            safe.adapter=opts.graphics.adapter;
            auto recovery=candidates(safe);
            order.insert(order.end(),recovery.begin(),recovery.end());
        }
        for(size_t attempt=0;attempt<order.size();++attempt) {
            opts.graphics=order[attempt];
            startAttempt(opts.graphics);
            try {
                if(opts.simulate && attempt==0) throw std::runtime_error("Simulated graphics initialization failure");
                result=run(inst,opts,root);
                clearPending();
                gpuLog("Clean exit");
                break;
            } catch(const std::exception& e) {
                if(hasFrame() || attempt+1==order.size()) throw;
                gpuLog(std::string("Fallback: ")+e.what()+" -> "+apiName(order[attempt+1].api));
            }
        }
    } catch(const std::exception& e) {
        gpuLog(std::string("Fatal: ")+e.what());
        clearPending();
        std::ofstream(root/"TitanCommand-error.log")<<e.what()<<'\n';
        if(!wcsstr(GetCommandLineW(),L"--capture") && !wcsstr(GetCommandLineW(),L"--smoke"))
            MessageBoxA(nullptr,e.what(),"Titan Command",MB_OK|MB_ICONERROR);
    }
    if(SUCCEEDED(com)) CoUninitialize();
    return result;
}
