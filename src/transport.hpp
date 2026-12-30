#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace tc {
class RoomRelay;
// A trusted TCP peer or listener. No network resources are allocated until
// the game opens a connection or accepts a peer.
class Transport {
public:
    Transport();
    ~Transport();
    Transport(const Transport&)=delete;
    Transport& operator=(const Transport&)=delete;

    // Port zero binds an OS-selected port on loopback only for local tests.
    bool host(unsigned short port);
    bool listenRoom(const std::shared_ptr<RoomRelay>& relay);
    bool joinRoom(const std::shared_ptr<RoomRelay>& relay,int id);
    // Choose a temporary migration port. Only false permits LAN connections.
    bool hostEphemeral(bool loopbackOnly);
    // Reopen a duel on its original port without widening the bind address.
    bool rehost(unsigned short port,bool loopbackOnly);
    // Call accept instead of poll on a multi-player listener. A successful
    // call starts a handshake in an unused slot and leaves the listener open.
    bool accept(Transport& slot);
    void swap(Transport& other) noexcept;
    bool join(const std::string& ipv4,unsigned short port);
    bool send(std::span<const std::uint8_t> data);
    bool receive(std::vector<std::uint8_t>& out);
    void poll();
    bool hasPendingWrite() const;
    bool connected() const;
    bool failed() const;
    void close();
    unsigned short port() const;
    std::string remoteAddress() const;
    int latencyMs() const; // Smoothed round trip, or -1 if unavailable.

private:
    bool bindListener(unsigned short port,bool loopbackOnly);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tc
