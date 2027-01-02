#include "client.hpp"
#include "keys.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {
using namespace tc;
using Clock=std::chrono::steady_clock;
constexpr int cells=Battle::sightSide*Battle::sightSide;
int remote(int p) { return p<2?1-p:p; }

void require(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}

struct Session {
    std::unique_ptr<Client> host=std::make_unique<Client>(),guest=std::make_unique<Client>();
    Battle& a=host->battle;
    Battle& b=guest->battle;

    explicit Session(Skirmish rules) {
        for(auto c:{host.get(),guest.get()}) {
            c->muted=true;
            c->audio.mute(true);
            c->duel=std::make_unique<Duel>();
        }
        const auto arena=rules.compact?compactArena(rules.compact):Arena::Pier;
        host->reset(arena,false,rules);
        guest->reset(Arena::Polar,false);
        require(host->duel->begin(*host,"",0,&host->setup),"listen");
        require(guest->duel->begin(*guest,"127.0.0.1",host->duel->port(),&guest->setup),"connect");
        advance(0);
        require(b.arena==arena && guest->charts.active.arena==arena && guest->charts.active.compact==rules.compact &&
                b.settings.compact==rules.compact && guest->arenaChoice==arena && b.settings.players==rules.players &&
                b.settings.victory==rules.victory && b.night==rules.night,"host map or rules lost");
        for(int p=0;p<rules.players;++p) {
            const auto q=remote(p);
            require(b.settings.alliance[q]==rules.alliance[p] && b.settings.colors[q]==rules.colors[p] &&
                    b.settings.doctrine[q]==rules.doctrine[p] && b.settings.difficulty[q]==rules.difficulty[p] &&
                    b.settings.tactic[q]==rules.tactic[p] && b.settings.positions[q]==rules.positions[p] &&
                    lengthSq(a.bases[p]-b.bases[q])<.01f &&
                    lengthSq(b.startingPoint(q)-b.bases[q])<.01f,"guest roster");
            require(a.autoplay[p]==(p>=2) && b.autoplay[q]==(p>=2),"human or AI control");
        }
    }

    void advance(int target) {
        const auto limit=Clock::now()+std::chrono::seconds(30);
        auto due=[&](Client& c) {
            if(c.battle.winner>=0) return false;
            require(c.networked,"unexpected disconnect");
            return !c.duel->ready || c.battle.ticks<target;
        };
        while(due(*host) || due(*guest)) {
            require(Clock::now()<limit,"turn timeout");
            if(due(*host)) host->tick();
            if(due(*guest)) guest->tick();
            std::this_thread::yield();
        }
        require(a.ticks==target && b.ticks==target,"ticks");
        for(int p=0;p<a.settings.players;++p) {
            int q=remote(p);
            require(a.credits[p]==b.credits[q] && a.defeated[p]==b.defeated[q] &&
                    a.stats[p].built==b.stats[q].built && a.stats[p].income==b.stats[q].income,"economy");
            require(std::equal(a.lastSeen.begin()+p*cells,a.lastSeen.begin()+(p+1)*cells,
                               b.lastSeen.begin()+q*cells),"fog history assigned to another player");
        }
    }

    void destroyBuildings(int player) {
        bool found=false;
        for(auto& site:a.buildings) if(site.team==player) {
            auto other=std::find_if(b.buildings.begin(),b.buildings.end(),[&](const auto& peer) {
                return peer.id==site.id;
            });
            require(other!=b.buildings.end() && other->team==remote(player),"building ownership");
            site.incoming=other->incoming=site.maxHp+1000;
            found=true;
        }
        require(found,"missing buildings");
    }
};

void rejectBadRoster() {
    // The guest must validate even the last AI slot before replacing a game.
    auto c=std::make_unique<Client>();
    c->muted=true;
    c->audio.mute(true);
    c->reset(Arena::Polar,false);
    c->duel=std::make_unique<Duel>();
    c->panel=Panel::Network;
    Transport server;
    require(server.host(0) && c->duel->begin(*c,"127.0.0.1",server.port(),&c->setup),"bad roster fixture");
    const auto limit=Clock::now()+std::chrono::seconds(5);
    bool sent=false;
    while(c->networked) {
        require(Clock::now()<limit,"invalid roster timeout");
        server.poll();
        if(server.connected() && !sent) {
            std::vector<std::uint8_t> offer{0x42,Duel::protocolVersion,std::uint8_t(Arena::Pier),0,0,3,3,1,
                                            0,1,0,0,0, 0,2,0,0,0, 1,3,0,0,255, 0,1,2,3,4,5,6,7};
            offer.resize(offer.size()+16);
            sent=server.send(offer);
        }
        c->tick();
        std::this_thread::yield();
    }
    require(sent && c->panel==Panel::Network && c->battle.arena==Arena::Polar &&
            c->notice=="Incompatible match","bad AI setting replaced the local game");
}

void reconnectKeys() {
    Session s(preset(2));
    s.advance(12);
    // Both clients are at the same turn boundary. Close both endpoints so
    // neither key action depends on the OS delivering a disconnect first.
    for(auto c:{s.host.get(),s.guest.get()}) c->duel->wire.close();
    for(auto c:{s.host.get(),s.guest.get()}) {
        c->tick();
        require(c->panel==Panel::Connection && c->networked && c->duel->recovering(),
                "missing reconnect countdown");
        require(!c->duel->canReplaceMissing(),"cannot keep a two-player match online alone");
    }
    s.guest->key(VK_RETURN,false,false);
    require(!s.guest->networked && !s.guest->duel->recovering() && s.guest->panel==Panel::None &&
            !s.b.autoplay[0] && s.b.autoplay[1] && s.b.ticks==12,"Enter did not continue with AI");
    s.host->key(VK_ESCAPE,false,false);
    require(!s.host->networked && s.host->panel==Panel::Main && !s.host->duel->recovering() &&
            !s.host->duel->secondsLeft(),"leaving retained a reconnect countdown");
}

