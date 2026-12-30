#include "lan.hpp"
#include "transport.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {
using namespace tc;
using namespace std::chrono_literals;
using Clock=LanDiscovery::Clock;

void check(bool ok,const char* why) {
    if(ok) return;
    std::fprintf(stderr,"LAN: %s\n",why);
    std::exit(EXIT_FAILURE);
}

template<class F> void until(F ready,const char* why) {
    const auto deadline=Clock::now()+4s;
    while(!ready()) {
        check(Clock::now()<deadline,why);
        std::this_thread::sleep_for(1ms);
    }
}

void multiInterfaceTargets() {
    // Synthetic IPv4 rows only. Never open a non-loopback browser in this test.
    using lan_detail::directedBroadcasts;
    constexpr lan_detail::Subnet networks[]{
        {0xc0a80123,0xffffff00,true,true},  // Wi-Fi, 192.168.1.35/24
        {0x0a010909,0xfffffc00,true,true},  // Ethernet, 10.1.9.9/22
        {0xc0a80124,0xffffff00,true,true},  // Alias on the same subnet
        {0xacf00281,0xffffff80,true,true},  // Separate /25
        {0x0a010a25,0xfffffc00,true,true}
    };
    const std::vector<std::uint32_t> expected{0xc0a801ff,0x0a010bff,0xacf002ff};
    check(directedBroadcasts(networks)==expected,"missing or duplicate subnet broadcast");
    constexpr lan_detail::Subnet unusable[]{
        {0xc0a80123,0xffffff00,false,true}, // Down
        {0x0a010909,0xfffffc00,true,false}, // Point-to-point
        {0x7f000001,0xff000000,true,true},  // Loopback
        {0xe0000001,0xffffff00,true,true},  // Multicast
        {0x00000000,0xffffff00,true,true},
        {0xc0a80100,0xffffff00,true,true},
        {0xc0a801ff,0xffffff00,true,true},
        {0xc0a80123,0,true,true},
        {0xc0a80123,0xff00ff00,true,true},
        {0xc0a80123,0xfffffffe,true,true},
        {0xc0a80123,0xffffffff,true,true}
    };
    check(directedBroadcasts(unusable).empty() && directedBroadcasts({}).empty(),
          "unusable addresses prevented fallback");
}

void invitations() {
    check(!makeInvite(0,6000).port && !makeInvite(0xe0010203u,6000).port &&
          !makeInvite(0x7f000001u,0).port,"invalid invite endpoint");
    for(auto ip:{0x01000001u,0x7f000001u,0xc0a80201u,0xdffffffeu}) {
        for(auto port:std::array<unsigned short,3>{1,34127,65535}) {
            const auto sent=makeInvite(ip,port);
            const auto copy=readInvite(sent.code);
            check(copy.address==sent.address && copy.port==port && copy.code==sent.code,
                  "invite did not retain all 48 endpoint bits");
            auto compact=sent.code;
            std::erase(compact,'-');
            check(readInvite(compact).port==port,"compact code");
            for(size_t i=0;i<compact.size();++i) {
                auto typo=compact;
                typo[i]=typo[i]=='1'?'2':'1';
                check(!readInvite(typo).port,"changed invite symbol");
            }
            check(!readInvite(compact+"9").port && !readInvite(compact.substr(0,13)).port,
                  "wrong invite length");
        }
    }
    const auto local=localInvites(52976,true);
    check(local.size()==1 && local[0].address=="127.0.0.1" &&
          readInvite(local[0].code).port==52976,"loopback showed an unrelated adapter");
    check(!readInvite("TC-ZZZZZ-ZZZZZ-00").port,"noncanonical high bits");
    check(!readInvite("TC-00000-00000-00").port,"zero endpoint");
}

void findAndJoin() {
    LanDiscovery server,browser;
    Transport host,guest;
    check(!server.active() && !browser.discoveryPort() && browser.games().empty(),"unexpected socket");
    auto rules=preset(4,2);
    rules.compact=4;
    std::swap(rules.positions[0],rules.positions[3]);
    rules.night=true;
    rules.weatherMode=WeatherMode::Rain;
    rules.victory=VictoryRule::Headquarters;
    check(!server.host(0,Arena::Jungle,rules,0) && !server.host(34127,Arena::Count,rules,0) &&
          !server.host(34127,Arena::Pier,rules,0) &&
          !browser.browse(0,true),"accepted invalid ports or map");
    check(host.host(0) && server.host(host.port(),Arena::Jungle,rules,0),"open loopback game");
    check(server.discoveryPort() && browser.browse(server.discoveryPort(),true),"open browser");
    const auto start=Clock::now();
    until([&]{
        browser.poll(start);
        server.poll(start);
        return !browser.games().empty();
    },"host was not discovered");
    const auto game=browser.games().front();
    check(game.latencyMs==0,"time from discovery query to reply");
    check(host.latencyMs()==-1 && guest.latencyMs()==-1,"unconnected sockets showed latency");
    check(game.port==host.port() && game.address=="127.0.0.1" &&
          game.arena==Arena::Jungle && game.compact==4 && game.players==4 && game.humans==2 && game.joined==1 &&
          game.positions==rules.positions && game.allied && game.night && game.weatherMode==WeatherMode::Rain &&
          game.victory==VictoryRule::Headquarters,"incorrect endpoint or match settings");
    check(guest.join(game.address,game.port),"join advertised TCP port");
    until([&]{
        host.poll(); guest.poll();
        return host.connected() && guest.connected();
    },"TCP handshake");
    server.close();
    browser.poll(start+3999ms);
    check(browser.games().size()==1,"premature expiry");
    browser.poll(start+4s);
    check(browser.games().empty(),"stale lobby");
    browser.close();
    check(!server.active() && !browser.active() && host.connected() && guest.connected(),
          "discovery lifetime affected game transport");
}

