#include "lan.hpp"
#include "edition.hpp"
#include "duel.hpp"
#include "duel_protocol.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <cstdint>

namespace tc {
std::vector<std::uint32_t> lan_detail::directedBroadcasts(std::span<const Subnet> subnets) {
    std::vector<std::uint32_t> result;
    for(const auto& [ip,mask,active,broadcast]:subnets) {
        const auto first=ip>>24;
        if(!active || !broadcast || !first || first==127 || first>=224) continue;
        // Reject non-contiguous masks and prefixes without two usable hosts.
        const auto hosts=~mask;
        if(!mask || hosts<3 || (hosts&(hosts+1)) || !(ip&hosts) || (ip&hosts)==hosts) continue;
        const auto target=ip|hosts;
        if(target!=INADDR_BROADCAST && std::find(result.begin(),result.end(),target)==result.end())
            result.push_back(target);
    }
    return result;
}

namespace {
using namespace std::chrono_literals;
#ifdef _WIN32
using Handle=SOCKET;
using AddressLength=int;
constexpr auto invalid=INVALID_SOCKET;
#else
using Handle=int;
using AddressLength=socklen_t;
constexpr auto invalid=-1;
#endif

// Both directions use 26 bytes. The host echoes the browser's protocol
// versions and tag, adding the endpoint, rules, occupancy and pad order.
using Packet=std::array<std::uint8_t,18+maxPlayers>;
constexpr Packet query{'T','C','L','N',3,Duel::protocolVersion};
constexpr int tagEnd=10;
constexpr int maxReplies=32;

std::vector<lan_detail::Subnet> localSubnets() {
    std::vector<lan_detail::Subnet> subnets;
#ifdef _WIN32
    MIB_UNICASTIPADDRESS_TABLE* raw=nullptr;
    if(GetUnicastIpAddressTable(AF_INET,&raw)!=NO_ERROR) return subnets;
    std::unique_ptr<MIB_UNICASTIPADDRESS_TABLE,decltype(&FreeMibTable)> table(raw,&FreeMibTable);
    for(ULONG i=0;i<table->NumEntries;++i) {
        const auto& row=table->Table[i];
        const auto prefix=row.OnLinkPrefixLength;
        if(!prefix || prefix>32 || row.SkipAsSource || row.DadState!=IpDadStatePreferred) continue;
        MIB_IF_ROW2 adapter{};
        adapter.InterfaceLuid=row.InterfaceLuid;
        if(GetIfEntry2(&adapter)!=NO_ERROR) continue;
        subnets.push_back({ntohl(row.Address.Ipv4.sin_addr.s_addr),~std::uint32_t{0}<<(32-prefix),
                           adapter.OperStatus==IfOperStatusUp,adapter.AccessType==NET_IF_ACCESS_BROADCAST});
    }
#else
    ifaddrs* raw=nullptr;
    if(getifaddrs(&raw)!=0) return subnets;
    std::unique_ptr<ifaddrs,decltype(&freeifaddrs)> list(raw,&freeifaddrs);
    for(auto* row=list.get();row;row=row->ifa_next) {
        if(!row->ifa_addr || row->ifa_addr->sa_family!=AF_INET || !row->ifa_netmask) continue;
        const auto flags=row->ifa_flags;
        const auto* ip=reinterpret_cast<const sockaddr_in*>(row->ifa_addr);
        const auto* mask=reinterpret_cast<const sockaddr_in*>(row->ifa_netmask);
        subnets.push_back({ntohl(ip->sin_addr.s_addr),ntohl(mask->sin_addr.s_addr),
                           (flags&IFF_UP) && (flags&IFF_RUNNING),
                           (flags&IFF_BROADCAST) && !(flags&(IFF_LOOPBACK|IFF_POINTOPOINT))});
    }
#endif
    return subnets;
}

bool openRoster(int players,int humans,int joined,bool allied) {
    return players<=maxPlayers && humans<=players && humans>=2 &&
           joined>=1 && joined<humans && (!allied || players>2);
}

sockaddr_in endpoint(std::uint32_t ip,unsigned short port) {
    sockaddr_in address{};
    address.sin_family=AF_INET;
    address.sin_port=htons(port);
    address.sin_addr.s_addr=htonl(ip);
    return address;
}
} // namespace

// Ten base-32 symbols hold the 48 address and port bits. Two decimal
// check digits catch any single changed symbol or adjacent transposition.
// This is an address shortcut. It is not a credential or a room identity.
namespace {
constexpr std::string_view symbols="0123456789ABCDEFGHJKMNPQRSTVWXYZ";
}

DirectInvite makeInvite(std::uint32_t ip,unsigned short port) {
    if(!(ip>>24) || (ip>>24)>=224 || !port) return {};
    const auto packed=(std::uint64_t(ip)<<16)|port;
    std::string code="TC";
    for(int digit=9;digit>=0;--digit) {
        if(digit==9 || digit==4) code+='-';
        code+=symbols[(packed>>(5*digit))&31];
    }
    const auto check=packed%97;
    code+='-';
    code+=char('0'+check/10);
    code+=char('0'+check%10);
    auto address=std::to_string(ip>>24);
    for(int shift:{16,8,0}) address+="."+std::to_string((ip>>shift)&255);
    return {address,port,code};
}

DirectInvite readInvite(std::string_view input) {
    std::string raw;
    for(char ch:input) {
        if(ch=='-' || ch==' ') continue;
        if(raw.size()>=14) return {};
        raw+=ch>='a' && ch<='z'?char(ch-'a'+'A'):ch;
    }
    if(raw.size()!=14 || !raw.starts_with("TC")) return {};
    std::uint64_t packed{};
    for(int i=2;i<12;++i) {
        const auto digit=symbols.find(raw[i]);
        if(digit==symbols.npos || (i==2 && digit>=8)) return {};
        packed=(packed<<5)|digit;
    }
    const auto check=packed%97;
    if(raw[12]!='0'+int(check/10) || raw[13]!='0'+int(check%10)) return {};
    return makeInvite(std::uint32_t(packed>>16),static_cast<unsigned short>(packed&65535));
}

std::vector<DirectInvite> localInvites(unsigned short port,bool loopbackOnly) {
    if(!port) return {};
    if(loopbackOnly) return {makeInvite(INADDR_LOOPBACK,port)};
    std::vector<DirectInvite> result;
    for(const auto& row:localSubnets()) {
        if(!row.active || row.address>>24==127) continue;
        auto invite=makeInvite(row.address,port);
        if(!invite.port || std::any_of(result.begin(),result.end(),[&](const auto& other) {
            return other.address==invite.address;
        })) continue;
        result.push_back(std::move(invite));
    }
    return result;
}

struct LanDiscovery::Socket {
    Handle fd=invalid;
    unsigned short port{};
    sockaddr_in target{};
    Packet packet=query;
    Clock::time_point next{},refresh{},queryTime{};
    std::vector<std::uint32_t> broadcasts;
    bool hosting{},local{};
    int replies{};
#ifdef _WIN32
    bool winsock{};
#endif
    ~Socket() {
#ifdef _WIN32
        if(fd!=invalid) closesocket(fd);
        if(winsock) WSACleanup();
#else
        if(fd!=invalid) ::close(fd);
#endif
    }

