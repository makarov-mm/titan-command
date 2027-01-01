#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <shellapi.h>
#include <bit>
#include <chrono>
#include <thread>
#include <fstream>
#include <memory>
#include <type_traits>
#include "launch.hpp"
#include <format>
#include <psapi.h>
#include "graphics.hpp"
#include "recovery.hpp"
#include "pointer.hpp"
#include "duel_probe.hpp"
#include "benchmark.hpp"

namespace {
using namespace tc;
namespace fs = std::filesystem;
Options arguments() {
    int count{};
    std::unique_ptr<LPWSTR[],decltype(&LocalFree)> argv(CommandLineToArgvW(GetCommandLineW(),&count),LocalFree);
    if(!argv) throw std::runtime_error("Cannot read command line.");
    return parseOptions(count,argv.get());
}
bool down(int key) { return (GetAsyncKeyState(key)&0x8000)!=0; }
// Use a high-resolution waitable timer when available. It keeps short frame
// limits from being rounded to whole system ticks without changing the
// machine-wide timer resolution or busy-waiting on the render thread.
struct FramePacer {
    HANDLE timer{};
    bool initialized=false;
    ~FramePacer() {if(timer) CloseHandle(timer);}
    void wait(std::chrono::steady_clock::time_point deadline) {
        if(!initialized) {
            initialized=true;
            timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                         TIMER_MODIFY_STATE|SYNCHRONIZE);
        }
        const auto remaining=deadline-std::chrono::steady_clock::now();
        LARGE_INTEGER due{};
        due.QuadPart=-std::chrono::duration_cast<std::chrono::nanoseconds>(remaining).count()/100;
        if(due.QuadPart>=0) return;
        if(timer && SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)) {
            WaitForSingleObject(timer,INFINITE);
        } else std::this_thread::sleep_until(deadline);
    }
};
HCURSOR gameCursor(const Client& c) {
    static HCURSOR wrench=LoadCursorW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(102));
    if(c.panel==Panel::None && c.tool==RepairTool && wrench) return wrench;
    return LoadCursorW(nullptr,c.panel==Panel::None && (c.targeting || c.harvesting || c.bunkering)?IDC_CROSS:IDC_ARROW);
}
struct DisplayMode {
    bool fullscreen=false,refresh=false;
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    void apply(HWND wnd,bool request) {
        if(request==fullscreen && (!fullscreen || !refresh)) return;
        if(request) {
            MONITORINFO m{sizeof(MONITORINFO)};
            if(!GetMonitorInfoW(MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST),&m) ||
               (!fullscreen && !GetWindowPlacement(wnd,&saved))) return;
            if(!fullscreen)
                SetWindowLongPtrW(wnd,GWL_STYLE,GetWindowLongPtrW(wnd,GWL_STYLE)&~LONG_PTR(WS_OVERLAPPEDWINDOW));
            SetWindowPos(wnd,nullptr,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,
                         m.rcMonitor.bottom-m.rcMonitor.top,SWP_FRAMECHANGED|SWP_NOZORDER|SWP_NOACTIVATE);
        } else {
            SetWindowLongPtrW(wnd,GWL_STYLE,GetWindowLongPtrW(wnd,GWL_STYLE)|WS_OVERLAPPEDWINDOW);
            SetWindowPlacement(wnd,&saved);
            SetWindowPos(wnd,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER);
        }
        fullscreen=request;
        refresh=false;
    }
};
struct WindowState {
    Client* client{};
    PointerLock pointer;
    DisplayMode mode;
    bool observer{};