void changingRoster() {
    LanDiscovery server,browser;
    auto rules=preset(8,4);
    rules.night=true;
    rules.weatherMode=WeatherMode::Rain;
    check(server.host(34000,Arena::Pier,rules,0),"eight-seat lobby");
    const auto port=server.discoveryPort();
    check(browser.browse(port,true),"eight-seat browser");
    const auto start=Clock::now();
    auto discover=[&](int seconds,int humans,int joined,bool allied) {
        server.roster(humans,joined,allied);
        const auto now=start+std::chrono::seconds(seconds);
        until([&]{
            browser.poll(now);
            server.poll(now);
            if(browser.games().empty()) return false;
            const auto& g=browser.games().front();
            return g.humans==humans && g.joined==joined && g.allied==allied;
        },"stale human roster or alliance");
        const auto& g=browser.games().front();
        check(browser.games().size()==1 && g.night && g.players==8 &&
              g.players-g.humans==8-humans && server.discoveryPort()==port,"changed match metadata");
    };
    discover(0,8,1,true);
    discover(1,8,4,false);
    discover(2,8,7,false);
    server.roster(8,8,false);
    // The full lobby must never refresh the listing before it expires.
    for(int i=0;i<16;++i) {
        browser.poll(start+3s);
        server.poll(start+3s);
        std::this_thread::sleep_for(1ms);
    }
    browser.poll(start+6s);
    check(browser.games().empty(),"advertised a full game");
    discover(7,8,6,true);
    discover(8,5,4,false);
}

void malformedOffers() {
    // Capture a genuine query on a private loopback port, then send altered
    // replies from the expected source. No network interface is broadcast to.
    Transport runtime;
    check(runtime.host(0),"socket subsystem");
    auto fd=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    sockaddr_in local{},from{};
    local.sin_family=AF_INET;
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
#ifdef _WIN32
    int len=sizeof local;
#else
    socklen_t len=sizeof local;
#endif
    check(::bind(fd,reinterpret_cast<sockaddr*>(&local),sizeof local)==0 &&
          getsockname(fd,reinterpret_cast<sockaddr*>(&local),&len)==0,"loopback fixture");
    LanDiscovery browser;
    check(browser.browse(ntohs(local.sin_port),true),"open test browser");
    const auto start=Clock::now();
    browser.poll(start);
    fd_set readers;
    FD_ZERO(&readers);
    FD_SET(fd,&readers);
    timeval timeout{3,0};
    check(select(int(fd)+1,&readers,nullptr,nullptr,&timeout)==1,"no query received");
    std::array<std::uint8_t,27> packet{};
    check(recvfrom(fd,reinterpret_cast<char*>(packet.data()),int(packet.size()),0,
                   reinterpret_cast<sockaddr*>(&from),&len)==26,"unexpected query size");
    auto send=[&](auto data,int n=26) {
        check(sendto(fd,reinterpret_cast<const char*>(data.data()),n,0,
                     reinterpret_cast<sockaddr*>(&from),sizeof from)==n,"send fixture");
    };
    packet[11]=1;
    packet[13]=2;
    packet[16]=2;
    packet[17]=1;
    send(packet); // All zeroes is not a valid permutation.
    for(int i=0;i<maxPlayers;++i) packet[18+i]=std::uint8_t(i);
    send(packet,18);
    send(packet,25);
    send(packet,27);
    for(const int i:{0,4,5,6,12,13,14,15,16,17,18,25}) {
        auto wrong=packet;
        wrong[i]=255;
        if(i<10) wrong[i]=std::uint8_t(packet[i]^1);
        send(wrong);
    }
    auto invalid=packet;
    invalid[16]=3;
    send(invalid); // More human seats than active armies.
    invalid[16]=1;
    send(invalid);
    invalid[16]=2;
    invalid[17]=2;
    send(invalid); // Full.
    invalid[17]=0;
    send(invalid); // Missing host.
    invalid[17]=1;
    invalid[14]=2;
    send(invalid);
    invalid[14]=0;
    invalid[11]=0;
    send(invalid);
    packet[11]=2;
    send(packet);
    until([&]{
        browser.poll(start);
        return !browser.games().empty();
    },"valid offer ignored");
    check(browser.games().size()==1 && browser.games().front().port==2,"malformed offer accepted");
    packet[14]=1;
    send(packet);
    until([&]{
        browser.poll(start);
        return browser.games().front().night;
    },"duplicate did not refresh the listing");
    check(browser.games().size()==1,"duplicate listing");
    for(std::size_t n=0;n<LanDiscovery::capacity+2;++n) {
        packet[11]=std::uint8_t(n+3);
        send(packet);
    }
    until([&]{
        browser.poll(start);
        return browser.games().size()>=LanDiscovery::capacity;
    },"bounded listing did not fill");
    browser.poll(start);
    check(browser.games().size()==LanDiscovery::capacity,"browser exceeded listing limit");
    browser.close();
    check(browser.games().empty() && !browser.discoveryPort(),"resources retained after close");
#ifdef _WIN32
    closesocket(fd);
#else
    ::close(fd);
#endif
}
}

int main() {
    invitations();
    multiInterfaceTargets();
    findAndJoin();
    changingRoster();
    malformedOffers();
    std::puts("LAN subnets, discovery, human rosters, TCP handoff, expiry, malformed replies and capacity passed.");
}
