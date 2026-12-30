#pragma once
#include "layout_ui.hpp"
#include <chrono>
#include <filesystem>
#include <format>
#include <stdexcept>

namespace tc {
// A multi-process presentation check. It uses only an ephemeral loopback
// listener, the native event loop and the current renderer.
struct DuelProbe {
    using Clock=std::chrono::steady_clock;
    Clock::time_point deadline{};
    int minimizedAt=-1,offlineAt=-1;
    bool guest{},issued{},restored{},dropped{},recovered{},checked{};
    bool coop{},choosing{},listed{};
    bool migration{},capturedLeader{};
    bool requestedPause{},sentMessage{},capturedChat{},requestedResume{};
    bool capturedWaiting{},capturedSlots{},capturedRecovery{},capturedDeparture{};
    const char* capture(const Client& c) {
        if(!migration && !coop && c.panel==Panel::Pause && !capturedChat &&
           c.duel->chat().size()>=(guest?2u:1u)) {
            capturedChat=true;
            return "shared-pause.png";
        }
        if(migration && guest) {
            if(c.duel->migrating() && !capturedRecovery) {
                capturedRecovery=true;
                return "migrating.png";
            }
            if(c.duel->ready && c.duel->coordinator()==1 && !capturedLeader) {
                capturedLeader=true;
                return "new-host.png";
            }
            return nullptr;
        }
        if(choosing && listed) return "lan-selection.png";
        if(guest || c.panel!=Panel::Connection) return nullptr;
        if(!c.networked && !capturedDeparture) {
            capturedDeparture=true;
            return coop?"ally-left.png":"opponent-left.png";
        }
        if(c.duel->canFill() && !capturedSlots) {capturedSlots=true;return "waiting-slots.png";}
        if(c.duel->recovering() && !capturedRecovery) {capturedRecovery=true;return "reconnecting.png";}
        if(!c.duel->recovering() && !capturedWaiting) {capturedWaiting=true;return "waiting.png";}
        return nullptr;
    }
    void begin(Client& c,int port,bool cooperative,bool migrate) {
        guest=port>0;
        coop=cooperative;
        migration=migrate;
        deadline=Clock::now()+std::chrono::seconds(70);
        if(coop) {
            c.togglePanel(Panel::Maps);
            if(!guest) c.activate(Preset+1);
            c.activate(NetworkSetup);
            if(guest) {
                if(!c.lan.browse(static_cast<unsigned short>(port),true))
                    throw std::runtime_error("Cannot search loopback");
                choosing=true;
                return;
            }
        }
        c.duel=std::make_unique<Duel>();
        if(!c.duel->begin(c,guest?"127.0.0.1":"",static_cast<unsigned short>(port),coop?&c.setup:nullptr,
                          migration?7:coop?15:3))
            throw std::runtime_error("Cannot start the loopback probe");
        if(coop && !c.lan.host(c.duel->port(),c.arenaChoice,c.setup,0))
            throw std::runtime_error("Cannot advertise on loopback");
        if(coop) c.lan.roster(4,1,true);
        gpuLog(std::format("DUEL {} {}",guest?"GUEST":"HOST",coop?c.lan.discoveryPort():c.duel->port()));
    }
    bool migrationFrame(Client& c) {
        // The script releases both survivors only after receiving both logs.
        if(checked) return std::filesystem::exists("migration.done");
        const auto& d=*c.duel;
        const auto& b=c.battle;
        if(!c.networked) throw std::runtime_error("Lost the migration session");
        if(!d.ready || b.ticks<120) return false;
        if(!guest) {
            c.activate(Pause);
            c.activate(ReturnHome);
            if(c.networked || c.panel!=Panel::Main) throw std::runtime_error("Host did not leave");
            gpuLog("DUEL HOST PASS");
            return true;
        }
        if(!capturedLeader) return false;
        if(d.coordinator()!=1 || d.guest!=(d.seat!=1) || (d.seat!=1 && d.seat!=2))
            throw std::runtime_error("Unexpected coordinator");
        if(!issued) {
            if(c.selected.size()!=2 || !c.orders().setStance(c.selected,Stance::Hold))
                throw std::runtime_error("Cannot order tanks after migration");
            issued=true;
            return false;
        }
        if(b.ticks<156 || d.humans!=6) return false;
        for(int p=0;p<3;++p) {
            const int local=p==d.seat?0:p==0?d.seat:p;
            if(b.settings.colors[local]!=p || b.autoplay[local]!=(p==0))
                throw std::runtime_error("Wrong color or control after migration");
            if(p && std::count_if(b.units.begin(),b.units.end(),[local](const auto& u) {
                return u.team==local && u.role==Role::Tank && u.stance==Stance::Hold;
            })!=2) return false;
        }
        checked=true;
        gpuLog(std::format("DUEL MIGRATED seat={} host={} tick={}",d.seat,d.coordinator(),b.ticks));
        gpuLog("DUEL GUEST PASS");
        return false;
    }
#ifdef _WIN32
    bool frame(HWND window,Client& c) {
#else
    bool frame(NSWindow* window,Client& c) {
#endif
        if(Clock::now()>deadline) throw std::runtime_error("Duel probe timed out");
        if(migration) return migrationFrame(c);
        if(choosing) {
            if(c.lan.games().empty()) return false;
            if(!listed) {
                c.activate(LanRow);
                if(c.duelAddress!="127.0.0.1" || !c.lan.games()[0].allied || c.lan.games()[0].players!=4)
                    throw std::runtime_error("Incorrect cooperative listing");
                listed=true;
                return false;
            }
            c.activate(ConnectDirect);
            choosing=false;
            if(!c.networked || c.lan.active()) throw std::runtime_error("Cannot join listed match");
            gpuLog(std::format("DUEL GUEST {} VIA DISCOVERY",c.duel->port()));
        }
        auto& b=c.battle;
        const int tick=b.ticks;
        if(offlineAt>=0) {
            if(tick<offlineAt+30) return false;
            if(c.networked || !b.autoplay[1] || b.autoplay[0] || b.allied(0,1)!=coop)
                throw std::runtime_error("AI did not take over the correct army");
            gpuLog("DUEL HOST PASS");
            return true;
        }
        if(!c.networked) {
            if(guest || !checked || !c.duel->peerLeft || c.panel!=Panel::Connection)
                throw std::runtime_error("Unexpected duel termination");
            c.activate(FinishOffline);
            offlineAt=tick;
            gpuLog(std::format("DUEL OFFLINE {}",tick));
            return false;
        }
        if(coop && !guest && capturedSlots && c.duel->canFill()) {
            if(c.duel->canStartNow()) throw std::runtime_error("Cannot start without opponents");
            c.activate(StartWithAI);
        }
        if(!c.duel->ready) return false;
        if(tick>20 && !issued) {
            issued=true;
            if(!c.orders().setStance(c.selected,Stance::Hold)) throw std::runtime_error("Tank selection lost");
            if(!guest && !c.orders().build(Structure::Factory,b.bases[0]+Vec3{40.f*titan::coasts[int(b.arena)].side,0,0}))
                throw std::runtime_error("Probe factory could not be placed");
        }
        if(guest && tick>=55 && minimizedAt<0) {
#ifdef _WIN32
            // Use the iconic state on a hidden window. Never activate it or show
            // a taskbar button on the desktop running the test.
            SetWindowLongPtrW(window,GWL_STYLE,GetWindowLongPtrW(window,GWL_STYLE)|WS_MINIMIZE);
            if(!IsIconic(window)) throw std::runtime_error("Window did not enter iconic state");
#else
            // Exercise the hidden-window path without animating into the Dock.
            [window orderOut:nil];
            if(window.visible) throw std::runtime_error("Window did not hide");
#endif
            minimizedAt=tick;
            gpuLog(std::format("DUEL MINIMIZED {}",tick));
        }
        if(guest && !restored && minimizedAt>=0 && tick-minimizedAt>=90) {
#ifdef _WIN32
            SetWindowLongPtrW(window,GWL_STYLE,GetWindowLongPtrW(window,GWL_STYLE)&~LONG_PTR(WS_MINIMIZE));
            if(IsIconic(window)) throw std::runtime_error("Cannot restore hidden window");
#else
            [window orderBack:nil];
            if(!window.visible) throw std::runtime_error("Cannot restore hidden window");
#endif
            restored=true;
            gpuLog(std::format("DUEL RESTORED {}",tick));
        }
        if(!guest && tick>=185 && !dropped) {
            dropped=true;
            c.duel->wire.close();
            gpuLog(std::format("DUEL INTERRUPTION {}",tick));
        }
        if(!recovered && c.notice=="Connection restored") {
            recovered=true;
            gpuLog(std::format("DUEL RECOVERED {}",tick));
        }
        if(!checked && tick>=245) {
            if(b.settings.players!=(coop?4:2) || b.allied(0,1)!=coop || c.lan.active() ||
               b.autoplay[0] || b.autoplay[1] || (coop && (!b.autoplay[2] || !b.autoplay[3])))
                throw std::runtime_error("Wrong alliance or controllers");
            if(!recovered || std::count_if(b.buildings.begin(),b.buildings.end(),[&](const auto& site){
                   return site.team==int(guest) && site.type==Structure::Factory && site.progress>0;
               })!=1 ||
               b.credits[int(guest)]!=1400-spec(Structure::Factory).cost ||
               std::count_if(b.units.begin(),b.units.end(),[](const auto& u) {
                   return u.team<2 && u.role==Role::Tank && u.stance==Stance::Hold;
               })!=4) throw std::runtime_error("Orders lost or duplicated after reconnection");
            checked=true;
            gpuLog(std::format("DUEL CONSISTENT {}",tick));
        }
        // Exercise both halves of a guest-owned pause in separate processes.
        // Chat doubles as an acknowledgement that both menus are responsive.
        if(!coop && checked) {
            if(guest && !requestedPause) {
                c.activate(Pause);
                requestedPause=true;
            }
            if(c.duel->pauseOwner()==1 && !sentMessage && (guest || capturedChat)) {
                if(!guest) c.key(VK_SPACE,false,false);
                if(c.panel!=Panel::Pause || c.canResume()!=guest)
                    throw std::runtime_error("Wrong pause authority");
                c.activate(OpenChat);
                for(auto ch:std::wstring_view(guest?L"One moment, please.":L"Ready when you are."))
                    c.character(ch);
                c.key(VK_RETURN,false,false);
                sentMessage=true;
            }
            if(guest && capturedChat && !requestedResume) {
                c.activate(Resume);
                requestedResume=true;
            }
        }
        if(guest && tick>=285) {
            if(!coop && (!requestedResume || c.panel!=Panel::None))
                throw std::runtime_error("Guest could not resume from shared pause");
            if(!restored) throw std::runtime_error("Iconic path did not advance");
            c.activate(Pause);
            c.activate(ReturnHome);
            if(c.networked || c.panel!=Panel::Main) throw std::runtime_error("Cannot leave duel");
            gpuLog("DUEL GUEST PASS");
            return true;
        }
        return false;
    }
};
} // namespace tc
