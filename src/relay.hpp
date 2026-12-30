#pragma once
#include "relay_socket.hpp"
#include <array>
#include <chrono>
#include <deque>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace tc {
// Each player makes exactly one outgoing WebSocket connection. Link numbers
// are scoped to a room and never interpreted as addresses or local ports.
struct RelayEdge {
    enum Phase { Opening, Ready, Closed };
    explicit RelayEdge(int remote):id(remote){}
    int id;
    Phase phase=Opening;
    std::deque<std::vector<std::uint8_t>> frames;
    std::size_t buffered{};
    bool readable() const { return phase==Ready || !frames.empty(); }
};
class RoomRelay {
public:
    using Link=std::shared_ptr<RelayEdge>;
    enum State { Idle, Connecting, Directory, Member, Retrying, Failed };
    struct Room {
        std::string code;
        int map{},players{},humans{},joined{};
    };
    static std::string server(const std::filesystem::path& root,const std::filesystem::path& profile);
    static bool validCode(std::string_view code);
    bool browse(const std::string& url);
    bool host(const std::string& url,bool listed,int map,int players,int humans);
    bool join(const std::string& url,const std::string& invite);
    State state() const {return status;}
    int id() const {return self;}
    const std::string& code() const {return inviteCode;}
    const std::vector<Room>& rooms() const {return listings;}
    const char* error() const {return problem;}
    int latency() const {return rtt;}
    void poll();
    void seal();
    bool pending() const;
    Link dial(int peer);
    Link accept();
    void release(const Link& link);
    bool send(const Link& link,std::span<const std::uint8_t> payload);
private:
    using Clock=std::chrono::steady_clock;
    State status=Idle;
    bool locked=false,handshake=false;
    int self=0,rtt=-1;
    std::uint32_t pingNumber{};
    std::string url,command,inviteCode,credential;
    std::vector<Room> listings;
    std::array<Link,9> edges;
    std::unique_ptr<RelaySocket> socket;
    const char* problem="Relay unavailable";
    Clock::time_point deadline{},nextTry{},pingAt{},nextPing{},lastReply{};
    bool connect(const std::string& endpoint,std::string hello);
    void lost();
    bool control(const std::string& message);
    bool parse(std::vector<std::uint8_t>& frame);
    void fail(const char* reason);
    bool signal(char kind,int peer);
};
} // namespace tc
