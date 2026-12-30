#include "keys.hpp"
#include "layout_ui.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {
using namespace tc;
using namespace std::chrono_literals;
void check(bool value,const char* why) {
    if(!value) throw std::runtime_error(why);
}
void click(Client& c,int id) {
    const auto box=LayoutUI(c).px(LayoutUI(c).box(id));
    c.pointer({box.x+box.w*.5f,box.y+box.h*.5f});
    check(c.action(c.cursor)==id,"incorrect lobby hit test");
    c.press(0,false);
    c.release(0,false);
}
struct Match {
    std::vector<std::unique_ptr<Client>> clients;
    std::string url;
    Client& open(int seats=3) {
        auto& c=*clients.emplace_back(std::make_unique<Client>());
        c.muted=true;
        c.audio.mute(true);
        c.camera.width=1920;
        c.camera.height=1080;
        c.reset(Arena::Pier,false,preset(4));
        c.panel=Panel::Maps;
        c.internetLobby.url=url;
        click(c,NetworkSetup);
        c.resetNetworkSlots(seats);
        click(c,InternetTab);
        check(!c.internetLobby.service && !c.lan.active(),"unexpected network request on tab switch");
        return c;
    }
    template<class Predicate> void until(Predicate done,const char* why) {
        const auto limit=std::chrono::steady_clock::now()+20s;
        while(!done()) {
            for(auto& c:clients) {
                c->update(.002f);
                if(c->networked) c->tick();
            }
            if(std::chrono::steady_clock::now()>limit) {
                for(auto& c:clients)
                    std::fprintf(stderr,"network=%d tick=%d panel=%d notice=%s\n",
                        c->networked,c->battle.ticks,int(c->panel),c->notice.c_str());
                throw std::runtime_error(why);
            }
            std::this_thread::sleep_for(2ms);
        }
    }
    void list(Client& c) {
        click(c,BrowseLan);
        until([&]{return !c.internetLobby.busy();},"directory timeout");
        check(c.internetLobby.service && c.internetLobby.service->state()==RoomRelay::Directory,"directory unavailable");
    }
    void invite(Client& c,std::string_view code) {
        click(c,LobbyAddress);
        for(char key:code) c.lobbyKey(key);
        check(c.internetLobby.code==code,"code entry");
        c.lobbyKey(VK_RETURN);
    }
    void exercise() {
        auto& host=open(7);
        auto& map=host.charts.choice;
        map.name="Night Works";
        host.charts.chosenFile="night-works.tcmap";
        for(int x=-90;x<=90 && map.terrain.empty();x+=10)
            map.paint(TerrainTool::Road,{float(x),0,0});
        check(!map.terrain.empty() && map.valid(),"custom terrain");
        const auto expected=map;
        click(host,HostLan);
        until([&]{return host.networked;},"create public");
        const auto code=std::string(host.duel->roomCode());
        check(RoomRelay::validCode(code) && !host.duel->invite(),"host exposed an address");
        auto& guest=open();
        list(guest);
        const auto& rooms=guest.internetLobby.service->rooms();
        check(rooms.size()==1 && rooms[0].map==customMapCode && rooms[0].code==code && rooms[0].players==4 &&
              rooms[0].humans==3 && rooms[0].joined==1,"public room metadata");
        click(guest,LanRow);
        click(guest,ConnectDirect);
        until([&]{return host.duel->joinedCount()==2;},"join by list");
        auto& second=open();
        invite(second,code);
        until([&]{return second.battle.ticks>=15 && guest.battle.ticks>=15 && host.battle.ticks>=15;},"join by code");
        for(const auto& c:clients) {
            check(c->networked && c->duel->internet() && c->duel->humans==7,"wrong roster");
            check(c->charts.active==expected && c->charts.activeFile.empty(),"custom map not transferred in memory");
        }
        check(guest.duel->setPaused(true),"guest pause");
        until([&]{return host.duel->pauseOwner()==1 && second.duel->pauseOwner()==1 &&
                          guest.duel->pauseOwner()==1;},"shared pause");
        check(!host.duel->setPaused(false) && !second.duel->setPaused(false),"pause ownership");
        check(guest.duel->say("Hold fire"),"chat");
        until([&]{return !second.duel->chat().empty();},"chat relay");
        check(second.duel->chat().back().text=="Hold fire" && second.duel->chat().back().seat==1,"wrong chat");
        check(guest.duel->setPaused(false),"guest resume");
        until([&]{return second.battle.ticks>=45 && guest.battle.ticks>=45 && host.battle.ticks>=45;},"resume");
        // Ask the isolated server to break the guest WebSocket. The client
        // must resume its original identity and replay the pending turn.
        std::puts("DROP GUEST");
        std::fflush(stdout);
        until([&]{return guest.duel->recovering();},"guest did not detect relay loss");
        const int resumeTick=guest.battle.ticks+25;
        until([&]{return guest.duel->ready && guest.battle.ticks>=resumeTick &&
                          second.battle.ticks>=resumeTick && host.battle.ticks>=resumeTick;},"guest rejoin");
        check(guest.duel->seat==1 && guest.duel->coordinator()==0 && host.duel->humans==7,
              "reconnect lost seat or replaced host");
        auto& extra=open();
        list(extra);
        check(extra.internetLobby.service->rooms().empty(),"started room listed");
        invite(extra,code);
        until([&]{return !extra.internetLobby.busy();},"locked join");
        check(!extra.networked && extra.notice=="Room unavailable.","locked room accepted a late player");
        click(extra,LocalTab);
        check(!extra.internetLobby.enabled && !extra.internetLobby.service,"switch back to LAN");
        click(extra,InternetTab);
        click(extra,HostDirect);
        until([&]{return extra.networked;},"create private");
        auto& privateGuest=open();
        list(privateGuest);
        check(privateGuest.internetLobby.service->rooms().empty(),"private room listed");
        invite(privateGuest,extra.duel->roomCode());
        until([&]{return privateGuest.battle.ticks>=15 && extra.battle.ticks>=15;},"private join");
        check(host.networked && host.battle.ticks>45,"other game interrupted");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==2,"expected isolated test server");
    Match match;
    match.url=argv[1];
    match.exercise();
    std::puts("Public and private room controls, map transfer, pause and chat passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Internet lobby: %s\n",e.what());
    return 1;
}