    void sync(HWND wnd) {
        const bool request=client->profile.prefs.fullscreen;
        if(!request) pointer.release();
        if(!IsIconic(wnd)) mode.apply(wnd,request);
        pointer.update(wnd,*client,mode.fullscreen);
    }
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
    if(state->observer) {
        if(msg==WM_MOUSEACTIVATE) return MA_NOACTIVATEANDEAT;
        if(msg==WM_NCHITTEST) return HTTRANSPARENT;
        return DefWindowProcW(wnd,msg,wp,lp);
    }
    auto& mouse=state->pointer;
    auto point=[&](){
        if(state->mode.fullscreen) return mouse.locked();
        c->pointer({float(GET_X_LPARAM(lp)),float(GET_Y_LPARAM(lp))});
        return true;
    };
    switch(msg) {
        case WM_INPUT:
            mouse.motion(reinterpret_cast<HRAWINPUT>(lp),*c);
            break; // Let DefWindowProc release the raw input packet.
        case WM_SETFOCUS:
            mouse.update(wnd,*c,state->mode.fullscreen);
            break;
        case WM_DISPLAYCHANGE:
            state->mode.refresh=true;
            break;
        case WM_DPICHANGED:
            if(state->mode.fullscreen) state->mode.refresh=true;
            else {
                const auto& r=*reinterpret_cast<const RECT*>(lp);
                SetWindowPos(wnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
            }
            return 0;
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
            if(!state->mode.fullscreen && GetCapture()!=wnd) c->pointer({-1,-1});
            return 0;
        case WM_KILLFOCUS:
            mouse.release();
            c->loseFocus();
            return 0;
        case WM_CAPTURECHANGED: c->cancelDrag(); return 0;
        case WM_KEYDOWN:
            if(wp==VK_BACK || !(lp&(1LL<<30))) {
                c->key(keyFromMessage(*c,int(wp),lp),down(VK_CONTROL),down(VK_SHIFT));
            }
            return 0;
        case WM_CHAR: c->character(wchar_t(wp)); return 0;
        case WM_MOUSEMOVE: {
            if(state->mode.fullscreen) return 0;
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,wnd,0};
            TrackMouseEvent(&track);
            point();
            return 0;
        }
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
            if(!point()) return 0;
            if(!mouse.locked()) SetCapture(wnd);
            c->press(msg==WM_LBUTTONDOWN?0:msg==WM_RBUTTONDOWN?1:2, (wp&MK_SHIFT)!=0, (wp&MK_CONTROL)!=0);
            return 0;
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
            if(!point()) return 0;
            c->release(msg==WM_LBUTTONUP?0:msg==WM_RBUTTONUP?1:2,(wp&MK_SHIFT)!=0);
            if(!mouse.locked() && !(wp&(MK_LBUTTON|MK_MBUTTON|MK_RBUTTON))) ReleaseCapture();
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
    const DWORD extended=options.benchmarkDisplay?WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW:0;
    auto hwnd=CreateWindowExW(extended,cls.lpszClassName,demoEdition?L"Titan Command Demo":L"Titan Command",style,
        (desk.left+desk.right-w)/2,(desk.top+desk.bottom-h-40)/2,r.right-r.left,r.bottom-r.top,
        nullptr,nullptr,inst,nullptr);
    if(!hwnd) throw std::runtime_error("Window creation failed.");
    auto smallIcon=LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),
                          GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    SendMessageW(hwnd,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(smallIcon));
    return hwnd;
}

struct WindowsBenchmark {
    using Clock=std::chrono::steady_clock;
    LARGE_INTEGER hz{};
    FrameTimes submissions;
    DisplayCadence display;
    BenchmarkSample sample{};
    Clock::time_point previous{};
    unsigned skipped{},round{1};
    std::size_t peakUnits{},peakEffects{};
    int nextFocus=-1;
    Vec3 focus{};

