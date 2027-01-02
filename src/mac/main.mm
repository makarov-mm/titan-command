#import <Cocoa/Cocoa.h>
#include <mach-o/dyld.h>
#include <Carbon/Carbon.h>
#include <chrono>
#include <thread>
#include <format>
#include "keys.hpp"
#include "launch.hpp"
#include "benchmark.hpp"
#include <mach/mach.h>
#include "graphics.hpp"
#include "recovery.hpp"
#include "pointer.hpp"
#include "duel_probe.hpp"

@interface TitanWindow : NSWindow
@end
@implementation TitanWindow
- (BOOL)canBecomeKeyWindow {return YES;}
- (BOOL)canBecomeMainWindow {return YES;}
@end

namespace {
using namespace tc;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;

Options arguments(int count,char** argv) {
    std::vector<std::wstring> values;
    for(int i=0;i<count;++i) values.push_back(fs::path(argv[i]).wstring());
    std::vector<const wchar_t*> args;
    for(auto& value:values) args.push_back(value.c_str());
    return parseOptions(count,args.data());
}

constexpr int gameKey(unsigned code) {
    // Use physical positions so changing the input language keeps WASD and shortcuts.
    constexpr unsigned letters[]={
        kVK_ANSI_A,kVK_ANSI_B,kVK_ANSI_C,kVK_ANSI_D,kVK_ANSI_E,kVK_ANSI_F,kVK_ANSI_G,
        kVK_ANSI_H,kVK_ANSI_I,kVK_ANSI_J,kVK_ANSI_K,kVK_ANSI_L,kVK_ANSI_M,kVK_ANSI_N,
        kVK_ANSI_O,kVK_ANSI_P,kVK_ANSI_Q,kVK_ANSI_R,kVK_ANSI_S,kVK_ANSI_T,kVK_ANSI_U,
        kVK_ANSI_V,kVK_ANSI_W,kVK_ANSI_X,kVK_ANSI_Y,kVK_ANSI_Z};
    constexpr unsigned digits[]={kVK_ANSI_0,kVK_ANSI_1,kVK_ANSI_2,kVK_ANSI_3,kVK_ANSI_4,
        kVK_ANSI_5,kVK_ANSI_6,kVK_ANSI_7,kVK_ANSI_8,kVK_ANSI_9};
    constexpr unsigned keypad[]={kVK_ANSI_Keypad0,kVK_ANSI_Keypad1,kVK_ANSI_Keypad2,kVK_ANSI_Keypad3,
        kVK_ANSI_Keypad4,kVK_ANSI_Keypad5,kVK_ANSI_Keypad6,kVK_ANSI_Keypad7,kVK_ANSI_Keypad8,kVK_ANSI_Keypad9};
    for(int i=0;i<26;++i) if(letters[i]==code) return 'A'+i;
    for(int i=0;i<10;++i) {
        if(digits[i]==code) return '0'+i;
        if(keypad[i]==code) return VK_NUMPAD0+i;
    }
    switch(code) {
        case kVK_ANSI_Period:case kVK_ANSI_KeypadDecimal:return VK_OEM_PERIOD;
        case kVK_Delete:return VK_BACK;
        case kVK_Tab:return VK_TAB;
        case kVK_Return:case kVK_ANSI_KeypadEnter:return VK_RETURN;
        case kVK_Space:return VK_SPACE;
        case kVK_Escape:return VK_ESCAPE;
        case kVK_LeftArrow:return VK_LEFT;
        case kVK_RightArrow:return VK_RIGHT;
        case kVK_UpArrow:return VK_UP;
        case kVK_DownArrow:return VK_DOWN;
        case kVK_F1:return VK_F1;
        case kVK_F2:return VK_F2;
        case kVK_F3:return VK_F3;
        case kVK_F4:return VK_F4;
        case kVK_F5:return VK_F5;
        case kVK_F6:return VK_F6;
        case kVK_F7:return VK_F7;
        case kVK_F8:return VK_F8;
        case kVK_F9:return VK_F9;
        case kVK_F11:return VK_F11;
        case kVK_F12:return VK_F12;
        default:return 0;
    }
}

// Only translate shortcuts that have a matching Ctrl action in this panel.
constexpr int commandKey(Panel panel,int key,bool shift) {
    if(panel==Panel::Editor) {
        if(key=='Z') return shift?'Y':'Z';
        if(key=='S' || key=='Y') return key;
    }
    if(panel==Panel::Maps && (key==VK_LEFT || key==VK_RIGHT)) return key;
    if(panel==Panel::None && (key=='A' || (key>='0' && key<='9'))) return key;
    return 0;
}
static_assert(commandKey(Panel::Editor,'Z',true)=='Y' && commandKey(Panel::Editor,'S',false)=='S' &&
              commandKey(Panel::None,'S',false)==0 && commandKey(Panel::Maps,VK_LEFT,false)==VK_LEFT);

// The held table is indexed by translated virtual keys, including punctuation.
constexpr std::size_t keyCount=256;
static_assert([] {
    for(unsigned code=0;code<128;++code)
        if(std::size_t(gameKey(code))>=keyCount) return false;
    return gameKey(kVK_ANSI_Period)==VK_OEM_PERIOD && gameKey(kVK_ANSI_KeypadDecimal)==VK_OEM_PERIOD &&
           gameKey(kVK_ANSI_Keypad0)==VK_NUMPAD0 && gameKey(kVK_ANSI_Keypad9)==VK_NUMPAD9;
}());

NSCursor* repairCursor() {
    // Draw the same wrench as the fullscreen pointer in logical points.
    // AppKit can rasterize it again when the window changes displays.
    static NSCursor* wrench=[] {
        auto image=[NSImage imageWithSize:NSMakeSize(32,32) flipped:YES drawingHandler:^BOOL(NSRect) {
            auto ctx=NSGraphicsContext.currentContext.CGContext;
            auto outline=[NSColor colorWithSRGBRed:4./255 green:17./255 blue:27./255 alpha:1];
            auto metal=[NSColor colorWithSRGBRed:115./255 green:1 blue:225./255 alpha:1];
            auto disc=[&](CGFloat x,CGFloat y,CGFloat r) {
                CGContextFillEllipseInRect(ctx,CGRectMake(x-r,y-r,2*r,2*r));
            };
            auto shaft=[&](CGFloat x,CGFloat y,CGFloat width) {
                CGContextSetLineWidth(ctx,width);
                CGContextMoveToPoint(ctx,x,y);
                CGContextAddLineToPoint(ctx,22,10);
                CGContextStrokePath(ctx);
            };
            for(int pass=0;pass<2;++pass) {
                [(pass?metal:outline) set];
                shaft(6,26,pass?5:8);
                disc(6,26,pass?4:5.5);
                disc(22,10,pass?7:9);
            }
            [outline set];
            disc(6,26,1.8);
            shaft(29,3,6);
            disc(22,10,3);
            return YES;
        }];
        return [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(22,10)];
    }();
    return wrench ?: NSCursor.arrowCursor;
}

struct Window {
    TitanWindow* win;
    NSRect saved{};
    bool fullscreen=false,locked=false,focused=false;
    std::array<bool,keyCount> held{};
    unsigned buttons=0;
    static constexpr auto style=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|
        NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable;