void allied() {
    auto rules=preset(4,2);
    rules.positions={1,0,3,2,4,5,6,7};
    rules.night=true;
    rules.colors={4,6,0,2,1,3,5,7};
    rules.doctrine={Doctrine::Union,Doctrine::Caravan,Doctrine::Standard,Doctrine::Union};
    rules.difficulty={Difficulty::Normal,Difficulty::Hard,Difficulty::Easy,Difficulty::VeryHard};
    rules.tactic={Tactic::Balanced,Tactic::Rush,Tactic::Fortress,Tactic::Economy};
    Session s(rules);
    require(s.a.canSee(0,s.a.bases[1]) && s.b.canSee(0,s.b.bases[1]) &&
            !s.b.canSee(0,s.b.bases[2]),"allied vision");
    require(s.host->selected.size()==2 && s.guest->selected.size()==2,"tank selection");
    const int first=s.host->selected.front(),second=s.guest->selected.front();
    require(!s.guest->orders().setStance({first},Stance::Hold),"commanded allied army");
    require(s.guest->orders().setStance({second},Stance::Hold),"guest order");
    require(s.host->orders().setStance({first},Stance::Hold),"host order");
    s.advance(1800);
    for(int p:{2,3}) require(s.a.stats[p].built>0,"computer stayed idle");
    require(!s.a.stats[0].built && !s.a.stats[1].built,"autopilot started on human seat");
    s.guest->duel->wire.close();
    s.advance(1860);
    require(s.a.find(second)->stance==Stance::Hold && s.b.find(first)->stance==Stance::Hold,
            "human orders lost on recovery");
    s.host->duel->leave();
    for(int i=0;i<80 && s.guest->networked;++i) s.guest->tick();
    require(!s.guest->networked && s.guest->duel->peerLeft,"missing host departure");
    require(s.guest->panel==Panel::None,"host exit required manual intervention");
    require(s.b.rematch().positions[0]==rules.positions[1],"guest rematch lost starting pad");
    require(lengthSq(s.b.startingPoint(0)-s.b.bases[0])<.01f &&
            lengthSq(s.b.startingPoint(1)-s.b.bases[1])<.01f,"reversed AI raid objectives");
    require(s.b.guestLayout && !s.b.autoplay[0] && s.b.autoplay[1] && s.b.autoplay[2] &&
            s.b.autoplay[3] && s.b.allied(0,1) && s.b.find(first)->stance==Stance::Defensive &&
            s.b.find(second)->stance==Stance::Hold,"offline handover changed seats or player orders");
}

void compactMaps() {
    auto duel=preset(2);
    duel.positions={6,3,2,0,4,5,1,7};
    Session pair(duel);
    pair.advance(60);
    require(pair.b.settings.oreLayer()==1 && pair.a.settings.positions==duel.positions,
            "duel on alternate pads lost its resource layer");
    for(int cap:{2,4}) {
        auto rules=preset(cap,cap/2);
        rules.compact=cap;
        std::swap(rules.positions[0],rules.positions[cap-1]);
        Session session(rules);
        session.advance(60);
    }
}

void results(int count,bool allies) {
    auto rules=preset(count);
    if(allies) rules.alliance[1]=rules.alliance[0];
    Session s(rules);
    s.advance(12);
    // Distinct per-seat sentinels detect swaps that affect neutral fog memory.
    for(int p=0;p<count;++p) {
        s.a.lastSeen[p*cells]=s.b.lastSeen[remote(p)*cells]=p;
    }
    s.advance(30);
    s.destroyBuildings(0);
    s.advance(43);
    require(s.a.defeated[0] && s.b.defeated[1] && s.host->networked && s.guest->networked &&
            s.a.winner<0 && s.b.winner<0,"early loss ended the network game");
    require(s.a.canSee(0,s.a.bases[1]) && s.a.canSee(0,s.a.bases[2])==!allies &&
            s.b.canSee(1,s.b.bases[2])==!allies && !s.b.canSee(0,s.b.bases[2]),
            "spectator vision leaked to allies or hid the remaining battle");
    for(int p=2;p<count;++p) s.destroyBuildings(p);
    s.advance(44);
    require(s.a.winner==1 && s.b.winner==0 && s.a.allied(0,s.a.winner)==allies &&
            !s.host->networked && !s.guest->networked && s.host->panel==Panel::Result &&
            s.guest->panel==Panel::Result,"alliance victory");
    require(s.host->reportSeat==0 && s.guest->reportSeat==1 && s.a.history.size()==s.b.history.size(),
            "network report order and sampling");
    for(int p=0;p<count;++p) {
        const auto color=s.a.color(p);
        const auto& local=s.a.history.back().byColor[color];
        const auto& remote=s.b.history.back().byColor[color];
        require(local.credits==remote.credits && local.units==remote.units &&
                local.totals.lost==remote.totals.lost && local.totals.spent==remote.totals.spent,
                "same report for each commander on both peers");
    }
}
} // namespace

int main() try {
    rejectBadRoster();
    reconnectKeys();
    allied();
    compactMaps();
    results(3,false);
    results(8,true);
    std::puts("Co-op, AI rosters, fog, recovery, spectator and alliance results passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Co-op: %s\n",e.what());
    return 1;
}