    bool open(bool server,unsigned short udpPort,bool loopbackOnly) {
        hosting=server;
        local=loopbackOnly;
#ifdef _WIN32
        WSADATA info{};
        if(WSAStartup(MAKEWORD(2,2),&info)) return false;
        winsock=true;
#endif
        fd=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(fd==invalid) return false;
        const int yes=1;
#ifdef _WIN32
        u_long mode=1;
        if(ioctlsocket(fd,FIONBIO,&mode) ||
           setsockopt(fd,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&yes),sizeof yes))
            return false;
#else
        const int flags=fcntl(fd,F_GETFL);
        if(flags<0 || fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0) return false;
#endif
        if(!hosting && !local &&
           setsockopt(fd,SOL_SOCKET,SO_BROADCAST,reinterpret_cast<const char*>(&yes),sizeof yes))
            return false;
        auto address=endpoint(local?INADDR_LOOPBACK:INADDR_ANY,hosting?udpPort:0);
        AddressLength size=sizeof address;
        if(::bind(fd,reinterpret_cast<sockaddr*>(&address),sizeof address) ||
           getsockname(fd,reinterpret_cast<sockaddr*>(&address),&size)) return false;
        port=ntohs(address.sin_port);
        target=endpoint(local?INADDR_LOOPBACK:INADDR_BROADCAST,udpPort);
        return true;
    }

    bool send(const sockaddr_in& address) const {
        // Discovery is best effort. A lost datagram must never block TCP play.
        return ::sendto(fd,reinterpret_cast<const char*>(packet.data()),int(packet.size()),0,
                        reinterpret_cast<const sockaddr*>(&address),sizeof address)==int(packet.size());
    }

    void search(Clock::time_point now) {
        if(local) {send(target);return;}
        if(now>=refresh) {
            broadcasts=lan_detail::directedBroadcasts(localSubnets());
            refresh=now+4s;
        }
        bool sent=false;
        for(const auto ip:broadcasts) {
            auto dest=target;
            dest.sin_addr.s_addr=htonl(ip);
            if(send(dest)) sent=true;
        }
        // Retain limited broadcast for enumeration or routing failures.
        if(!sent) send(target);
    }
};

LanDiscovery::LanDiscovery()=default;
LanDiscovery::~LanDiscovery()=default;
void LanDiscovery::close() {
    socket_.reset();
    games_.clear();
}
unsigned short LanDiscovery::discoveryPort() const { return socket_?socket_->port:0; }

