#include "keys.hpp"
#include "layout_ui.hpp"
#include <algorithm>
#include <charconv>

namespace tc {
namespace {
unsigned short portNumber(std::string_view input) {
    unsigned short port{};
    const auto end=input.data()+input.size();
    const auto result=std::from_chars(input.data(),end,port);
    return result.ec==std::errc{} && result.ptr==end?port:0;
}
}

void Client::resetNetworkSlots(int mask) {
    for(int i=0;i<maxPlayers;++i)
        networkSlots[i]=i>=setup.players?SeatKind::Closed:
                        (mask&(1<<i))?SeatKind::Human:SeatKind::Computer;
}

// Empty seats are absent from the simulation. Keep all settings for active
// commanders together, including colors chosen for non-adjacent slots.
Client::Roster Client::networkRoster() const {
    Roster result{setup,0};
    int active=0;
    const int limit=setup.compact?setup.compact:maxPlayers;
    for(int i=0;i<limit;++i) {
        if(networkSlots[i]!=SeatKind::Closed) active|=1<<i;
        if(networkSlots[i]==SeatKind::Human) result.humans|=1<<i;
    }
    result.keep(active);
    return result;
}

void Client::Roster::keep(int active) {
    auto& s=rules;
    const int original=humans;
    const bool placed=s.positions!=Skirmish{}.positions;
    s.setPlayers(std::popcount(unsigned(active)));
    int next=0;
    humans=0;
    for(int i=0;i<maxPlayers;++i) if(active&(1<<i)) {
        const int n=next++;
        if(original&(1<<i)) humans|=1<<n;
        if(n==i) continue;
        if(placed) std::swap(s.positions[n],s.positions[i]);
        std::swap(s.colors[n],s.colors[i]);
        std::swap(s.alliance[n],s.alliance[i]);
        std::swap(s.doctrine[n],s.doctrine[i]);
        std::swap(s.tactic[n],s.tactic[i]);
        std::swap(s.difficulty[n],s.difficulty[i]);
    }
}

// Local deployment never opens a socket. Discovery is opt-in even when
// the network screen is open, so a private direct host is never listed.
bool Client::lobbyAction(int a) {
    const bool browser=panel==Panel::Network;
    addressFocused=portFocused=replacePort=false;
    if(a==NetworkSetup || a==LobbyBack) {
        lan.close();
        lanPage=0;
        panel=a==NetworkSetup?Panel::Network:Panel::Maps;
        noticeTime=0;
        cancelDrag();
        return true;
    }
    if(a==EightHumans || a==FillClosed || (a>SeatPick && a<SeatPick+maxPlayers)) {
        const int limit=setup.compact?setup.compact:maxPlayers;
        const auto end=networkSlots.begin()+limit;
        std::fill(end,networkSlots.end(),SeatKind::Closed);
        if(a==EightHumans) std::fill(networkSlots.begin(),end,SeatKind::Human);
        else if(a==FillClosed) std::replace(networkSlots.begin(),end,SeatKind::Closed,SeatKind::Computer);
        else {
            if(a-SeatPick>=limit) return true;
            auto& kind=networkSlots[a-SeatPick];
            kind=kind==SeatKind::Closed?SeatKind::Human:kind==SeatKind::Human?SeatKind::Computer:SeatKind::Closed;
        }
        noticeTime=0;
        audio.play(Cue::Select);
        return true;
    }
    if(a==BrowseLan) {
        noticeTime=0;
        lanPage=0;
        if(lan.active()) lan.close();
        else if(!lan.browse()) commandMessage("LAN search unavailable",true);
        return true;
    }
    if(a==LanPrev || a==LanNext) {
        const int lastPage=std::max(0,int(lan.games().size())-1)/lanRows;
        lanPage=std::clamp(lanPage+(a==LanNext?1:-1),0,lastPage);
        return true;
    }
    if(a>=LanRow && a<LanRow+lanRows) {
        const int index=lanPage*lanRows+a-LanRow;
        if(index<int(lan.games().size())) {
            // Copy the endpoint. If a listing expires, a click on Join must
            // never silently switch the user's choice to a different host.
            const auto& game=lan.games()[index];
            duelAddress=game.address;
            networkPort=std::to_string(game.port);
            noticeTime=0;
            audio.play(Cue::Select);
        }
        return true;
    }
    const bool hosting=a==HostGame || a==HostDirect || a==HostLan;
    const bool joining=a==JoinGame || a==ConnectDirect;
    if(a==PeerAddress || a==LobbyAddress || (joining && duelAddress.empty())) {
        addressFocused=true;
        return true;
    }
    if(a==LobbyPort) {portFocused=replacePort=true;return true;}
    if(!hosting && !joining) return true;
    const auto roster=browser && hosting?networkRoster():Roster{setup,3};
    const bool custom=hosting && (!charts.chosenFile.empty() ||
        charts.choice!=stockMap(arenaChoice,roster.rules.compact));
    if(hosting && (!roster.valid() || custom)) {
        commandMessage(custom?"Select a stock map to host.":
            roster.humans<=1?"Reserve a seat for another player.":"Choose at least two teams.",true);
        return true;
    }
    const auto port=browser?portNumber(networkPort):Duel::defaultPort;
    if(!port) {
        commandMessage("Use a port from 1 to 65535.",true);
        portFocused=replacePort=true;
        return true;
    }
    auto session=std::make_unique<Duel>();
    if(!session->begin(*this,hosting?std::string{}:duelAddress,port,&roster.rules,roster.humans)) {
        commandMessage(hosting?"Port unavailable":"Check the IPv4 address",true);
        return true;
    }
    lan.close();
    if(a==HostLan && !lan.host(port,arenaChoice,roster.rules)) {
        session->leave();
        networked=false;
        panel=Panel::Network;
        commandMessage("LAN hosting unavailable. Use direct IP.",true);
        return true;
    }
    if(a==HostLan) {
        const auto next=std::countr_zero(unsigned(roster.humans&~1));
        lan.roster(session->humanCount(),1,roster.rules.alliance[next]==roster.rules.alliance[0]);
    }
    duel=std::move(session);
    return true;
}

void Client::lobbyKey(int key) {
    if(key==VK_ESCAPE || key==VK_F2) {lobbyAction(LobbyBack);return;}
    if(key==VK_TAB) {lobbyAction(addressFocused?LobbyPort:LobbyAddress);return;}
    if(key==VK_RETURN) {lobbyAction(ConnectDirect);return;}
    if(!portFocused && !addressFocused) {
        if(key==VK_LEFT || key==VK_RIGHT) lobbyAction(key==VK_LEFT?LanPrev:LanNext);
        return;
    }
    auto& field=portFocused?networkPort:duelAddress;
    if(key==VK_BACK) {
        if(replacePort) field.clear();
        else if(!field.empty()) field.pop_back();
        replacePort=false;
        return;
    }
    if(key>=VK_NUMPAD0 && key<=VK_NUMPAD9) key='0'+key-VK_NUMPAD0;
    if(key>='0' && key<='9') {
        if(replacePort) field.clear();
        replacePort=false;
        if(field.size()<(portFocused?5u:15u)) field+=char(key);
    } else if(addressFocused && field.size()<15 && (key==VK_OEM_PERIOD || key==VK_DECIMAL || key==VK_SPACE))
        field+='.';
}
} // namespace tc
