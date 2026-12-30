#pragma once

#include "battle.hpp"
#include <chrono>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tc {

namespace lan_detail {
// IPv4 values in host byte order. No eligible subnet means limited broadcast.
struct Subnet {
    std::uint32_t address,mask;
    bool active,broadcast;
};
std::vector<std::uint32_t> directedBroadcasts(std::span<const Subnet> subnets);
}

struct DirectInvite {
    std::string address;
    unsigned short port{};
    std::string code;
};
DirectInvite makeInvite(std::uint32_t ip,unsigned short port);
DirectInvite readInvite(std::string_view input);
std::vector<DirectInvite> localInvites(unsigned short port,bool loopbackOnly);

struct LanGame {
    int latencyMs{-1};
    std::string address;
    unsigned short port{};
    Arena arena{};
    int compact{};
    std::array<int,maxPlayers> positions=Skirmish{}.positions;
    int players{}; // Human seats plus computer seats.
    int humans{},joined{}; // Human capacity and occupancy, including the host.
    // Relationship between the host and the next open seat.
    bool allied{},night{};
    VictoryRule victory{};
    WeatherMode weatherMode{};
private:
    friend class LanDiscovery;
    std::chrono::steady_clock::time_point expires{};
};

// An optional discovery socket, separate from the TCP connection. No packets
// are sent until a browser polls. Full sessions do not answer queries.
class LanDiscovery {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr unsigned short defaultPort=34128;
    static constexpr std::size_t capacity=16;

    LanDiscovery();
    ~LanDiscovery();
    LanDiscovery(const LanDiscovery&)=delete;
    LanDiscovery& operator=(const LanDiscovery&)=delete;

    // UDP port zero binds only to loopback and requests a temporary port.
    bool host(unsigned short tcpPort,Arena arena,const Skirmish& rules,unsigned short udpPort=defaultPort);
    void roster(int humans,int joined,bool allied);
    bool browse(unsigned short udpPort=defaultPort,bool loopbackOnly=false);
    void poll(Clock::time_point now=Clock::now());
    void close();
    bool active() const { return bool(socket_); }
    unsigned short discoveryPort() const;
    const std::vector<LanGame>& games() const { return games_; }

private:
    struct Socket;
    std::unique_ptr<Socket> socket_;
    std::vector<LanGame> games_;
};
} // namespace tc
