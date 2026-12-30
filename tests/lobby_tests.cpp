#include "keys.hpp"
#include "launch.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {
using namespace tc;
void check(bool value,const char* why) {
    if(!value) {std::fprintf(stderr,"Lobby: %s\n",why);std::exit(1);}
}
void click(Client& c,int id) {
    const auto box=LayoutUI(c).px(LayoutUI(c).box(id));
    c.pointer({box.x+box.w*.5f,box.y+box.h*.5f});
    check(c.action(c.cursor)==id,"incorrect hit test");
    c.press(0,false);
    c.release(0,false);
}
void controls(Client& c) {
    for(auto res:{Vec2{960,540},Vec2{1920,1080},Vec2{3440,1440}}) {
        c.camera.width=res.x;c.camera.height=res.y;
        for(int i=0;i<formationCount;++i) {
            click(c,Preset+i);
            const int count=c.setup.players;
            click(c,NetworkSetup);
            check(c.panel==Panel::Network && !c.networked && !c.lan.active(),"implicit discovery");
            const auto initial=c.networkRoster();
            check(initial.humans==3 && initial.rules.players==count,"initial roster");
            click(c,EightHumans);
            check(c.networkRoster().humans==255 && c.networkRoster().rules.players==8,"eight people");
            click(c,SeatPick+2);
            click(c,SeatPick+2);
            click(c,SeatPick+4);
            const auto mixed=c.networkRoster();
            check(mixed.rules.players==7 && mixed.humans==119 &&
                  mixed.rules.colors[2]==c.setup.colors[3] && mixed.rules.colors[6]==c.setup.colors[7] &&
                  mixed.rules.alliance[3]==c.setup.alliance[4],"closed seat shifted wrong player");
            click(c,FillClosed);
            check(c.networkRoster().rules.players==8 && c.networkRoster().humans==235,"optional AI fill");
            click(c,LobbyPort);
            for(char ch:std::string("65536")) c.key(ch,false,false);
            click(c,HostLan);
            check(!c.networked && !c.lan.active() && c.panel==Panel::Network,"invalid port");
            click(c,LobbyBack);
            check(c.panel==Panel::Maps && count==c.setup.players,"return changed lineup");
        }
    }
    click(c,Preset);
    c.key('N',false,false);
    click(c,SeatPick+1);
    click(c,HostDirect);
    check(!c.networked && c.notice=="Reserve a seat for another player.","no human guest");
    click(c,SeatPick+1);
    click(c,SeatPick+1);
    click(c,LobbyAddress);
    for(char ch:std::string("127.0.0.1")) c.key(ch=='.'?VK_OEM_PERIOD:ch,false,false);
    c.key(VK_TAB,false,false);
    for(char ch:std::string("34127")) c.key(VK_NUMPAD0+ch-'0',false,false);
    check(c.duelAddress=="127.0.0.1" && c.networkPort=="34127","numeric entry");
    c.key(VK_ESCAPE,false,false);
    c.charts.chosenFile="custom.tcmap";
    click(c,NetworkSetup);
    click(c,HostDirect);
    check(!c.networked && c.notice=="Select a stock map to host.","custom map hosting");
    click(c,LobbyBack);
    c.charts.chosenFile.clear();
}
void compactRoster() {
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    for(int cap:{2,4}) {
        c.setup=preset(cap);
        c.setup.compact=cap;
        std::swap(c.setup.positions[0],c.setup.positions[cap-1]);
        c.resetNetworkSlots();
        c.lobbyAction(EightHumans);
        c.lobbyAction(SeatPick+cap);
        c.lobbyAction(FillClosed);
        const auto roster=c.networkRoster();
        check(roster.valid() && roster.rules.players==cap && roster.humans==(1<<cap)-1 &&
              roster.rules.positions==c.setup.positions,"compact seat capacity");
    }
    c.lobbyAction(SeatPick+1);
    c.lobbyAction(SeatPick+1);
    const auto roster=c.networkRoster();
    check(roster.valid() && roster.rules.players==3 && roster.rules.startIndex(0)==c.setup.startIndex(0) &&
          roster.rules.startIndex(1)==c.setup.startIndex(2) && roster.rules.startIndex(2)==c.setup.startIndex(3),
          "closed seat moved a surviving player");
    c.setup=preset(2);
    c.setup.positions={7,5,2,3,4,1,6,0};
    c.resetNetworkSlots();
    c.lobbyAction(FillClosed);
    const auto expanded=c.networkRoster();
    check(expanded.valid() && expanded.rules.players==8 &&
          expanded.rules.startIndex(0)==c.setup.startIndex(0) &&
          expanded.rules.startIndex(1)==c.setup.startIndex(1),"adding AI moved a human start");
}
void matchChat(Client& c,Client& host) {
    click(c,OpenChat);
    check(c.chatting && c.panel==Panel::None,"open chat from network sidebar");
    const bool muted=c.muted;
    c.key('M',false,false);
    c.key(VK_SPACE,false,false);
    c.key(VK_F2,false,false);
    check(c.muted==muted && c.panel==Panel::None && !c.duel->pauseRequested(),"chat leaked a shortcut");
    for(wchar_t ch:std::wstring_view(L"Привіт ü")) c.character(ch);
    c.key(VK_BACK,false,false);
    c.character(L'Я');
    c.character(L'\r');
    check(c.chatDraft=="Привіт Я","chat backspace split a UTF-8 character");
    c.key(VK_RETURN,false,false);
    check(!c.chatting && c.chatDraft.empty(),"chat send did not close the editor");
    const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while(c.duel->chat().empty() || host.duel->chat().empty()) {
        check(std::chrono::steady_clock::now()<limit && c.networked && host.networked,"chat delivery");
        c.tick();host.tick();
        std::this_thread::yield();
    }
    for(auto* player:{&c,&host}) {
        const auto& log=player->duel->chat();
        check(log.size()==1 && log.front().seat==c.duel->seat && log.front().text=="Привіт Я",
              "wrong chat author, content or echo count");
    }

    host.activate(Pause);
    while(c.panel!=Panel::Pause || c.battle.ticks!=host.battle.ticks) {
        check(std::chrono::steady_clock::now()<limit && c.networked && host.networked,"pause before chat");
        c.tick();host.tick();
        std::this_thread::yield();
    }
    // Disabled controls keep their solo positions and stay visible to the
    // guest. They must never overlap a live button or forward a click.
    c.hud.vertices=&c.frame.overlay;
    c.frame.overlay.clear();
    c.drawPanel();
    const LayoutUI layout(c);
    for(int id:{Resume,Restart,Auto}) {
        const auto bounds=layout.px(layout.box(id));
        const Vec2 center{bounds.x+bounds.w*.5f,bounds.y+bounds.h*.5f};
        check(c.action(center)==Block,"disabled pause button accepted input");
        int corners=0;
        for(const auto& v:c.frame.overlay)
            if(v.color==chrome::disabled && bounds.contains(v.position)) ++corners;
        check(corners==6,"missing rectangular disabled pause button");
    }
    for(int id:{int(ReturnHome),int(OpenSettings),int(Exit)}) {
        const auto bounds=layout.px(layout.box(id));
        check(c.action({bounds.x+bounds.w*.5f,bounds.y+bounds.h*.5f})==id,"covered pause action");
    }
    const int paused=c.battle.ticks;
    c.key(VK_ESCAPE,false,false);
    c.activate(Resume);
    check(c.panel==Panel::Pause && !c.canResume(),"guest bypassed another player's pause");
    click(c,OpenSettings);
    c.key(VK_ESCAPE,false,false);
    check(c.panel==Panel::Pause,"settings escaped the shared pause");
    c.key(VK_RETURN,false,false);
    for(int i=1;i<Duel::chatLimit;++i) c.character(L'w');
    c.character(L'Я');
    check(c.chatting && c.chatDraft.size()==Duel::chatLimit-1,"byte limit split a glyph");
    c.character(L'x');
    c.character(L'y');
    check(c.chatDraft.size()==Duel::chatLimit && c.chatDraft.back()=='x',"chat byte limit");
    c.hud.vertices=&c.frame.overlay;
    for(auto& face:c.hud.glyphs) for(auto& glyph:face) glyph.advance=36;
    for(auto res:{Vec2{960,540},Vec2{1920,1080},Vec2{3440,1440}}) {
        c.camera.resize(res.x,res.y);
        c.frame.overlay.clear();
        c.drawChat();
        check(!c.frame.overlay.empty(),"empty pause chat");
        for(const auto& v:c.frame.overlay)
            check(v.position.x<res.x*.5f-255*c.scale() && v.position.y>=0,"chat overlaps pause controls");
    }
    c.key(VK_ESCAPE,false,false);
    check(!c.chatting && c.chatDraft.empty() && c.panel==Panel::Pause && c.duel->chat().size()==1,
          "canceling chat resumed the game or sent the draft");
    click(c,OpenChat);
    c.character(L'!');
    click(c,OpenChat);
    while(host.duel->chat().size()<2 || c.duel->chat().size()<2) {
        check(std::chrono::steady_clock::now()<limit && c.networked && host.networked,"paused chat delivery");
        c.tick();host.tick();
        std::this_thread::yield();
    }
    check(host.duel->chat().back().text=="!" && c.battle.ticks==paused && host.battle.ticks==paused,
          "sending chat while paused advanced the match");
    click(c,OpenChat);
    click(c,ReturnHome);
    check(c.panel==Panel::Main && !c.chatting && !c.networked,"chat blocked leaving the paused match");
}
void joinWithInvite() {
    auto owner=std::make_unique<Client>();
    auto visitor=std::make_unique<Client>();
    auto& host=*owner;
    auto& guest=*visitor;
    for(Client* c:{&host,&guest}) {
        c->audio.mute(true);
        c->reset(Arena::Pier);
        c->togglePanel(Panel::Maps);
        click(*c,Preset+1);
        click(*c,NetworkSetup);
    }
    host.duel=std::make_unique<Duel>();
    check(host.duel->begin(host,"",0,&host.setup,7),"invite listener");
    const auto* invitation=host.duel->invite();
    check(invitation && !host.duel->multipleInvites() && invitation->port==host.duel->port(),
          "waiting host has no invite code");
    click(guest,LobbyAddress);
    guest.networkPort="0";
    for(char ch:invitation->code) guest.key(ch,false,false);
    guest.key(VK_BACK,false,false);
    click(guest,ConnectDirect);
    check(!guest.networked && guest.panel==Panel::Network &&
          guest.notice=="Check the invite code.","incomplete invite opened a connection");
    guest.key(invitation->code.back(),false,false);
    click(guest,ConnectDirect);
    check(guest.networked && guest.duel->address()=="127.0.0.1" && guest.duel->port()==host.duel->port(),
          "invite must override the separate TCP field");
    const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(guest.duel->joinedCount()!=2) {
        check(std::chrono::steady_clock::now()<limit && guest.networked && host.networked,
              "invite waiting room timed out");
        host.tick();guest.tick();
        std::this_thread::yield();
    }
    check(guest.duel->lobbyLatency()>=0 && (host.duel->lobbyLatency()>=0 || host.duel->wire.latencyMs()<0) &&
          !guest.duel->invite(),"guest latency or invite visibility");
    host.activate(StartWithAI);
    while(!guest.duel->ready || !host.duel->ready) {
        check(std::chrono::steady_clock::now()<limit && guest.networked && host.networked,
              "invite launch timed out");
        host.tick();guest.tick();
        std::this_thread::yield();
    }
    check(!host.duel->invite() && host.battle.autoplay[2] && !host.battle.autoplay[1],
          "invited guest or computer seats changed on launch");
}