    explicit Window(const Options& opts) {
        auto screen=NSScreen.mainScreen;
        if(!screen) throw std::runtime_error("No display available");
        auto area=screen.visibleFrame;
        auto rect=NSMakeRect(0,0,std::min<double>(opts.width,area.size.width-24),
                                  std::min<double>(opts.height,area.size.height-52));
        win=[[TitanWindow alloc] initWithContentRect:rect styleMask:style backing:NSBackingStoreBuffered defer:NO];
        if(!win) throw std::runtime_error("Cannot create the game window");
        win.releasedWhenClosed=NO;
        win.title=tc::demoEdition?@"Titan Command Demo":@"Titan Command";
        win.acceptsMouseMovedEvents=YES;
        win.contentMinSize=NSMakeSize(960,540);
        win.collectionBehavior=NSWindowCollectionBehaviorFullScreenNone;
        [win center];
    }
    ~Window() {
        unlock();
        [win close];
    }
    void unlock() {
        if(!locked) return;
        locked=false;
        CGAssociateMouseAndMouseCursorPosition(true);
        [NSCursor unhide];
        win.level=NSNormalWindowLevel;
        NSApp.presentationOptions=NSApplicationPresentationDefault;
    }
    void display(bool request) {
        if(request) {
            auto screen=win.screen ?: NSScreen.mainScreen;
            if(!screen || (fullscreen && NSEqualRects(win.frame,screen.frame))) return;
            if(!fullscreen) {
                saved=win.frame;
                win.styleMask=NSWindowStyleMaskBorderless;
            }
            [win setFrame:screen.frame display:YES];
        } else if(fullscreen) {
            unlock();
            win.styleMask=style;
            [win setFrame:saved display:YES];
        }
        fullscreen=request;
    }
    void lock(Client& c) {
        const auto frame=win.frame;
        const auto pos=NSEvent.mouseLocation;
        const auto x=NSMidX(frame),y=NSMidY(frame);
        if(locked && std::abs(pos.x-x)<=.5 && std::abs(pos.y-y)<=.5) return;
        auto primary=NSScreen.screens.firstObject;
        if(!primary || NSIsEmptyRect(frame)) {unlock();return;}
        // AppKit and Quartz both use display points. Only the Y origin changes.
        const auto center=CGPointMake(x,NSMaxY(primary.frame)-y);
        if(!locked && CGAssociateMouseAndMouseCursorPosition(false)!=kCGErrorSuccess) return;
        if(CGWarpMouseCursorPosition(center)!=kCGErrorSuccess) {
            if(locked) unlock();
            else CGAssociateMouseAndMouseCursorPosition(true);
            return;
        }
        if(!locked) {
            locked=true;
            [NSCursor hide];
            win.level=NSFloatingWindowLevel;
            NSApp.presentationOptions=NSApplicationPresentationHideMenuBar|NSApplicationPresentationHideDock;
            movePointer(c);
        }
    }
    void focus(Client& c) {
        const bool active=win.keyWindow && NSApp.active && win.visible && !win.miniaturized && !NSApp.hidden;
        if(!active) {
            unlock();
            if(focused) {
                held.fill(false);
                buttons=0;
                c.loseFocus();
            }
        } else if(fullscreen) {
            lock(c);
        }
        focused=active;
    }
    void resize(Client& c) {
        auto view=win.contentView;
        const auto size=[view convertRectToBacking:view.bounds].size;
        c.camera.resize(float(size.width),float(size.height));
        if(locked && (c.cursor.x>=c.camera.width || c.cursor.y>=c.camera.height)) movePointer(c);
    }