    WindowsBenchmark() { QueryPerformanceFrequency(&hz); }
    // Move toward active clusters at the normal field scale. Re-evaluate the
    // target once a second so an individual tracer cannot jerk the camera.
    void follow(Client& c,const Options& opts,float elapsed) {
        if(c.battle.winner>=0) {
            gpuLog(std::format("Battle benchmark: round {} ended at tick {}, winner {}",
                               round++,c.battle.ticks,c.battle.winner));
            c.reset(opts.arena,true,opts.match);
            c.hideUI=opts.clean;
            if(opts.turn>=0) c.camera.turn=opts.turn;
            nextFocus=-1;
        }
        const auto& b=c.battle;
        peakUnits=std::max(peakUnits,b.units.size());
        peakEffects=std::max(peakEffects,b.effects.size());
        if(b.ticks>=nextFocus) {
            const bool initial=nextFocus<0;
            nextFocus=b.ticks+tickRate;
            int best=-1;
            Vec3 target=c.camera.focus;
            for(const auto& u:b.units) {
                if(!b.canSeeUnit(0,u)) continue;
                int score=lengthSq(u.pos-c.camera.focus)<95*95?3:0;
                for(const auto& v:b.units)
                    if(lengthSq(v.pos-u.pos)<82*82 && b.canSeeUnit(0,v)) score+=v.target>=0?3:1;
                for(const auto& e:b.effects)
                    if(lengthSq(e.to-u.pos)<82*82 && b.canSee(0,e.to)) score+=4;
                if(score>best) {best=score;target=u.pos;}
            }
            Camera view=c.camera;
            view.center(target);
            focus=view.focus;
            if(initial) c.camera.center(focus);
        }
        const auto delta=focus-c.camera.focus;
        const float distance=length(delta);
        if(distance>.001f)
            c.camera.center(c.camera.focus+delta*std::min(damp(2.f,elapsed),205.f*elapsed/distance));
    }
    void begin(Frame& frame,const Options& opts,int submitted) {
        sample={};
        sample.display=opts.benchmarkDisplay && submitted>=5;
        const int frameNumber=submitted+1-5;
        sample.memory=frameNumber==1 || (frameNumber>0 && frameNumber%900==0) || frameNumber==opts.benchmark;
        frame.benchmarkSample=sample.display || sample.memory?&sample:nullptr;
    }
    void record(const Client& c,int frames) {
        const auto now=Clock::now();
        if(frames>5) {
            submissions.add(std::chrono::duration<double,std::milli>(now-previous).count());
            display.poll(sample,hz.QuadPart);
        }
        previous=now;
        if(!sample.memory) return;
        PROCESS_MEMORY_COUNTERS_EX pm{};
        DWORD handles{};
        if(!GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm),sizeof(pm))
           || !GetProcessHandleCount(GetCurrentProcess(),&handles)) return;
        gpuLog(std::format("Benchmark sample: frame {}, tick {}, units {}, effects {}, private {:.1f} MiB, "
                           "working {:.1f} MiB, handles {}, local GPU {}",
                           frames-5,c.battle.ticks,c.battle.units.size(),c.battle.effects.size(),
                           pm.PrivateUsage/1048576.,pm.WorkingSetSize/1048576.,handles,
                           sample.localBytes==UINT64_MAX?"unavailable":std::format("{:.1f} MiB",sample.localBytes/1048576.)));
    }
    void finish(const Options& opts) const {
        gpuLog(std::format("Submission intervals: {} samples, P95 {:.1f} ms, P99 {:.1f} ms, maximum {:.2f} ms, "
                           "{} skipped draws",submissions.count,submissions.percentile(95),submissions.percentile(99),
                           submissions.maximum,skipped));
        if(opts.benchmarkBattle)
            gpuLog(std::format("Battle benchmark: {} rounds, peak {} units and {} effects",round,peakUnits,peakEffects));
        if(!opts.benchmarkDisplay) return;
        gpuLog(std::format("Display observations: {} unique images, {} image IDs not observed, {} missed refreshes, "
                           "{} occluded, {} invalid or disjoint polls, {} unmatched timestamps",
                           display.observed,display.unobserved,display.missedRefresh,display.occluded,display.disjoint,
                           display.unmatched+(display.tail-display.head)));
        const auto& t=display.intervals;
        if(!t.count) gpuLog("Display timing unavailable. No consecutive DXGI presents with matching QPC timestamps.");
        else gpuLog(std::format("DXGI display intervals: {} matched pairs, {:.2f} FPS, P95 {:.1f} ms, P99 {:.1f} ms, maximum {:.2f} ms",
                                t.count,t.fps(),t.percentile(95),t.percentile(99),t.maximum));
    }
};

