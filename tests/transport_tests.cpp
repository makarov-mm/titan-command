#include "transport.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {
using tc::Transport;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* why) {
    if(ok) return;
    std::fprintf(stderr,"Transport: %s\n",why);
    std::exit(EXIT_FAILURE);
}
template<class F> void until(F ready,const char* why) {
    using namespace std::chrono;
    const auto deadline=steady_clock::now()+seconds(6);
    while(!ready()) {
        check(steady_clock::now()<deadline,why);
        std::this_thread::sleep_for(milliseconds(1));
    }
}
void joinPair(Transport& host,Transport& guest) {
    check(host.port()!=0 && !host.connected() && host.remoteAddress().empty(),"bound loopback port");
    Transport other;
    check(!other.rehost(host.port(),true),"duplicate listener accepted");
    check(guest.join("127.0.0.1",host.port()),"nonblocking join");
    until([&]{
        host.poll(); guest.poll();
        check(!host.failed() && !guest.failed(),"peer hello");
        return host.connected() && guest.connected();
    },"handshake timed out");
    check(host.remoteAddress()=="127.0.0.1" && guest.remoteAddress()=="127.0.0.1","peer IPv4 addresses");
}
void connectPair(Transport& host,Transport& guest) {
    check(host.host(0),"ephemeral loopback listener");
    joinPair(host,guest);
}
void reconnect() {
    Transport host,guest;
    connectPair(host,guest);
    const auto port=host.port();
    const Bytes first{1,2},last{3,4};
    Bytes received;
    for(int attempt=0;attempt<3;++attempt) {
        check(host.send(first) && host.send(last),"send final frames");
        host.poll();
        host.close();
        check(host.rehost(port,true) && host.port()==port,"immediate reopen before guest sees EOF");
        // Repeated transport polling must not discard queued messages at EOF.
        for(int i=0;i<8;++i) {
            guest.poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        until([&]{ guest.poll();return guest.receive(received); },"first frame lost at EOF");
        check(received==first,"first frame corrupted");
        until([&]{ guest.poll();return guest.receive(received); },"last frame lost at EOF");
        check(received==last,"last frame corrupted");
        until([&]{ guest.poll();return guest.failed(); },"EOF was not reported after last frame");
        joinPair(host,guest);
        check(!guest.receive(received) && !host.receive(received),"stale data after reconnect");
    }
}
void fullRoom() {
    constexpr int seats=7;
    Transport listener;
    std::array<Transport,seats> clients,links;
    check(listener.hostEphemeral(true) && listener.port()!=0,"ephemeral multi-peer listener");
    const auto port=listener.port();
    check(!listener.accept(listener) && !listener.accept(links[0]) && !listener.failed(),
          "accept without a pending peer");
    for(auto& c:clients) check(c.join("127.0.0.1",port),"simultaneous join");
    auto pollAll=[&] {
        for(auto& c:clients) c.poll();
        for(auto& link:links) link.poll();
    };
    int accepted=0;
    until([&]{
        while(accepted<seats && listener.accept(links[accepted])) ++accepted;
        pollAll();
        if(accepted<seats) return false;
        for(int i=0;i<seats;++i) if(!clients[i].connected() || !links[i].connected()) return false;
        return true;
    },"seven simultaneous handshakes");
    check(!listener.connected() && !listener.failed() && listener.port()==port,"listener was consumed");

    // TCP accept order need not match the order of the join calls.
    for(std::uint8_t i=0;i<seats;++i) check(clients[i].send(Bytes{i}),"identify guest");
    std::array<int,seats> index;
    index.fill(-1);
    Bytes data;
    int identified=0;
    until([&]{
        pollAll();
        for(int i=0;i<seats;++i) if(links[i].receive(data)) {
            check(data.size()==1 && data[0]<seats && index[data[0]]==-1,"duplicated guest");
            index[data[0]]=i;
            ++identified;
        }
        return identified==seats;
    },"identify all peers");

    auto& dropped=links[index[3]];
    clients[3].close();
    until([&]{dropped.poll();return dropped.failed();},"guest disconnect");
    check(clients[3].join("127.0.0.1",port),"rejoin on the same listener");
    check(!listener.accept(links[index[4]]),"newcomer replaced active peer");
    Transport candidate;
    until([&]{
        clients[3].poll();
        listener.accept(candidate);
        candidate.poll();
        return clients[3].connected() && candidate.connected();
    },"replacement handshake");
    candidate.swap(dropped);
    check(dropped.connected() && dropped.remoteAddress()=="127.0.0.1" &&
          candidate.failed() && candidate.remoteAddress().empty(),"replace only the disconnected slot");
    listener.close();
    Bytes aggregate(8*(128*1024+32)+256);
    for(std::size_t n=0;n<aggregate.size();++n) aggregate[n]=std::uint8_t(n*17);
    for(std::uint8_t i=0;i<seats;++i) {
        aggregate.back()=i;
        check(links[index[i]].send(aggregate),"send aggregate after closing listener");
    }
    std::array<bool,seats> seen{};
    int delivered=0;
    until([&]{
        pollAll();
        for(std::uint8_t i=0;i<seats;++i) if(clients[i].receive(data)) {
            aggregate.back()=i;
            check(!seen[i] && data==aggregate,"wrong connection or corrupted aggregate");
            seen[i]=true;
            ++delivered;
        }
        return delivered==seats;
    },"simultaneous large broadcasts");
}
void badPeer(std::span<const std::uint8_t> bytes) {
    Transport server;
    check(server.host(0),"local validation listener");
    auto peer=::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in local{};
    local.sin_family=AF_INET;
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    local.sin_port=htons(server.port());
    check(::connect(peer,reinterpret_cast<sockaddr*>(&local),sizeof local)==0,"test peer connect");
    check(::send(peer,reinterpret_cast<const char*>(bytes.data()),int(bytes.size()),0)==int(bytes.size()),
          "send local fixture");
    until([&]{server.poll();return server.failed();},"invalid protocol was accepted");
    check(!server.connected(),"invalid peer cleared");
#ifdef _WIN32
    closesocket(peer);
#else
    ::close(peer);
#endif
}
}