bool LanDiscovery::host(unsigned short tcpPort,Arena arena,const Skirmish& rules,unsigned short udpPort) {
    if(demoEdition) return false;
    close();
    if(!tcpPort || arena<Arena::Pier || arena>=Arena::Count || rules.mission || !rules.valid() ||
       (rules.compact && arena!=compactArena(rules.compact))) return false;
    auto s=std::make_unique<Socket>();
    if(!s->open(true,udpPort,!udpPort)) return false;
    auto& p=s->packet;
    p[10]=std::uint8_t(tcpPort>>8);
    p[11]=std::uint8_t(tcpPort);
    p[12]=network_detail::mapCode(arena,rules.compact);
    p[13]=std::uint8_t(rules.players);
    p[14]=std::uint8_t(int(rules.night) | (int(rules.weatherMode)<<2));
    p[15]=std::uint8_t(rules.victory);
    for(int i=0;i<maxPlayers;++i) p[18+i]=std::uint8_t(rules.positions[i]);
    socket_=std::move(s);
    roster(2,1,rules.alliance[0]==rules.alliance[1]);
    return true;
}

void LanDiscovery::roster(int humans,int joined,bool allied) {
    if(!socket_ || !socket_->hosting) return;
    auto& p=socket_->packet;
    // Keep the socket bound if all seats are occupied. A departure before
    // launch can make a seat available again on this same discovery port.
    if(!openRoster(p[13],humans,joined,allied)) {
        p[16]=p[17]=0;
        return;
    }
    p[14]=std::uint8_t((p[14]&~2) | (allied?2:0));
    p[16]=std::uint8_t(humans);
    p[17]=std::uint8_t(joined);
}

bool LanDiscovery::browse(unsigned short udpPort,bool loopbackOnly) {
    if(demoEdition) return false;
    close();
    auto s=std::make_unique<Socket>();
    if(!udpPort || !s->open(false,udpPort,loopbackOnly)) return false;
    socket_=std::move(s);
    return true;
}

void LanDiscovery::poll(Clock::time_point now) {
    if(!socket_) return;
    auto& s=*socket_;
    std::erase_if(games_,[now](const auto& game){return now>=game.expires;});
    if(now>=s.next) {
        s.next=now+1s;
        s.replies=0;
        if(!s.hosting) {
            const auto tag=std::uint32_t(now.time_since_epoch().count());
            for(int i=0;i<4;++i) s.packet[6+i]=std::uint8_t(tag>>(i*8));
            s.queryTime=now;
            s.search(now);
        }
    }
    // Read one byte past the wire size to detect truncated datagrams on POSIX.
    for(int budget=32;budget>0;--budget) {
        std::array<std::uint8_t,query.size()+1> p{};
        sockaddr_in from{};
        AddressLength size=sizeof from;
        const auto n=recvfrom(s.fd,reinterpret_cast<char*>(p.data()),int(p.size()),0,
                              reinterpret_cast<sockaddr*>(&from),&size);
        if(n<0) break;
        if(n!=int(query.size()) || !from.sin_port || from.sin_family!=AF_INET) continue;
        const auto ip=ntohl(from.sin_addr.s_addr);
        if(!ip || (ip>>24)>=224 || (s.local && ip!=INADDR_LOOPBACK)) continue;
        if(s.hosting) {
            if(!s.packet[16] || s.replies>=maxReplies || !std::equal(query.begin(),query.begin()+6,p.begin()) ||
               !std::equal(query.begin()+tagEnd,query.end(),p.begin()+tagEnd)) continue;
            std::copy_n(p.begin()+6,4,s.packet.begin()+6);
            s.send(from);
            ++s.replies;
            continue;
        }
        if(from.sin_port!=s.target.sin_port || !std::equal(s.packet.begin(),s.packet.begin()+tagEnd,p.begin()))
            continue;
        const auto port=static_cast<unsigned short>((p[10]<<8)|p[11]);
        Arena arena{};
        int compact{};
        if(!port || !network_detail::readMap(p[12],p[13],arena,compact) ||
           (p[14]>>2)>=int(WeatherMode::Count) || p[15]>int(VictoryRule::Headquarters) ||
           !openRoster(p[13],p[16],p[17],(p[14]&2)!=0)) continue;
        auto rules=preset(p[13]);
        rules.compact=compact;
        std::copy_n(p.begin()+18,maxPlayers,rules.positions.begin());
        if(!rules.valid()) continue;
        char ipText[INET_ADDRSTRLEN]{};
        if(!inet_ntop(AF_INET,&from.sin_addr,ipText,sizeof ipText)) continue;
        auto game=std::find_if(games_.begin(),games_.end(),[&](const auto& g){
            return g.port==port && g.address==ipText;
        });
        if(game==games_.end()) {
            if(games_.size()>=capacity) continue;
            games_.emplace_back();
            game=games_.end()-1;
        }
        game->latencyMs=int(std::chrono::duration_cast<std::chrono::milliseconds>(now-s.queryTime).count());
        game->address=ipText;
        game->port=port;
        game->arena=arena;
        game->compact=compact;
        game->positions=rules.positions;
        game->players=p[13];
        game->humans=p[16];
        game->joined=p[17];
        game->night=(p[14]&1)!=0;
        game->weatherMode=WeatherMode(p[14]>>2);
        game->allied=(p[14]&2)!=0;
        game->victory=VictoryRule(p[15]);
        game->expires=now+4s;
    }
}
} // namespace tc