int run(HINSTANCE inst,const Options& opts,const fs::path& root,bool fallback) {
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
    const auto assets=root/"assets";
    Renderer renderer(wnd,assets,c.hud.makeAtlas(),opts.graphics);
    prepareGame(c,renderer,opts,root);
    if(offscreen) return 0;
    WindowState state{&c,{},{},opts.benchmarkDisplay};
    SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&state));
    struct Disconnect {
        HWND handle;
        ~Disconnect(){SetWindowLongPtrW(handle,GWLP_USERDATA,0);}
    } disconnect{wnd};
    if(!opts.smoke) {
        state.mode.apply(wnd,c.profile.prefs.fullscreen);
        ShowWindow(wnd,SW_SHOWNORMAL);
        state.sync(wnd);
    } else if(opts.benchmarkDisplay) {
        if(!SetWindowPos(wnd,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE))
            throw std::runtime_error("Cannot show the display benchmark window.");
    }
    DuelProbe probe;
    if(opts.duelProbe>=0) probe.begin(c,opts.duelProbe,opts.coopProbe,opts.migrationProbe);
    ScreenshotCapture screenshots;
    LiveRecovery recovery(opts.graphics,opts.simulateLoss,fallback);
    HCURSOR lastCursor{};
    auto prev=Clock::now();
    int frames=0,skipped=0;
    auto benchmark=opts.benchmark?std::make_unique<WindowsBenchmark>():nullptr;
    if(opts.benchmarkBattle)
        gpuLog(std::format("Battle benchmark: {} 4v4 Hard Rush, start tick {}, weather {}, audio {}, visible {}",
                           arenaCodes[int(opts.arena)],c.battle.ticks,int(opts.match.weatherMode),
                           opts.benchmarkAudio,opts.benchmarkDisplay));
    auto benchStart=prev;
    FramePacer pacer;
    while(!c.quit) {
        const int cap=c.profile.prefs.fpsLimit;
        if(cap>0 && !c.quality.running() && !opts.benchmark && !opts.smoke && opts.duelProbe<0 && !IsIconic(wnd))
            pacer.wait(prev+std::chrono::microseconds(1000000/cap));
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if(msg.message==WM_QUIT) c.quit=true;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if(c.quit) break;
        if(opts.duelProbe>=0 && probe.frame(wnd,c)) break;
        if(!opts.smoke) state.sync(wnd);
        RECT rect;
        GetClientRect(wnd,&rect);
        if(IsIconic(wnd) || rect.right==0 || rect.bottom==0) {
            c.qualityInterrupted();
            // A minimized duel still owes its opponent the next simulation turn.
            if(c.networked) {
                MsgWaitForMultipleObjectsEx(0,nullptr,1000/tickRate,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                const auto now=Clock::now();
                c.advanceFrame(std::min(.15f,std::chrono::duration<float>(now-prev).count()));
                prev=now;
            } else {
                WaitMessage();
                prev=Clock::now();
            }
            continue;
        }
        c.camera.resize(float(rect.right),float(rect.bottom));
        c.camera.sidebar=c.hideUI?0:330*c.scale();
        auto now=Clock::now();
        float elapsed=std::min(.15f,std::chrono::duration<float>(now-prev).count());
        prev=now;
        if(elapsed>.00001f) c.fps=lerp(c.fps,1.f/elapsed,damp(3.f,elapsed));
        if((c.panel==Panel::None || c.inField()) && !c.chatting && GetForegroundWindow()==wnd && !down(VK_CONTROL)) {
            const auto pressed=[&](char key) {
                return down(int(MapVirtualKeyW(panScan(c,key),MAPVK_VSC_TO_VK_EX)));
            };
            float x=float(pressed('D')||down(VK_RIGHT))-float(pressed('A')||down(VK_LEFT));
            float y=float(pressed('S')||down(VK_DOWN))-float(pressed('W')||down(VK_UP));
            const auto edge=edgeScroll(c);
            if(!x) x=edge.x;
            if(!y) y=edge.y;
            c.panView().scroll({x,y},elapsed*(c.profile.prefs.panSpeed*.01f),down(VK_SHIFT));
        }
        c.advanceFrame(elapsed);
        if(opts.benchmarkBattle) benchmark->follow(c,opts,elapsed);
        const auto compose=[&] {
            c.compose();
            if(state.pointer.locked()) drawPointer(c);
        };
        compose();
        const auto activeCursor=state.pointer.locked()?nullptr:gameCursor(c);
        // A unit can move under a stationary pointer without WM_SETCURSOR.
        if(!opts.smoke && lastCursor!=activeCursor) {
            lastCursor=activeCursor;
            POINT pt;
            if(GetCursorPos(&pt) && WindowFromPoint(pt)==wnd &&
               ScreenToClient(wnd,&pt) && PtInRect(&rect,pt)) SetCursor(activeCursor);
        }
        const auto file=opts.duelProbe>=0?probe.capture(c):nullptr;
        if(benchmark) benchmark->begin(c.frame,opts,frames);
        const auto result=recovery.draw(c,renderer,wnd,assets,compose,[&] {
            return file?renderer.draw(c.frame,fs::current_path()/file):
                screenshots.draw(c,renderer,demoEdition?c.profile.file.parent_path():root);
        });
        c.frame.benchmarkSample=nullptr;
        if(result==DrawResult::Presented && (opts.smoke || GetForegroundWindow()==wnd)) c.qualityPresented();
        else c.qualityInterrupted();
        if(file && result!=DrawResult::Presented) throw std::runtime_error("Cannot capture connection panel");
        if(result==DrawResult::Skipped) {
            if(benchmark) ++benchmark->skipped;
            if(opts.smoke && ++skipped>=120) throw std::runtime_error("Cannot acquire a presentation surface");
            MsgWaitForMultipleObjectsEx(0,nullptr,8,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            continue;
        }
        skipped=0;
        if(opts.smoke && opts.duelProbe<0) {
            if(++frames==5) benchStart=Clock::now();
            if(benchmark) benchmark->record(c,frames);
            if(frames==opts.smoke) {
                if(opts.benchmark) {
                    const double seconds=std::chrono::duration<double>(Clock::now()-benchStart).count();
                    PROCESS_MEMORY_COUNTERS pm{};
                    GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm));
                    gpuLog(std::format("Benchmark: {} frames, {:.2f} FPS, {:.2f} ms/frame, {:.1f} MiB working set, {:.1f} MiB peak (submission loop)",
                        frames-5,(frames-5)/seconds,1000*seconds/(frames-5),pm.WorkingSetSize/1048576.,pm.PeakWorkingSetSize/1048576.));
                    benchmark->finish(opts);
                    if(opts.benchmarkAudio)
                        gpuLog(std::format("WASAPI benchmark: {} active stereo frames mixed, output silenced",c.audio.benchmarkAudioFrames()));
                }
                break;
            }
            if(!opts.benchmark && !opts.qualityTest && frames==opts.smoke/2)
                SetWindowPos(wnd,nullptr,0,0,1024,640,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    c.finishSession();
    if(opts.smoke && !hasFrame()) throw std::runtime_error("No frame was presented");
    if(opts.smoke && opts.simulateLoss) recovery.verifySmokeRun();
    if(opts.qualityTest && opts.smoke && c.quality.running()) throw std::runtime_error("Incomplete quality test");
    if(opts.smoke && opts.duelProbe<0 && frames!=opts.smoke) throw std::runtime_error("Smoke run interrupted");
    return 0;
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int) {
    // Keep the clip rectangle in display pixels on mixed-DPI desktops.
    const auto setDpi=std::bit_cast<decltype(&SetProcessDpiAwarenessContext)>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"));
    if(!setDpi || !setDpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) SetProcessDPIAware();
    const auto com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,DWORD(std::size(file)));
    const fs::path root=fs::path(file).parent_path();
    fs::path logRoot=demoEdition?fs::path{}:root;
    int result=1;
    try {
        if(FAILED(com)) throw std::runtime_error("COM initialization failed.");
        auto opts=arguments();
        const bool interactive=opts.capture.empty() && !opts.smoke;
        const auto filePath=Profile::defaultPath();
        if constexpr(demoEdition) logRoot=filePath.parent_path();
        if(!logRoot.empty()) startLog(opts.duelProbe>=0?fs::current_path():logRoot,filePath.parent_path(),interactive);
        if(interactive) {
            Profile profile;
            profile.read(filePath);
            if(!opts.explicitRT) opts.graphics.rt=profile.prefs.rt;
            if(!opts.explicitAPI && !opts.graphics.lite)
                applyPreset(opts.graphics,profile.prefs.graphics);
        }
        const bool fallback=!opts.explicitAPI || opts.graphics.api==Api::Auto || opts.graphics.api==Api::Safe;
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
                result=run(inst,opts,root,fallback);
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
        if(!logRoot.empty()) std::ofstream(logRoot/"TitanCommand-error.log")<<e.what()<<'\n';
        if(!wcsstr(GetCommandLineW(),L"--capture") && !wcsstr(GetCommandLineW(),L"--smoke") &&
           !wcsstr(GetCommandLineW(),L"--benchmark"))
            MessageBoxA(nullptr,e.what(),"Titan Command",MB_OK|MB_ICONERROR);
    }
    if(SUCCEEDED(com)) CoUninitialize();
    return result;
}
