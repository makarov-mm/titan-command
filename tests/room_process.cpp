#include "client.hpp"
#include "relay.hpp"
#include "map_roster.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {
using namespace tc;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;

void require(bool ok,const char* why) {
    if(!ok) throw std::runtime_error(why);
}

void exercise(unsigned short port,int peers,std::string url={},std::string code={}) {
    const int allSeats=(1<<peers)-1;
    const auto deadline=Clock::now()+(url.empty()?65s:110s);
    const bool hosting=url.empty()?!port:code=="host";
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.muted=true;
    c.audio.mute(true);
    c.duel=std::make_unique<Duel>();
    auto& d=*c.duel;
    auto& b=c.battle;
    auto rules=preset(maxPlayers);
    rules.victory=VictoryRule::Headquarters;
    if(!url.empty()) {
        auto via=std::make_shared<RoomRelay>();
        if(hosting) {
            c.reset(Arena::Pier,false,rules);
            require(via->host(url,true,stockIndex(c.arenaChoice,c.setup.compact),
                              c.setup.players,peers),"relay host");
        } else {
            c.reset(Arena::Polar);
            require(via->join(url,code),"relay join");
        }
        while(via->state()!=RoomRelay::Member) {
            require(Clock::now()<deadline,"relay timeout");
            via->poll();
            require(via->state()!=RoomRelay::Failed,via->error());
            std::this_thread::sleep_for(1ms);
        }
        require((via->id()==1)==hosting,"relay identity");
        require(d.begin(c,"",0,&c.setup,allSeats,via),"open relay session");
        if(hosting) {
            std::ofstream out("listener.tmp");
            out<<via->code();
            out.close();
            require(bool(out),"write room code");
            fs::rename("listener.tmp","listener.txt");
        }
    } else if(!port) {
        c.reset(Arena::Pier,false,rules);
        require(d.begin(c,"",0,&c.setup,allSeats),"listen");
        std::ofstream out("listener.tmp");
        out<<d.port();
        out.close();
        require(bool(out),"write port");
        fs::rename("listener.tmp","listener.txt");
    } else {
        c.reset(Arena::Polar);
        require(d.begin(c,"127.0.0.1",port,&c.setup),"join");
    }
    auto advance=[&](int limit) {
        while(!d.ready || b.ticks<limit) {
            require(Clock::now()<deadline,"turn timeout");
            const int tick=b.ticks;
            c.tick();
            if(!c.networked) throw std::runtime_error("disconnected at "+std::to_string(tick)+" "+c.notice);
            if(b.ticks==tick) std::this_thread::sleep_for(1ms);
        }
    };
    advance(12);
    const int ownSeat=d.seat;
    require(ownSeat>=0 && ownSeat<peers && (ownSeat==0)==hosting,"assigned seat");
    auto checkRoster=[&](int first) {
        require(c.networked && d.ready && d.seat==ownSeat && d.guest==(ownSeat!=first),"wrong host or seat");
        require(d.internet()==!url.empty(),"transport changed during game");
        require(d.humans==(first?allSeats&~1:allSeats) && b.settings.players==maxPlayers &&
                b.arena==Arena::Pier && b.settings.colors[0]==ownSeat,"wrong roster");
        for(int p=0;p<maxPlayers;++p) {
            const int local=p==ownSeat?0:p==0?ownSeat:p;
            require(b.settings.colors[local]==p && b.autoplay[local]==(p<first || p>=peers),"wrong controller");
        }
    };
    checkRoster(0);

    // Every client commands its tanks. Three Riflemen additionally encode
    // the issuing seat in their stances, so a misrouted order cannot pass.
    std::vector<int> ids;
    int index=0;
    for(const auto& u:b.units) if(!u.team) {
        if(u.role==Role::Tank) ids.push_back(u.id);
        else if(u.role==Role::Rifleman && (ownSeat&(1<<index++))) ids.push_back(u.id);
    }
    require(index==3 && c.orders().setStance(ids,Stance::Hold),"local order rejected");
    auto checkOrders=[&](int first,Stance stance) {
        checkRoster(first);
        std::array<int,maxPlayers> tanks{},infantry{};
        for(const auto& u:b.units) {
            const int seat=b.settings.colors[u.team];
            if(seat<first || seat>=peers) continue;
            if(u.role==Role::Tank && u.stance==stance) ++tanks[seat];
            if(u.role==Role::Rifleman) {
                const bool ordered=(seat&(1<<infantry[seat]++))!=0;
                require(u.stance==(ordered?stance:Stance::Defensive),"wrong infantry orders");
            }
        }
        for(int p=first;p<peers;++p)
            require(tanks[p]==2 && infantry[p]==3,"missing remote army or order");
    };
    // Only align processes inside a six-tick window. No simulation data,
    // orders or migration addresses pass through these files.
    auto barrier=[&](int first) {
        const auto marker=[&](int seat){return "phase-"+std::to_string(first)+"-"+std::to_string(seat)+".ready";};
        require(bool(std::ofstream(marker(ownSeat))),"cannot mark endpoint");
        for(int i=first;i<peers;++i) while(!fs::exists(marker(i))) {
            require(Clock::now()<deadline,"not all players reached the endpoint");
            std::this_thread::sleep_for(5ms);
        }
    };
    advance(181);
    checkOrders(0,Stance::Hold);
    std::printf("INITIAL seat=%d orders=%d tick=%d\n",ownSeat,peers,b.ticks);
    std::fflush(stdout);
    barrier(0);
    if(ownSeat==0) {
        d.close(); // Drop the transport without sending Leave.
        std::puts("PASS host=closed");
        return;
    }

    advance(270);
    checkRoster(1);
    require(c.orders().setStance(ids,Stance::Aggressive),"order after migration rejected");
    advance(301);
    checkOrders(1,Stance::Aggressive);
    barrier(1);
    for(auto& site:b.buildings) if(site.type==Structure::HQ && b.settings.colors[site.team]!=7)
        site.incoming=site.maxHp+1000;
    c.tick();
    require(!c.networked && c.panel==Panel::Result && b.winner>=0 &&
            b.settings.colors[b.winner]==7 && (b.winner==0)==(ownSeat==7),"wrong result");
    std::printf("PASS seat=%d host=1 orders=%d tick=%d winner=7\n",ownSeat,peers-1,b.ticks);
}
} // namespace

int main(int argc,char** argv) try {
    if(argc==5 && std::string_view(argv[1])=="--relay") {
        const std::string_view peers(argv[4]);
        require(peers=="4" || peers=="8","expected four or eight clients");
        exercise(0,peers=="4"?4:maxPlayers,argv[2],argv[3]);
        return 0;
    }
    require(argc==2 || (argc==3 && std::string_view(argv[2])=="4"),"expected loopback port and optional 4");
    const std::string_view input(argv[1]);
    unsigned short port{};
    const auto end=input.data()+input.size();
    const auto parsed=std::from_chars(input.data(),end,port);
    require(parsed.ec==std::errc{} && parsed.ptr==end,"invalid loopback port");
    exercise(port,argc==3?4:maxPlayers);
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Room probe: %s\n",e.what());
    return 1;
}