int main() {
    Transport host,guest;
    const Bytes small{0,3,7,0,42};
    Bytes received;
    check(!guest.send(small) && !guest.receive(received) && guest.remoteAddress().empty(),"closed transport");
    check(!guest.join("127.0.0.1",0) && guest.failed(),"invalid port");
    check(!guest.join("localhost",1001) && guest.failed(),"numeric addresses only");
    guest.close();
    check(!guest.failed(),"close clears errors");
    connectPair(host,guest);
    check(!host.send({}) && !host.send(Bytes(1100*1024+1)),"frame bounds");
    check(host.send(small),"queued request");
    host.poll();
    for(int i=0;i<8;++i) {
        guest.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(guest.send(small),"queued reply");
    until([&]{
        guest.poll(); host.poll();
        return host.receive(received);
    },"queued inbound frame blocked an outgoing reply");
    check(received==small && guest.receive(received) && received==small,"held request or reply changed");
    Bytes large(3*1100*1024/8);
    for(std::size_t i=0;i<large.size();++i) large[i]=std::uint8_t((i*37)^i);
    for(int i=0;i<7;++i) {
        large[0]=std::uint8_t(i);
        check(host.send(large),"queue complete frame");
    }
    check(!host.send(large),"bounded queue includes length prefixes");
    check(host.send(small) && guest.send(small),"bidirectional commands");
    int count=0;
    bool ack=false;
    until([&]{
        host.poll(); guest.poll();
        check(!guest.failed() && !host.failed(),"connection during exchange");
        if(host.receive(received)) {
            check(received==small && !ack,"reply arrived once");
            ack=true;
        }
        while(guest.receive(received)) {
            if(count<7) {
                large[0]=std::uint8_t(count);
                check(received==large,"ordered complete frame after split reads");
            } else check(received==small && count==7,"tail frame");
            ++count;
        }
        return count==8 && ack;
    },"duplex transfer timed out");
    guest.close();
    until([&]{host.poll();return host.failed();},"disconnect notification");
    connectPair(host,guest);
    check(!host.receive(received) && !guest.receive(received),"fresh connection has no stale packets");
    host.close();
    guest.close();

    badPeer(std::array<std::uint8_t,8>{'T','C','N','E','T',0,0,2});
    badPeer(std::array<std::uint8_t,12>{'T','C','N','E','T',0,0,1,0,0,0,0});
    badPeer(std::array<std::uint8_t,12>{'T','C','N','E','T',0,0,1,0,0x11,0x30,1});
    reconnect();
    fullRoom();
    std::puts("Direct loopback transport checks passed.");
}