    Vec2 position(NSPoint pos,const Camera& cam) const {
        auto view=win.contentView;
        const auto p=[view convertPoint:pos fromView:nil];
        auto size=view.bounds.size;
        return {float(p.x*cam.width/size.width),float((size.height-p.y)*cam.height/size.height)};
    }
    bool handle(NSEvent* event,Client& c) {
        if(event.window!=win || !focused) return false;
        auto flags=event.modifierFlags;
        bool ctrl=flags&NSEventModifierFlagControl,shift=flags&NSEventModifierFlagShift;
        if(event.type==NSEventTypeKeyDown || event.type==NSEventTypeKeyUp) {
            const int key=gameKey(event.keyCode);
            const bool mapped=key>0 && std::size_t(key)<held.size();
            if(event.type==NSEventTypeKeyUp) {
                if(mapped) held[key]=false;
                return true;
            }
            if(flags&NSEventModifierFlagCommand) {
                if(key=='Q' || key=='W') c.quit=true;
                else if(key=='M') [win miniaturize:nil];
                else if(const int shortcut=commandKey(c.panel,key,shift)) {
                    if(!event.isARepeat && !c.chatting) c.key(shortcut,true,shift);
                } else return false;
                return true;
            }
            if(mapped && (!event.isARepeat || key==VK_BACK)) c.key(key,ctrl,shift);
            if(!ctrl && (c.typing || c.chatting) && (key<VK_F1 || key==VK_OEM_PERIOD)) {
                NSString* text=event.characters;
                for(NSUInteger i=0;i<text.length;++i) c.character([text characterAtIndex:i]);
            }
            if(mapped) held[key]=true;
            return true;
        }

        bool press=false,release=false;
        switch(event.type) {
            case NSEventTypeLeftMouseDown:case NSEventTypeRightMouseDown:case NSEventTypeOtherMouseDown:
                press=true;break;
            case NSEventTypeLeftMouseUp:case NSEventTypeRightMouseUp:case NSEventTypeOtherMouseUp:
                release=true;break;
            case NSEventTypeMouseMoved:case NSEventTypeLeftMouseDragged:
            case NSEventTypeRightMouseDragged:case NSEventTypeOtherMouseDragged:break;
            default:return false;
        }
        // Keep absolute input usable if Quartz cannot acquire the cursor.
        if(locked) {
            if(!press && !release)
                movePointer(c,{float(event.deltaX),float(event.deltaY)},float(win.backingScaleFactor));
        } else {
            auto p=position(event.locationInWindow,c.camera);
            if(!buttons && (p.x<0 || p.y<0 || p.x>=c.camera.width || p.y>=c.camera.height)) return false;
            c.pointer(p);
        }
        if(press || release) {
            const auto button=event.buttonNumber;
            if(button<0 || button>2) return false;
            if(press) {
                buttons|=1u<<button;
                c.press(int(button),shift,ctrl || (flags&NSEventModifierFlagCommand));
            } else if(buttons&(1u<<button)) {
                buttons&=~(1u<<button);
                c.release(int(button),shift);
            }
        }
        return true;
    }