void discovery(Client& c) {
    Client host;
    host.audio.mute(true);
    host.reset(Arena::Pier);
    host.togglePanel(Panel::Maps);
    click(host,Preset+1);
    click(host,NetworkSetup);
    host.duel=std::make_unique<Duel>();
    check(host.duel->begin(host,"",0,&host.setup),"loopback listener");
    check(host.lan.host(host.duel->port(),host.arenaChoice,host.setup,0),"loopback advertising");
    click(c,NetworkSetup);
    check(c.lan.browse(host.lan.discoveryPort(),true),"loopback search");
    const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(c.lan.games().empty()) {
        check(std::chrono::steady_clock::now()<limit,"discovery timeout");
        c.update(.01f);host.update(.01f);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(c.lan.games()[0].allied && c.lan.games()[0].players==4,"incorrect listing");
    click(c,LanRow);
    check(c.duelAddress=="127.0.0.1" && c.networkPort==std::to_string(host.duel->port()) && !c.networked,
          "listing selection");
    click(c,ConnectDirect);
    check(!c.lan.active() && c.networked && c.panel==Panel::Connection,"join");
    while(!c.duel->ready || !host.duel->ready) {
        check(std::chrono::steady_clock::now()<limit && c.networked && host.networked,"connection timeout");
        c.tick();host.tick();
        std::this_thread::yield();
    }
    host.update(.01f);
    check(!host.lan.active() && c.battle.settings.players==4 && c.battle.allied(0,1) &&
          c.battle.arena==Arena::Pier && c.battle.autoplay[2] && !c.battle.autoplay[1],"allied setup");
    matchChat(c,host);
}
}
int main() {
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.reset(Arena::Polar);
    c.togglePanel(Panel::Maps);
    controls(c);
    compactRoster();
    joinWithInvite();
    discovery(c);
    std::puts("Lobby controls, discovery, cooperative join and match chat passed.");
}
