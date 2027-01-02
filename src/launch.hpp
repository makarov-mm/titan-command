#pragma once
#include "backend.hpp"
#include "layout_ui.hpp"
#include "vorbis.hpp"
#include <chrono>
#include <optional>
#include <format>

namespace tc {
// F12 can fall back to the profile directory. Explicit --capture paths
// belong to the caller and must never be redirected.
class ScreenshotCapture {
    bool local=false;
public:
    DrawResult draw(Client& c,auto& renderer,const std::filesystem::path& root) {
        namespace fs=std::filesystem;
        if(!c.screenshot) return renderer.draw(c.frame,{});
#ifdef __APPLE__
        // Writing inside a signed application bundle invalidates its seal.
        if(root.filename()=="MacOS" && root.parent_path().filename()=="Contents") local=true;
#endif
        const auto user=c.profile.file.parent_path();
        const auto prepare=[](const fs::path& dir) -> fs::path {
            if(dir.empty()) return {};
            std::error_code ec;
            const auto folder=dir/"captures";
            fs::create_directories(folder,ec);
            if(ec) return {};
            const auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
            return folder/("Titan-"+std::to_string(stamp)+".png");
        };
        auto path=prepare(local?user:root);
        if(path.empty() && !local) {
            local=true;
            path=prepare(user);
        }
        const auto result=renderer.draw(c.frame,path);
        if(result==DrawResult::Skipped) return result;
        // An existing directory may be read-only. Retry once on the next
        // frame rather than presenting the scene twice in one iteration.
        if(result==DrawResult::CaptureFailed && !local && !user.empty() && user!=root) {
            local=true;
            return result;
        }
        c.screenshot=false;
        const bool failed=path.empty() || result==DrawResult::CaptureFailed;
        c.commandMessage(failed?"Cannot save screenshot":"Screenshot saved",failed);
        return result;
    }
};

struct Options {
    std::filesystem::path capture;
    Graphics graphics;
    int benchmark=0;
    bool benchmarkBattle=false,benchmarkDisplay=false,benchmarkAudio=false;
    int simulateLoss=0;
    bool qualityTest=false;
    bool simulate=false,explicitRT=false,explicitAPI=false,windowed=false;
    Arena arena=Arena::Pier;
    Skirmish match{};
    int ticks=0, turn=-1, smoke=0, width=1600, height=900;
    bool night=false;
    int mission=0;
    unsigned short port{};
    int duelProbe=-1,humanPlayers{};
    bool coopProbe=false,migrationProbe=false;
    std::string peer;
    bool demo=false, clean=false, maps=false, lobby=false, internet=false, help=false, workshop=false;
    std::optional<Language> language;
    Tab tab=Tab::Base;
    std::optional<Vec3> focus;
    bool shipyard=false, menu=false, options=false,editor=false,fieldEditor=false,terrainEditor=false,archiveView=false;

