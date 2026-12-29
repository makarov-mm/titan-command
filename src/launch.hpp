#pragma once
#include "backend.hpp"
#include "layout_ui.hpp"
#include <chrono>
#include <optional>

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
    bool simulate=false,explicitRT=false,explicitAPI=false,windowed=false;
    Arena arena=Arena::Pier;
    Skirmish match{};
    int ticks=0, turn=-1, smoke=0, width=1600, height=900;
    bool demo=false, clean=false, maps=false, help=false, workshop=false;
    std::optional<Language> language;
    Tab tab=Tab::Base;
    std::optional<Vec3> focus;
    bool shipyard=false, menu=false, options=false,editor=false;

    void applyOverrides(Profile& profile) const {
        // Display mode is per session, including for profiles saved in a window.
        profile.prefs.fullscreen=!windowed;
        if(language) profile.language=*language;
    }
};
inline Options parseOptions(int count,const wchar_t* const* argv) {
    Options options;
    bool launchMatch=false;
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
        else if(arg==L"--editor") options.editor=options.maps=true;
        else if(arg==L"--help") options.help=true;
        else if(arg==L"--ticks") options.ticks=std::clamp(std::stoi(next()),0,36000);
        else if(arg==L"--turn") options.turn=std::stoi(next())&3;
        else if(arg==L"--width") options.width=std::clamp(std::stoi(next()),960,4096);
        else if(arg==L"--height") options.height=std::clamp(std::stoi(next()),540,2160);
        else if(arg==L"--smoke") options.smoke=std::max(1,std::stoi(next()));
        else if(arg==L"--arena") {
            auto code=next();
            int a=0;
            while(a<arenaCount && std::filesystem::path(arenaCodes[a]).wstring()!=code) ++a;
            if(a==arenaCount) throw std::runtime_error("Unknown arena code.");
            options.arena=Arena(a);
        } else throw std::runtime_error("Unknown command-line argument.");
    }
    if(!launchMatch) options.menu=true;
    if(!options.match.valid()) throw std::runtime_error("Choose distinct colors and at least two opposing sides.");
    return options;
}

inline void prepareGame(Client& c,Renderer& renderer,const Options& opts,const std::filesystem::path& root) {
    const bool offscreen=!opts.capture.empty();
    c.renderer=&renderer;
    if(!opts.smoke && !offscreen) c.profile.read(Profile::defaultPath());
    opts.applyOverrides(c.profile);
    c.audio.mute(offscreen || opts.smoke);
    c.applyPreferences();
    c.camera.width=float(opts.width);
    c.camera.height=float(opts.height);
    c.charts.templates=root/"assets"/"maps";
    if(!c.profile.file.empty()) c.charts.user=c.profile.file.parent_path()/"maps";
    gpuLog("Building arena and models");
    c.reset(opts.arena,opts.demo,opts.match);
    if(!offscreen && !opts.smoke) {
        // Select a soundtrack only after reset, which otherwise starts a match.
        c.audio.theme(root/"assets"/"command.pcm");
        c.audio.radioBank(root/"assets"/"radio-de.pcm");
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
    if(opts.focus) c.camera.center(onGround(opts.arena,*opts.focus));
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
    if(opts.editor) c.openEditor();
    if(opts.options) c.showSettings();
    if(offscreen) {
        c.compose();
        if(renderer.draw(c.frame,opts.capture)!=DrawResult::Presented)
            throw std::runtime_error("Image capture failed.");
    }
}
} // namespace tc
