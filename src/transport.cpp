#include "transport.hpp"
#include "relay.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <utility>

namespace tc {
namespace {
using Clock=std::chrono::steady_clock;
// One host frame can contain eight 128 KiB command streams plus headers.
constexpr std::size_t maxFrame=1100*1024, queueLimit=3*maxFrame;
constexpr std::array<std::uint8_t,8> hello{'T','C','N','E','T',0,0,1};
constexpr auto connectTimeout=std::chrono::seconds(15);

#ifdef _WIN32
using Socket=SOCKET;
using AddressLength=int;
constexpr Socket invalid=INVALID_SOCKET;
void release(Socket fd) { if(fd!=invalid) closesocket(fd); }
bool nonblocking(Socket fd) {
    u_long flag=1;
    return ioctlsocket(fd,FIONBIO,&flag)==0;
}
bool wouldBlock() {
    const auto code=WSAGetLastError();
    return code==WSAEWOULDBLOCK || code==WSAEINPROGRESS || code==WSAEINTR;
}
#else
using Socket=int;
using AddressLength=socklen_t;
constexpr Socket invalid=-1;
void release(Socket fd) { if(fd!=invalid) ::close(fd); }
bool nonblocking(Socket fd) {
    const auto flags=fcntl(fd,F_GETFL);
    return flags>=0 && fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0;
}
bool wouldBlock() {
    return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINPROGRESS || errno==EINTR;
}
#endif

bool option(Socket fd,int level,int key) {
    const int value=1;
    return setsockopt(fd,level,key,reinterpret_cast<const char*>(&value),sizeof value)==0;
}

struct Buffer {
    std::vector<std::uint8_t> bytes;
    std::size_t start{};
    std::size_t size() const { return bytes.size()-start; }
    const std::uint8_t* data() const { return bytes.data()+start; }
    void consume(std::size_t count) {
        start+=count;
        if(start==bytes.size()) { bytes.clear(); start=0; }
    }
    void append(std::span<const std::uint8_t> data) {
        if(bytes.size()+data.size()>queueLimit) {
            bytes.erase(bytes.begin(),bytes.begin()+start);
            start=0;
        }
        bytes.insert(bytes.end(),data.begin(),data.end());
    }
};
} // namespace

struct Transport::Impl {
    enum class Phase { Idle, Listening, Connecting, Hello, Ready, Failed };
    Phase phase{Phase::Idle};
    Socket fd{invalid};
    unsigned short port{};
    Clock::time_point deadline{};
    Buffer incoming,outgoing;
    std::shared_ptr<RoomRelay> room;
    RoomRelay::Link edge;
#ifdef _WIN32
    bool winsock{};
#endif
    ~Impl() { reset(); }
    void reset() {
        if(room) room->release(edge);
        edge.reset();
        room.reset();
        release(std::exchange(fd,invalid));
#ifdef _WIN32
        if(std::exchange(winsock,false)) WSACleanup();
#endif
        phase=Phase::Idle;
        port=0;
        incoming={};
        outgoing={};
    }
    bool fail() {
        reset();
        phase=Phase::Failed;
        return false;
    }
    bool startup() {
        reset();
#ifdef _WIN32
        WSADATA info{};
        if(WSAStartup(MAKEWORD(2,2),&info)!=0) return fail();
        winsock=true;
#endif
        return true;
    }
    bool openSocket() {
        if(!startup()) return false;
        fd=::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(fd==invalid || !nonblocking(fd)) return fail();
        return true;
    }
    bool beginHello() {
        if(!option(fd,IPPROTO_TCP,TCP_NODELAY)) return fail();
#ifdef __APPLE__
        if(!option(fd,SOL_SOCKET,SO_NOSIGPIPE)) return fail();
#endif
        phase=Phase::Hello;
        deadline=Clock::now()+connectTimeout;
        outgoing.append(hello);
        return true;
    }
    bool acceptPeer(Impl& target) {
        auto client=::accept(fd,nullptr,nullptr);
        if(client==invalid) {
            // A guest may cancel between connecting and being accepted.
#ifdef _WIN32
            if(WSAGetLastError()==WSAECONNRESET) return false;
#else
            if(errno==ECONNABORTED) return false;
#endif
            if(!wouldBlock()) fail();
            return false;
        }
        if(this==&target) {
            // A single-peer poll replaces the listener with its first client.
            release(fd);
        } else if(!target.startup()) {
            release(client);
            return false;
        }
        target.fd=client;
        target.port=port;
        if(!nonblocking(target.fd)) return target.fail();
        return target.beginHello();
    }
    void finishConnect() {
#ifdef _WIN32
        fd_set writeSet{},errors{};
        FD_SET(fd,&writeSet);
        FD_SET(fd,&errors);
        timeval immediate{};
        const int ready=::select(0,nullptr,&writeSet,&errors,&immediate);
#else
        pollfd request{fd,POLLOUT,0};
        const int ready=::poll(&request,1,0);
#endif
        if(!ready) return;
        if(ready<0) {
            if(!wouldBlock()) fail();
            return;
        }
        int error=0;
        AddressLength size=sizeof error;
        if(getsockopt(fd,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&size) || error) {
            fail();
            return;
        }
        beginHello();
    }
    void flush() {
        // A slow peer cannot block the render loop. Retain any unsent tail.
        if(!outgoing.size()) return;
        const int n=int(std::min(outgoing.size(),maxFrame));
        int flags=0;
#ifdef MSG_NOSIGNAL
        flags=MSG_NOSIGNAL;
#endif
        const auto written=::send(fd,reinterpret_cast<const char*>(outgoing.data()),n,flags);
        if(written>0) outgoing.consume(std::size_t(written));
        else if(written==0 || !wouldBlock()) {
            // A late send error must not discard a complete inbound turn.
            if(phase!=Phase::Ready || !frameSize()) fail();
        }
    }
    std::size_t frameSize() {
        if(incoming.size()<4) return 0;
        std::uint32_t length;
        std::memcpy(&length,incoming.data(),4);
        length=ntohl(length);
        if(!length || length>maxFrame) { fail(); return 0; }
        return incoming.size()>=4+length ? length : 0;
    }
    void read() {
        // Stop reading at the queue boundary and let TCP apply back pressure.
        std::array<std::uint8_t,16384> chunk;
        std::size_t budget=std::min(maxFrame,queueLimit-incoming.size());
        while(budget) {
            const int request=int(std::min(chunk.size(),budget));
            const auto count=::recv(fd,reinterpret_cast<char*>(chunk.data()),request,0);
            if(count<=0) {
                if(count==0 || !wouldBlock()) fail();
                return;
            }
            incoming.append({chunk.data(),std::size_t(count)});
            budget-=std::size_t(count);
            if(phase==Phase::Hello && incoming.size()>=hello.size()) {
                if(!std::equal(hello.begin(),hello.end(),incoming.data())) { fail(); return; }
                incoming.consume(hello.size());
                phase=Phase::Ready;
            }
            if(phase==Phase::Ready && frameSize()) break;
            if(phase==Phase::Failed || count<request) break;
        }
    }
};

Transport::Transport():impl_(std::make_unique<Impl>()) {}
Transport::~Transport()=default;
void Transport::swap(Transport& other) noexcept { impl_.swap(other.impl_); }
void Transport::close() { impl_->reset(); }
bool Transport::failed() const {
    const auto& t=*impl_;
    if(t.room) return t.room->state()==RoomRelay::Failed ||
        (t.edge && t.edge->phase==RelayEdge::Closed && t.edge->frames.empty());
    return t.phase==Impl::Phase::Failed;
}
bool Transport::hasPendingWrite() const {
    return connected() && (impl_->room?impl_->room->pending():impl_->outgoing.size()!=0);
}
bool Transport::connected() const {
    if(impl_->room) return impl_->edge && impl_->edge->readable();
    return impl_->phase==Impl::Phase::Ready;
}
bool Transport::listenRoom(const std::shared_ptr<RoomRelay>& relay) {
    if(!relay || relay->state()!=RoomRelay::Member) return false;
    close();
    impl_->room=relay;
    impl_->port=static_cast<unsigned short>(relay->id());
    impl_->phase=Impl::Phase::Listening;
    return true;
}
bool Transport::joinRoom(const std::shared_ptr<RoomRelay>& relay,int id) {
    close();
    if(!relay) return false;
    auto edge=relay->dial(id);
    if(!edge) return false;
    impl_->room=relay;
    impl_->edge=std::move(edge);
    impl_->port=static_cast<unsigned short>(id);
    return true;
}
unsigned short Transport::port() const { return impl_->port; }
int Transport::latencyMs() const {
    if(impl_->room) return impl_->room->latency();
    if(!connected()) return -1;
    // Query the established socket only. Reading telemetry must never
    // transmit a packet, change a deadline or fail the underlying link.
#if defined(_WIN32) && defined(SIO_TCP_INFO) && defined(NTDDI_WIN10_RS2) && NTDDI_VERSION >= NTDDI_WIN10_RS2
    DWORD version=0,bytes=0;
    TCP_INFO_v0 info{};
    if(WSAIoctl(impl_->fd,SIO_TCP_INFO,&version,sizeof version,&info,sizeof info,
                &bytes,nullptr,nullptr) || bytes<sizeof info) return -1;
    return int(info.RttUs/1000);
#elif defined(__APPLE__) && defined(TCP_CONNECTION_INFO)
    struct tcp_connection_info info{};
    socklen_t bytes=sizeof info;
    if(getsockopt(impl_->fd,IPPROTO_TCP,TCP_CONNECTION_INFO,&info,&bytes)) return -1;
    return int(info.tcpi_srtt);
#elif defined(__linux__) && defined(TCP_INFO)
    struct tcp_info info{};
    socklen_t bytes=sizeof info;
    if(getsockopt(impl_->fd,IPPROTO_TCP,TCP_INFO,&info,&bytes)) return -1;
    return int(info.tcpi_rtt/1000);
#else
    return -1;
#endif
}
std::string Transport::remoteAddress() const {
    if(impl_->room) return "0.0.0.0"; // The relay ID is carried in the port field.
    if(!connected()) return {};
    sockaddr_in peer{};
    AddressLength size=sizeof peer;
    if(getpeername(impl_->fd,reinterpret_cast<sockaddr*>(&peer),&size) || peer.sin_family!=AF_INET)
        return {};
    char ipText[INET_ADDRSTRLEN]{};
    if(!inet_ntop(AF_INET,&peer.sin_addr,ipText,sizeof ipText)) return {};
    return ipText;
}

bool Transport::host(unsigned short requested) {
    return rehost(requested,requested==0);
}
bool Transport::hostEphemeral(bool loopbackOnly) {
    return bindListener(0,loopbackOnly);
}
bool Transport::rehost(unsigned short requested,bool loopbackOnly) {
    return bindListener(requested,loopbackOnly || !requested);
}
bool Transport::bindListener(unsigned short requested,bool loopbackOnly) {
    auto& t=*impl_;
    if(!t.openSocket()) return false;
#ifdef _WIN32
    if(!option(t.fd,SOL_SOCKET,SO_EXCLUSIVEADDRUSE)) return t.fail();
#else
    if(!option(t.fd,SOL_SOCKET,SO_REUSEADDR)) return t.fail();
#endif
    sockaddr_in local{};
    local.sin_family=AF_INET;
    local.sin_port=htons(requested);
    local.sin_addr.s_addr=htonl(loopbackOnly?INADDR_LOOPBACK:INADDR_ANY);
    AddressLength size=sizeof local;
    if(::bind(t.fd,reinterpret_cast<sockaddr*>(&local),sizeof local) ||
       ::listen(t.fd,8) || getsockname(t.fd,reinterpret_cast<sockaddr*>(&local),&size))
        return t.fail();
    t.port=ntohs(local.sin_port);
    t.phase=Impl::Phase::Listening;
    return true;
}
bool Transport::accept(Transport& slot) {
    using Phase=Impl::Phase;
    if(impl_->phase!=Phase::Listening ||
       (slot.impl_->phase!=Phase::Idle && slot.impl_->phase!=Phase::Failed)) return false;
    if(impl_->room) {
        if(slot.impl_->room) return false;
        auto edge=impl_->room->accept();
        if(!edge) return false;
        slot.close();
        slot.impl_->room=impl_->room;
        slot.impl_->port=static_cast<unsigned short>(edge->id);
        slot.impl_->edge=std::move(edge);
        return true;
    }
    return impl_->acceptPeer(*slot.impl_);
}
bool Transport::join(const std::string& ipv4,unsigned short port) {
    auto& t=*impl_;
    if(!t.openSocket()) return false;
    sockaddr_in destination{};
    destination.sin_family=AF_INET;
    destination.sin_port=htons(port);
    if(!port || ipv4.empty() || ipv4.size()>15 || ipv4.find('\0')!=std::string::npos ||
       inet_pton(AF_INET,ipv4.c_str(),&destination.sin_addr)!=1 ||
       destination.sin_addr.s_addr==INADDR_ANY) return t.fail();
    t.port=port;
    if(::connect(t.fd,reinterpret_cast<sockaddr*>(&destination),sizeof destination)==0) return t.beginHello();
    if(!wouldBlock()) return t.fail();
    t.phase=Impl::Phase::Connecting;
    t.deadline=Clock::now()+connectTimeout;
    return true;
}
void Transport::poll() {
    // All virtual links share the single drain at the start of Duel::before.
    if(impl_->room) return;
    auto& t=*impl_;
    using Phase=Impl::Phase;
    if((t.phase==Phase::Hello || t.phase==Phase::Connecting) && Clock::now()>=t.deadline) {
        t.fail();
        return;
    }
    if(t.phase==Phase::Listening) t.acceptPeer(t);
    if(t.phase==Phase::Connecting) t.finishConnect();
    if(t.phase!=Phase::Hello && t.phase!=Phase::Ready) return;
    // Deliver complete frames before observing EOF. One poll can pull several
    // short frames off the socket and the game consumes them on separate turns.
    if(t.phase!=Phase::Ready || !t.frameSize()) {
        if(failed()) return;
        t.read();
    }
    // A turn waiting to be consumed must not block a reply in the other direction.
    if(!failed()) t.flush();
}
bool Transport::send(std::span<const std::uint8_t> data) {
    if(impl_->room) return impl_->room->send(impl_->edge,data);
    auto& q=impl_->outgoing;
    if(!connected() || data.empty() || data.size()>maxFrame || q.size()+4+data.size()>queueLimit)
        return false;
    const auto size=htonl(std::uint32_t(data.size()));
    q.append({reinterpret_cast<const std::uint8_t*>(&size),4});
    q.append(data);
    return true;
}
bool Transport::receive(std::vector<std::uint8_t>& out) {
    if(!connected()) return false;
    if(impl_->room) {
        auto& link=*impl_->edge;
        if(link.frames.empty()) return false;
        out=std::move(link.frames.front());
        link.frames.pop_front();
        link.buffered-=out.size();
        return true;
    }
    const auto n=impl_->frameSize();
    if(!n) return false;
    auto& q=impl_->incoming;
    out.assign(q.data()+4,q.data()+4+n);
    q.consume(4+n);
    return true;
}
} // namespace tc