    void applyOverrides(Profile& profile) const {
        // Display mode is per session, including for profiles saved in a window.
        profile.prefs.fullscreen=!windowed;
        if(language) profile.language=*language;
    }
};

// Keep both hosts on the same camera path and restart policy.
struct BattleBenchmark {
    unsigned round{1};
    std::size_t peakUnits{},peakEffects{};
    int nextFocus=-1;
    Vec3 focus{};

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
};

inline Options parseOptions(int count,const wchar_t* const* argv) {
    Options options;
    bool launchMatch=false,customSeats=false;
    int requestedFrames=0;
    int compact=0;
    WeatherMode weather=WeatherMode::Dynamic;
    for(int i=1;i<count;++i) {
        std::wstring arg=argv[i];
        auto next=[&](){
            if(++i>=count) throw std::runtime_error("Missing option value.");
            return std::wstring(argv[i]);
        };
#ifdef __APPLE__
        if(arg==L"--metal" || arg==L"--opengl" || arg==L"--auto") {
            options.explicitAPI=true;
            options.graphics.api=arg==L"--metal"?Api::Metal:arg==L"--opengl"?Api::OpenGL:Api::Auto;
            continue;
        }
#else
        if(arg==L"--dx11" || arg==L"--warp" || arg==L"--dx12" || arg==L"--vulkan" ||
           arg==L"--opengl" || arg==L"--safe" || arg==L"--auto") {
            options.explicitAPI=true;
            options.graphics.api=arg==L"--dx11"?Api::DX11:arg==L"--warp"?Api::Warp:arg==L"--dx12"?Api::DX12:
                arg==L"--vulkan"?Api::Vulkan:arg==L"--opengl"?Api::OpenGL:arg==L"--safe"?Api::Safe:Api::Auto;
            continue;
        }
#endif
        if(arg==L"--lite") {options.graphics.lite=true;continue;}
        if(arg==L"--windowed") {options.windowed=true;continue;}
        if(arg==L"--battle-benchmark") {options.benchmarkBattle=true;continue;}
        if(arg==L"--display-stats") {options.benchmarkDisplay=true;continue;}
        if(arg==L"--benchmark-audio") {options.benchmarkAudio=true;continue;}
#ifdef _WIN32
        if(arg==L"--adapter") {
            if((options.graphics.adapter=std::stoi(next()))<0) throw std::runtime_error("Adapter indices start at zero.");
            continue;
        }
#endif
        if(arg==L"--rt") {
            auto value=next();
#ifdef __APPLE__
            if(value!=L"on" && value!=L"off" && value!=L"full")
                throw std::runtime_error("Expected --rt on, full or off.");
            options.graphics.fullRT=value==L"full";
#else
            if(value!=L"on" && value!=L"off") throw std::runtime_error("Expected --rt on or off.");
#endif
            options.explicitRT=true;
            options.graphics.rt=value!=L"off";
            continue;
        }
        if(arg==L"--simulate-gpu-failure") {options.simulate=true;continue;}
        if(arg==L"--quality-test") {options.qualityTest=true;continue;}
        if(arg==L"--simulate-device-loss") {
            options.simulateLoss=std::stoi(next());
            if(options.simulateLoss<1) throw std::runtime_error("Choose a positive frame number for device loss.");
            continue;
        }
        if(arg==L"--benchmark") {
            requestedFrames=std::clamp(std::stoi(next()),5,3600000);
            options.benchmark=std::min(requestedFrames,3600);
            options.smoke=options.benchmark+5;
            continue;
        }
        if(arg!=L"--width" && arg!=L"--height" && arg!=L"--lang" && arg!=L"--menu" && arg!=L"--options")
            launchMatch=true;
        if(arg==L"--players" || arg==L"--teams" || arg==L"--colors") customSeats=true;
        if(arg==L"--menu") options.menu=true;
        else if(arg==L"--options") options.menu=options.options=true;
        else if(arg==L"--archive") options.menu=options.archiveView=true;
        else if(arg==L"--capture") options.capture=next();
        else if(arg==L"--demo") options.demo=true;
        else if(arg==L"--training") options.mission=trainingMission;
        else if(arg==L"--mission") {
            if(demoEdition) throw std::runtime_error("Campaign is available in the full game.");
            auto value=next();
            int id=0;
            if(!value.empty() && value.size()<=2) for(const auto ch:value) {
                if(ch<L'0' || ch>L'9') throw std::runtime_error("Invalid mission number.");
                id=10*id+int(ch-L'0');
            }
            if(id<1 || id>campaignCount) throw std::runtime_error("Unknown campaign mission.");
            options.mission=id;
        }
        else if(arg==L"--smoke-duel" || arg==L"--smoke-coop" || arg==L"--smoke-migration") {
            if(options.duelProbe>=0) throw std::runtime_error("Choose one network probe.");
            options.coopProbe=arg==L"--smoke-coop";
            options.migrationProbe=arg==L"--smoke-migration";
            const auto digits=next();
            if(digits.empty() || digits.size()>5 || digits.find_first_not_of(L"0123456789")!=std::wstring::npos ||
               std::stoi(digits)>65535) throw std::runtime_error("Expected a loopback probe port.");
            options.duelProbe=std::stoi(digits);
        }
        else if(arg==L"--host" || arg==L"--join") {
            if(options.port) throw std::runtime_error("Choose one network mode.");
            if(arg==L"--join") {
                auto peer=next();
                if(peer.empty() || peer.size()>15 || peer.find_first_not_of(L"0123456789.")!=std::wstring::npos)
                    throw std::runtime_error("Expected an IPv4 address.");
                for(wchar_t ch:peer) options.peer.push_back(char(ch));
            }
            auto value=next();
            if(value.empty() || value.size()>5 || value.find_first_not_of(L"0123456789")!=std::wstring::npos ||
               std::stoi(value)<1 || std::stoi(value)>65535) throw std::runtime_error("Expected TCP port 1 to 65535.");
            options.port=static_cast<unsigned short>(std::stoi(value));
        }
        else if(arg==L"--night") options.night=true;
        else if(arg==L"--weather") {
            const auto code=next();
            if(code==L"dynamic") weather=WeatherMode::Dynamic;
            else if(code==L"clear") weather=WeatherMode::Clear;
            else if(code==L"rain") weather=WeatherMode::Rain;
            else if(code==L"snow") weather=WeatherMode::Snow;
            else throw std::runtime_error("Expected dynamic, clear, rain or snow.");
        }
        else if(arg==L"--humans") {
            const auto digits=next();
            if(digits.size()!=1 || digits[0]<L'2' || digits[0]>L'8')
                throw std::runtime_error("Specify 2 to 8 human players.");
            options.humanPlayers=int(digits[0]-L'0');
        }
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
        else if(arg==L"--infantry") options.tab=Tab::Infantry;
        else if(arg==L"--vehicles" || arg==L"--units") options.tab=Tab::Vehicles;
        else if(arg==L"--naval") options.tab=Tab::Naval;
        else if(arg==L"--air") options.tab=Tab::Air;
        else if(arg==L"--defense") options.tab=Tab::Defense;
        else if(arg==L"--designs") options.tab=Tab::Designs;
        else if(arg==L"--lang") {
            auto language=next();
            for(int j=0;j<int(Language::Count);++j)
                if(language==std::filesystem::path(localeCodes[j]).wstring()) options.language=Language(j);
            if(!options.language) throw std::runtime_error("Unknown language code.");
        }
        else if(arg==L"--maps") options.maps=true;
        else if(arg==L"--internet") options.internet=options.lobby=options.maps=true;
        else if(arg==L"--lobby") options.lobby=options.maps=true;
        else if(arg==L"--editor") options.editor=options.maps=true;
        else if(arg==L"--terrain-editor") options.terrainEditor=options.fieldEditor=options.editor=options.maps=true;
        else if(arg==L"--field-editor") options.fieldEditor=options.editor=options.maps=true;
        else if(arg==L"--help") options.help=true;
        else if(arg==L"--ticks") options.ticks=std::clamp(std::stoi(next()),0,36000);
        else if(arg==L"--turn") options.turn=std::stoi(next())&3;
        else if(arg==L"--width") options.width=std::clamp(std::stoi(next()),960,4096);
        else if(arg==L"--height") options.height=std::clamp(std::stoi(next()),540,2160);
        else if(arg==L"--smoke") options.smoke=std::max(1,std::stoi(next()));
        else if(arg==L"--arena") {
            auto code=next();
            compact=code==L"cut"?2:code==L"basin"?4:0;
            if(compact) {options.arena=compactArena(compact);continue;}
            int a=0;
            while(a<arenaCount && std::filesystem::path(arenaCodes[a]).wstring()!=code) ++a;
            if(a==arenaCount) throw std::runtime_error("Unknown arena code.");
            options.arena=Arena(a);
        } else throw std::runtime_error("Unknown command-line argument.");
    }
    if(options.benchmarkBattle || options.benchmarkDisplay || options.benchmarkAudio) {
        if(!requestedFrames || options.port || options.mission || options.duelProbe>=0 || options.lobby ||
           options.editor || options.maps || options.workshop || options.help || options.shipyard ||
           options.archiveView || !options.capture.empty())
            throw std::runtime_error("Benchmark options require --benchmark N in a local window.");
        if(options.benchmarkBattle) {
            if(customSeats || compact || options.menu || options.focus)
                throw std::runtime_error("Use a full-size map with the automatic eight-army roster and camera.");
            options.match=preset(8,4);
            options.match.difficulty.fill(Difficulty::Hard);
            options.match.tactic.fill(Tactic::Rush);
            for(int i=0;i<8;i++) options.match.doctrine[i]=Doctrine((i%4)%3);
            options.demo=launchMatch=true;
            options.benchmark=requestedFrames;
        }
        options.smoke=options.benchmark+5;
    }
    if(options.qualityTest) {
        if(options.port || options.mission || options.duelProbe>=0 || options.lobby || options.editor ||
           options.maps || options.demo || options.workshop || options.help || options.shipyard || options.archiveView ||
           options.benchmark || !options.capture.empty())
            throw std::runtime_error("Run the graphics test from the main menu.");
        options.menu=options.options=true;
    }
    if(options.simulateLoss && (!options.capture.empty() || (options.smoke && options.smoke<=options.simulateLoss)))
        throw std::runtime_error("Device loss requires a window and at least one subsequent frame.");
    if(demoEdition && (options.duelProbe>=0 || options.port || options.humanPlayers || options.lobby || options.editor))
        throw std::runtime_error("Multiplayer and the map editor are available in the full game.");
    if(options.duelProbe>=0) {
        if(options.port || options.menu || options.maps || options.demo || options.help || options.shipyard ||
           options.workshop || options.smoke || options.ticks || !options.capture.empty() || options.mission ||
           customSeats || options.arena!=Arena::Pier) throw std::runtime_error("Incompatible duel probe options.");
        options.smoke=1;
        options.windowed=true;
        if(options.migrationProbe) options.match=preset(3);
    }
    if(options.humanPlayers) {
        if((!options.port && !options.lobby) || !options.peer.empty() ||
           (customSeats && options.humanPlayers>options.match.players))
            throw std::runtime_error("Choose human seats on the host or in the network lobby.");
        if(!customSeats) options.match=preset(options.humanPlayers);
    }
    if(options.port) {
        if(options.menu || options.maps || options.demo || options.help || options.shipyard || options.workshop ||
           options.smoke || options.ticks || !options.capture.empty() || options.mission || (customSeats && !options.peer.empty()))
            throw std::runtime_error("Only the host can choose the network roster. Use an interactive match.");
        if(!customSeats && !options.humanPlayers) options.match=preset(2);
    }
    if(compact) {
        if(options.mission || options.duelProbe>=0 || !options.peer.empty())
            throw std::runtime_error("Choose a compact map in a skirmish or on the host.");
        if(!customSeats && !options.humanPlayers) options.match=preset(compact,compact/2);
        options.match.compact=compact;
    }
    options.match.night=options.night;
    options.match.weatherMode=weather;
    if(!launchMatch) options.menu=true;
    if(!options.match.valid()) throw std::runtime_error("Choose distinct colors and at least two opposing sides.");
    return options;
}

inline void prepareGame(Client& c,Renderer& renderer,const Options& opts,const std::filesystem::path& root) {
    const bool offscreen=!opts.capture.empty();
    c.renderer=&renderer;
    if(!opts.smoke && !offscreen) c.profile.read(Profile::defaultPath());
    opts.applyOverrides(c.profile);
    if(!demoEdition) c.internetLobby.url=RoomRelay::server(root,c.profile.file);
    if(opts.benchmarkAudio) c.audio.startSilentBenchmark();
    c.audio.mute(offscreen || (opts.smoke && !opts.benchmarkAudio));
    c.applyPreferences();
    c.camera.width=float(opts.width);
    c.camera.height=float(opts.height);
    c.charts.templates=root/"assets"/"maps";
    if(!c.profile.file.empty()) c.charts.user=c.profile.file.parent_path()/"maps";
    gpuLog("Building arena and models");
    if(opts.mission==trainingMission) c.startTraining();
    else if(opts.mission) c.startMission(opts.mission);
    else c.reset(opts.arena,opts.demo,opts.match);
    if(opts.port) {
        c.duel=std::make_unique<Duel>();
        const int humans=opts.humanPlayers?(1<<opts.humanPlayers)-1:3;
        if(!c.duel->begin(c,opts.peer,opts.port,nullptr,humans)) throw std::runtime_error("Cannot open a network game.");
    }
    gpuLog(sound::vorbisStatus());
    if(!offscreen && (!opts.smoke || opts.benchmarkAudio)) {
        // Select a soundtrack only after reset, which otherwise starts a match.
        c.audio.theme(root/"assets");
        c.audio.radioBank(root/"assets");
        c.audio.menu(opts.menu);
    }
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
    if(opts.focus) c.camera.center(onGround(c.battle.ground(),*opts.focus));
    if(offscreen && opts.shipyard && !c.berths.empty())
        c.pointer(c.camera.screen(c.berths.front()));
    if(opts.workshop) c.openWorkshop();
    if(opts.maps && !opts.menu) c.togglePanel(Panel::Maps);
    if(opts.help) c.panel=Panel::Help;
    if(opts.menu) {
        c.goHome(false);
        for(int i=0;i<opts.ticks;++i) c.update(1.f/tickRate);
    }
    c.software=opts.graphics.api==Api::Warp;
    if(opts.menu && opts.maps) c.togglePanel(Panel::Maps);
    if(opts.lobby) {
        if(opts.humanPlayers) c.resetNetworkSlots((1<<opts.humanPlayers)-1);
        c.activate(NetworkSetup);
        if(opts.internet) c.activate(InternetTab);
    }
    if(opts.editor) c.openEditor();
    if(opts.fieldEditor) {
        c.openField(opts.terrainEditor);
        if(offscreen && c.charts.field) {
            // Map portraits use the field editor's complete terrain and
            // the unchanged gameplay lens. Do not pan the live match.
            c.hideUI=opts.clean;
            if(opts.turn>=0) c.charts.view.turn=opts.turn;
            if(opts.focus) c.charts.view.center(onGround(c.charts.field->ground(),*opts.focus));
        }
    }
    if(opts.options) c.showSettings();
    if(opts.qualityTest) c.frontActivate(QualityStart);
    if(opts.archiveView) tc::archive::open(c);
    if(offscreen) {
        c.compose();
        if(renderer.draw(c.frame,opts.capture)!=DrawResult::Presented)
            throw std::runtime_error("Image capture failed.");
    }
}
} // namespace tc
