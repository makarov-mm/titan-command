#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <shellapi.h>
#include <chrono>
#include <fstream>
#include <optional>
#include "layout_ui.hpp"

namespace {
using namespace tc;
namespace fs = std::filesystem;
struct Options {
    fs::path capture;
    Arena arena=Arena::Pier;
    int ticks=0, turn=-1, smoke=0, width=1600, height=900;
    float span=0;
    bool demo=false, clean=false, maps=false, help=false, workshop=false;
    std::optional<Language> language;
    Tab tab=Tab::Base;
    std::optional<Vec3> focus;
    bool shipyard=false;
};
Options arguments() {
    int count{};
    auto argv=CommandLineToArgvW(GetCommandLineW(),&count);
    Options options;
    for(int i=1;i<count;++i) {
        std::wstring arg=argv[i];
        auto next=[&](){
            if(++i>=count) throw std::runtime_error("Missing option value.");
            return std::wstring(argv[i]);
        };
        if(arg==L"--capture") options.capture=next();
        else if(arg==L"--demo") options.demo=true;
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
        else if(arg==L"--span") options.span=std::clamp(std::stof(next()),38.f,380.f);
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
    LocalFree(argv);
    return options;
}
bool down(int key) { return (GetAsyncKeyState(key)&0x8000)!=0; }
LRESULT CALLBACK procedure(HWND wnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto* c=reinterpret_cast<Client*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
    if(msg==WM_CLOSE) { if(c) c->quit=true; return 0; }
    if(msg==WM_GETMINMAXINFO) {
        auto& m=*reinterpret_cast<MINMAXINFO*>(lp);
        m.ptMinTrackSize={976,595};
        return 0;
    }
    if(!c) return DefWindowProcW(wnd,msg,wp,lp);
    auto point=[&](){ c->pointer({float(GET_X_LPARAM(lp)),float(GET_Y_LPARAM(lp))}); };
    switch(msg) {
        case WM_KILLFOCUS:
            c->cancelDrag();
            if(c->playing() && !c->battle.autoplay[0]) c->panel=Panel::Pause;
            return 0;
        case WM_CAPTURECHANGED: c->cancelDrag(); return 0;
        case WM_KEYDOWN:
            if(!(lp&(1LL<<30))) c->key(int(wp),down(VK_CONTROL),down(VK_SHIFT));
            return 0;
        case WM_CHAR: c->character(wchar_t(wp)); return 0;
        case WM_MOUSEMOVE: point(); return 0;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
            point();
            SetCapture(wnd);
            c->press(msg==WM_LBUTTONDOWN?0:msg==WM_RBUTTONDOWN?1:2, (wp&MK_SHIFT)!=0);
            return 0;
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
            point();
            c->release(msg==WM_LBUTTONUP?0:msg==WM_RBUTTONUP?1:2,(wp&MK_SHIFT)!=0);
            if(!(wp&(MK_LBUTTON|MK_MBUTTON|MK_RBUTTON))) ReleaseCapture();
            return 0;
        case WM_MOUSEWHEEL:
            if(c->panel==Panel::None && c->action(c->cursor)==0) {
                POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                ScreenToClient(wnd,&p);
                c->camera.zoom({float(p.x),float(p.y)},float(GET_WHEEL_DELTA_WPARAM(wp))/120.f,c->battle.arena);
            }
            return 0;
    }
    return DefWindowProcW(wnd,msg,wp,lp);
}

HWND createWindow(HINSTANCE inst,const Options& options) {
    WNDCLASSW cls{};
    cls.hInstance=inst;
    cls.lpszClassName=L"TitanCommand";
    cls.lpfnWndProc=procedure;
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    cls.hIcon=LoadIcon(nullptr,IDI_APPLICATION);
    RegisterClassW(&cls);
    RECT desk{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&desk,0);
    int w=std::min(options.width,int(desk.right-desk.left)-32);
    int h=std::min(options.height,int(desk.bottom-desk.top)-65);
    RECT r{0,0,w,h};
    AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    auto hwnd=CreateWindowW(cls.lpszClassName,L"Titan Command",WS_OVERLAPPEDWINDOW,
        (desk.left+desk.right-w)/2,(desk.top+desk.bottom-h-40)/2,r.right-r.left,r.bottom-r.top,
        nullptr,nullptr,inst,nullptr);
    if(!hwnd) throw std::runtime_error("Window creation failed.");
    return hwnd;
}

int run(HINSTANCE inst,const Options& opts,const fs::path& root) {
    using Clock=std::chrono::steady_clock;
    const bool offscreen=!opts.capture.empty();
    HWND wnd=offscreen?nullptr:createWindow(inst,opts);
    auto client=std::make_unique<Client>();
    auto& c=*client;
    Renderer renderer(wnd,root,c.hud.makeAtlas(root));
    c.renderer=&renderer;
    if(!opts.smoke && !offscreen) c.profile.read(Profile::defaultPath());
    if(opts.language) c.profile.language=*opts.language;
    c.muted=offscreen || opts.smoke;
    c.audio.mute(c.muted);
    c.reset(opts.arena,opts.demo);
    c.camera.width=float(opts.width);
    c.camera.height=float(opts.height);
    if(opts.turn>=0) c.camera.turn=opts.turn;
    if(opts.span>0) c.camera.span=opts.span;
    c.hideUI=opts.clean;
    c.tab=opts.tab;
    c.camera.sidebar=c.hideUI?0:330*c.scale();
    if(opts.ticks>0) {
        c.staging=false;
        for(int i=0;i<opts.ticks && c.battle.winner<0;++i) c.battle.step();
        if(c.battle.winner>=0) c.panel=Panel::Result;
    }
    if(opts.shipyard && c.panel==Panel::None) {
        c.tab=Tab::Base;
        c.activate(Card+int(Structure::Shipyard));
    }
    if(opts.focus) c.camera.center(onGround(opts.arena,*opts.focus));
    if(offscreen && opts.shipyard && !c.berths.empty())
        c.pointer(c.camera.screen(c.berths.front()));
    if(opts.workshop) c.openWorkshop();
    if(opts.maps) c.panel=Panel::Maps;
    if(opts.help) c.panel=Panel::Help;
    if(offscreen) {
        c.compose();
        renderer.draw(c.frame,opts.capture);
        return 0;
    }
    SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&c));
    if(!opts.smoke) ShowWindow(wnd,SW_SHOWNORMAL);
    auto prev=Clock::now();
    double accumulator=0;
    int frames=0;
    while(!c.quit) {
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if(msg.message==WM_QUIT) c.quit=true;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if(c.quit) break;
        RECT rect;
        GetClientRect(wnd,&rect);
        if(IsIconic(wnd) || rect.right==0 || rect.bottom==0) {
            WaitMessage();
            prev=Clock::now();
            continue;
        }
        c.camera.width=float(rect.right);
        c.camera.height=float(rect.bottom);
        c.camera.sidebar=c.hideUI?0:330*c.scale();
        auto now=Clock::now();
        float elapsed=std::min(.15f,std::chrono::duration<float>(now-prev).count());
        prev=now;
        if(elapsed>.00001f) c.fps=lerp(c.fps,1.f/elapsed,damp(3.f,elapsed));
        if(c.panel==Panel::None && GetForegroundWindow()==wnd && !down(VK_CONTROL)) {
            float x=float(down('D')||down(VK_RIGHT))-float(down('A')||down(VK_LEFT));
            float y=float(down('S')||down(VK_DOWN))-float(down('W')||down(VK_UP));
            c.camera.pan(Vec2{x,y}*(elapsed*c.camera.width*(down(VK_SHIFT)?1.05f:.54f)));
        }
        c.update(elapsed);
        accumulator=c.playing()?accumulator+elapsed:0.;
        while(accumulator>=1./tickRate && c.playing()) {
            c.tick();
            accumulator-=1./tickRate;
        }
        c.compose();
        fs::path save;
        if(c.screenshot) {
            fs::create_directories(root/"captures");
            save=root/"captures"/("Titan-"+std::to_string(GetTickCount64())+".png");
            c.screenshot=false;
            c.commandMessage("Screenshot saved");
        }
        renderer.draw(c.frame,save);
        if(opts.smoke) {
            if(++frames==opts.smoke) break;
            if(frames==opts.smoke/2)
                SetWindowPos(wnd,nullptr,0,0,1024,640,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    SetWindowLongPtrW(wnd,GWLP_USERDATA,0);
    return 0;
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int) {
    SetProcessDPIAware();
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,DWORD(std::size(file)));
    const fs::path root=fs::path(file).parent_path();
    int result=1;
    try {
        result=run(inst,arguments(),root);
    } catch(const std::exception& e) {
        std::ofstream(root/"TitanCommand-error.log")<<e.what()<<'\n';
        if(!wcsstr(GetCommandLineW(),L"--capture") && !wcsstr(GetCommandLineW(),L"--smoke"))
            MessageBoxA(nullptr,e.what(),"Titan Command",MB_OK|MB_ICONERROR);
    }
    CoUninitialize();
    return result;
}