    void pan(Client& c,float elapsed) {
        if(!focused) return;
        if(!locked && !buttons) {
            auto pos=position(win.mouseLocationOutsideOfEventStream,c.camera);
            if(pos.x<0 || pos.y<0 || pos.x>=c.camera.width || pos.y>=c.camera.height) c.pointer({-1,-1});
            else c.pointer(pos);
        }
        auto flags=NSEvent.modifierFlags;
        if((c.panel!=Panel::None && !c.inField()) || c.chatting ||
           (flags&(NSEventModifierFlagControl|NSEventModifierFlagCommand))) return;
        auto move=edgeScroll(c);
        const auto pressed=[&](char key) {
            return held[static_cast<unsigned char>(c.inField()?key:c.profile.prefs.keyFor(key))];
        };
        const bool right=pressed('D') || held[VK_RIGHT],left=pressed('A') || held[VK_LEFT];
        const bool down=pressed('S') || held[VK_DOWN],up=pressed('W') || held[VK_UP];
        if(right || left) move.x=float(right)-float(left);
        if(down || up) move.y=float(down)-float(up);
        c.panView().scroll(move,elapsed*c.profile.prefs.panSpeed*.01f,flags&NSEventModifierFlagShift);
    }
};

void run(const Options& opts,const fs::path& root,bool fallback) {
    auto client=std::make_unique<Client>();
    auto& c=*client;
    std::unique_ptr<Window> window;
    if(opts.capture.empty()) window=std::make_unique<Window>(opts);
    auto view=window?window->win.contentView:nil;
    // Signed Finder builds store data in Contents/Resources. Command-line
    // builds and F12 still use the executable directory as their anchor.
    const auto resources=root.parent_path()/"Resources";
    const auto data=root.filename()=="MacOS" && root.parent_path().filename()=="Contents" &&
                    fs::is_directory(resources/"shaders")?resources:root;
    Renderer renderer((__bridge void*)view,data,c.hud.makeAtlas(),opts.graphics);
    prepareGame(c,renderer,opts,data);
    if(!window) return;
    LiveRecovery recovery(opts.graphics,opts.simulateLoss,fallback);
    auto win=window->win;
    // A background drawable has no presentation timestamp. Keep the
    // requested benchmark visible without taking keyboard focus.
    if(opts.benchmark && opts.windowed) [win orderFrontRegardless];
    else if(opts.smoke) [win orderBack:nil];
    else {
        window->display(c.profile.prefs.fullscreen);
        [win makeKeyAndOrderFront:nil];
        [NSApp activate];
        window->resize(c);
        window->focus(c);
    }
    const bool probing=opts.duelProbe>=0;
    DuelProbe probe;
    if(probing) probe.begin(c,opts.duelProbe,opts.coopProbe,opts.migrationProbe);
    BattleBenchmark battleTest;
    auto timings=opts.benchmark?std::make_unique<FrameTimes>():nullptr;
    if(opts.benchmarkBattle)
        gpuLog(std::format("Battle benchmark: {} 4v4 Hard Rush, start tick {}, weather {}, audio {}, visible {}",
                           arenaCodes[int(opts.arena)],c.battle.ticks,int(opts.match.weatherMode),
                           opts.benchmarkAudio,opts.windowed));
    if(opts.benchmarkDisplay && opts.graphics.api==Api::OpenGL)
        gpuLog("OpenGL: display timestamps unavailable, measuring submissions only");
    auto prev=Clock::now(),lastFrame=prev;
    int frames=0;
    ScreenshotCapture screenshots;
    id<NSObject> duelActivity=nil;
    while(!c.quit) @autoreleasepool {
        const int cap=c.profile.prefs.fpsLimit;
        if(cap>0 && !opts.benchmark && !opts.smoke && !probing && !c.quality.running())
            std::this_thread::sleep_until(prev+std::chrono::microseconds(1000000/cap));
        while(auto event=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:NSDate.distantPast
                                                  inMode:NSDefaultRunLoopMode dequeue:YES]) {
            if(!window->handle(event,c)) {
                [NSApp sendEvent:event];
                if(!opts.smoke) window->focus(c);
            }
        }
        [NSApp updateWindows];
        if(c.quit) break;
        if(probing && probe.frame(win,c)) break;
        const bool hidden=win.miniaturized || NSApp.hidden || (probing && probe.minimizedAt>=0 && !probe.restored);
        if(!win.visible && !hidden) break;
        if(duelActivity && (!hidden || !c.networked)) {
            [NSProcessInfo.processInfo endActivity:duelActivity];
            duelActivity=nil;
        }
        if(hidden) {
            c.qualityInterrupted();
            if(!opts.smoke) window->focus(c);
            if(c.networked) {
                // App Nap must not freeze the other player's simulation.
                if(!duelActivity) duelActivity=[NSProcessInfo.processInfo
                    beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep
                    reason:@"Synchronizing a live Titan Command duel"];
                [NSThread sleepForTimeInterval:1./tickRate];
                const auto now=Clock::now();
                c.advanceFrame(std::min(.15f,std::chrono::duration<float>(now-prev).count()));
                prev=now;
            } else {
                [NSThread sleepForTimeInterval:.05];
                prev=Clock::now();
            }
            continue;
        }
        if(!opts.smoke) window->display(c.profile.prefs.fullscreen);
        window->resize(c);
        if(!opts.smoke) window->focus(c);
        c.camera.sidebar=c.hideUI?0:330*c.scale();
        const auto now=Clock::now();
        const float elapsed=std::min(.15f,std::chrono::duration<float>(now-prev).count());
        prev=now;
        if(elapsed>.00001f) c.fps=lerp(c.fps,1.f/elapsed,damp(3.f,elapsed));
        window->pan(c,elapsed);
        c.advanceFrame(elapsed);
        if(opts.benchmarkBattle) battleTest.follow(c,opts,elapsed);
        const auto compose=[&] {
            c.compose();
            if(window->locked) drawPointer(c);
        };
        compose();
        if(!window->locked && window->focused && c.cursor.x>=0) {
            if(c.panel==Panel::None && c.tool==RepairTool) [repairCursor() set];
            else [(c.panel==Panel::None && (c.targeting || c.harvesting || c.bunkering)?NSCursor.crosshairCursor:NSCursor.arrowCursor) set];
        }
        const char* file=probing?probe.capture(c):nullptr;
        const auto draw=[&] {
            return file?renderer.draw(c.frame,fs::current_path()/file):
                screenshots.draw(c,renderer,demoEdition?c.profile.file.parent_path():root);
        };
        const auto result=recovery.draw(c,renderer,(__bridge void*)view,data,compose,draw);
        if(result==DrawResult::Presented && (window->focused || opts.smoke)) c.qualityPresented();
        else c.qualityInterrupted();
        if(file && result!=DrawResult::Presented)
            throw std::runtime_error("Cannot capture connection panel");
        if(result==DrawResult::Skipped) {
            if(opts.smoke) throw std::runtime_error("Cannot acquire drawable");
            continue;
        }
        if(opts.smoke && !probing) {
            if(++frames==5) lastFrame=Clock::now();
            if(timings && frames>5) {
                const auto end=Clock::now();
                timings->add(std::chrono::duration<double,std::milli>(end-lastFrame).count());
                lastFrame=end;
                const int n=frames-5;
                if(n==1 || n%900==0 || n==opts.benchmark) {
                    mach_task_basic_info_data_t info{};
                    mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
                    if(task_info(mach_task_self(),MACH_TASK_BASIC_INFO,reinterpret_cast<task_info_t>(&info),&count)==KERN_SUCCESS)
                        gpuLog(std::format("Benchmark sample: frame {}, tick {}, units {}, effects {}, resident {:.1f} MiB",
                                           n,c.battle.ticks,c.battle.units.size(),c.battle.effects.size(),info.resident_size/1048576.));
                }
            }
            if(frames==opts.smoke) {
                if(timings) {
                    gpuLog(std::format("Submission time (ms): median {:.1f}, p95 {:.1f}, p99 {:.1f}, max {:.2f}",
                                       timings->percentile(50),timings->percentile(95),timings->percentile(99),timings->maximum));
                    gpuLog(std::format("Benchmark: {} frames, {:.2f} FPS",frames-5,timings->fps()));
                    if(opts.benchmarkBattle)
                        gpuLog(std::format("Battle benchmark: {} rounds, peak {} units and {} effects",
                                           battleTest.round,battleTest.peakUnits,battleTest.peakEffects));
                    if(opts.benchmarkAudio)
                        gpuLog(std::format("AudioQueue benchmark: {} active stereo frames mixed, output silenced",
                                           c.audio.benchmarkAudioFrames()));
                }
                break;
            }
            if(!opts.benchmark && !opts.qualityTest && frames==opts.smoke/2) [win setContentSize:NSMakeSize(1024,640)];
        }
    }
    c.finishSession();
    if(duelActivity) [NSProcessInfo.processInfo endActivity:duelActivity];
    if(probing && !hasFrame()) throw std::runtime_error("No frame was presented");
    if(opts.smoke && opts.simulateLoss) recovery.verifySmokeRun();
    if(opts.smoke && !probing && frames!=opts.smoke) throw std::runtime_error("Smoke run interrupted");
    if(opts.qualityTest && opts.smoke && c.quality.running()) throw std::runtime_error("Incomplete quality test");
}
}

