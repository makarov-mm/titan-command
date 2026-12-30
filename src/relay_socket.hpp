#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tc::relay_detail {
using Bytes=std::vector<std::uint8_t>;
inline constexpr std::size_t maxMessage=1100*1024+64;
inline constexpr std::size_t queueBudget=16*1024*1024;
inline constexpr std::size_t queueSlots=2048;

// Both platform APIs get the same unambiguous ASCII URL. Cleartext is
// reserved for local integration tests and never goes through a proxy.
struct Address {
    std::string host,path;
    unsigned short port{443};
    bool secure{};

    bool parse(std::string_view input) {
        if(input.size()>2048 || input.find_first_of("\\#")!=input.npos ||
           std::any_of(input.begin(),input.end(),[](unsigned char c){return c<33 || c>126;})) return false;
        secure=input.starts_with("wss://");
        if(!secure && !input.starts_with("ws://")) return false;
        input.remove_prefix(secure?6:5);
        const auto slash=input.find('/');
        const auto authority=input.substr(0,slash);
        path=slash==input.npos?"/":input.substr(slash);
        const auto colon=authority.find(':');
        host=authority.substr(0,colon);
        if(host.empty() || host.size()>253 || host.front()=='.' || host.back()=='.' ||
           host.find("..")!=host.npos ||
           host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.")!=host.npos)
            return false;
        if(!secure && (host!="127.0.0.1" || colon==authority.npos)) return false;
        if(colon!=authority.npos) {
            const auto digits=authority.substr(colon+1);
            const auto end=digits.data()+digits.size();
            const auto result=std::from_chars(digits.data(),end,port);
            if(result.ec!=std::errc{} || result.ptr!=end || !port) return false;
        }
        return true;
    }
};

struct Queue {
    std::deque<Bytes> messages;
    std::size_t bytes{};
    bool push(std::span<const std::uint8_t> data) {
        if(data.size()>maxMessage || messages.size()>=queueSlots || data.size()>queueBudget-bytes) return false;
        messages.emplace_back(data.begin(),data.end());
        bytes+=data.size();
        return true;
    }
    void pop() {
        bytes-=messages.front().size();
        messages.pop_front();
    }
};

// The UI owns RelaySocket. Callbacks retain the wire but never the game or
// the socket wrapper. A new open gets fresh queues even on a fast reconnect.
struct Wire {
    std::mutex guard;
    Queue tx,rx;
    bool opened{},stopped{};
    virtual ~Wire()=default;
    virtual void wake()=0;
    virtual void cancel()=0;
    void stop() {
        {
            std::lock_guard lock(guard);
            if(std::exchange(stopped,true)) return;
        }
        cancel();
    }
};
std::shared_ptr<Wire> connect(const Address& target);
} // namespace tc::relay_detail

namespace tc {
class RelaySocket {
    std::shared_ptr<relay_detail::Wire> link;
public:
    RelaySocket()=default;
    ~RelaySocket() { close(); }
    RelaySocket(const RelaySocket&)=delete;
    RelaySocket& operator=(const RelaySocket&)=delete;

    bool open(const std::string& url) {
        close();
        relay_detail::Address target;
        if(!target.parse(url)) return false;
        link=relay_detail::connect(target);
        return bool(link);
    }
    bool send(std::span<const std::uint8_t> data) {
        if(!link) return false;
        {
            std::lock_guard lock(link->guard);
            if(!link->opened || link->stopped || !link->tx.push(data)) return false;
        }
        link->wake();
        return true;
    }
    bool receive(std::vector<std::uint8_t>& out) {
        if(!link) return false;
        std::lock_guard lock(link->guard);
        auto& queue=link->rx;
        if(queue.messages.empty()) return false;
        queue.bytes-=queue.messages.front().size();
        out=std::move(queue.messages.front());
        queue.messages.pop_front();
        return true;
    }
    bool connected() const {
        if(!link) return false;
        std::lock_guard lock(link->guard);
        return link->opened && !link->stopped;
    }
    bool failed() const {
        if(!link) return false;
        std::lock_guard lock(link->guard);
        return link->stopped;
    }
    bool pending() const {
        if(!link) return false;
        std::lock_guard lock(link->guard);
        return !link->stopped && !link->tx.messages.empty();
    }
    void close() {
        if(link) link->stop();
        link.reset();
    }
};
} // namespace tc