int main(int argc,char** argv) {
    @autoreleasepool {
        try {
            auto opts=arguments(argc,argv);
            if(opts.benchmarkDisplay) opts.windowed=true;
            opts.graphics.measureDisplay=opts.benchmark && opts.windowed;
            bool msaa=true;
            uint32_t size=0;
            _NSGetExecutablePath(nullptr,&size);
            std::vector<char> file(size);
            if(_NSGetExecutablePath(file.data(),&size)) throw std::runtime_error("Cannot locate executable");
            const auto root=fs::canonical(file.data()).parent_path();
            if(opts.capture.empty() && !opts.smoke) {
                Profile profile;
                const auto filePath=Profile::defaultPath();
                startLog(root,filePath.parent_path(),true);
                profile.read(filePath);
                if(!opts.explicitAPI && profile.prefs.graphics)
                    opts.graphics.api=profile.prefs.graphics==1?Api::Metal:Api::OpenGL;
                if(!opts.explicitRT) {
                    opts.graphics.rt=profile.prefs.rayQuality!=0;
                    opts.graphics.fullRT=profile.prefs.rayQuality==2;
                }
                msaa=profile.prefs.msaa;
            }
            // --lite disables both features. The saved MSAA switch controls
            // sample count independently of the Metal ray quality setting.
            if(opts.graphics.lite) opts.graphics.rt=opts.graphics.fullRT=false;
            else if(!msaa) opts.graphics.lite=true;
            if(opts.capture.empty()) {
                [NSApplication sharedApplication];
                [NSApp setActivationPolicy:opts.smoke?NSApplicationActivationPolicyAccessory:NSApplicationActivationPolicyRegular];
                [NSApp finishLaunching];
            }
            const bool fallback=!opts.explicitAPI || opts.graphics.api==Api::Auto;
            if(opts.graphics.api==Api::Auto) opts.graphics.api=Api::Metal;
            try {
                if(opts.simulate) throw std::runtime_error("Simulated initialization failure");
                run(opts,root,fallback);
            } catch(const std::exception& e) {
                if(!fallback || hasFrame()) throw;
                opts.graphics.api=opts.graphics.api==Api::Metal?Api::OpenGL:Api::Metal;
                gpuLog(std::string(e.what())+"; retrying with "+(opts.graphics.api==Api::Metal?"Metal":"OpenGL"));
                run(opts,root,fallback);
            }
            return 0;
        } catch(const std::exception& e) {
            gpuLog(std::string("Fatal: ")+e.what());
            return 1;
        }
    }
}
