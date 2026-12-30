#include "relay.hpp"
#include "edition.hpp"
#include "duel.hpp"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>
#include <utility>

namespace tc {
using namespace std::chrono_literals;
namespace {
const std::string version=std::to_string(Duel::protocolVersion);
constexpr std::size_t maxFrame=1100*1024;
bool validPeer(int id) {return id>=1 && id<=8;}
}

std::string RoomRelay::server(const std::filesystem::path& root,const std::filesystem::path& profile) {
    // Only the local installation and profile can select a service. Invites
    // and multiplayer packets never control outbound URLs.
    for(const auto& path:{profile.empty()?std::filesystem::path{}:profile.parent_path()/"relay.txt",
                          root/"assets"/"relay.txt"}) {
        if(path.empty()) continue;
        std::ifstream in(path);
        if(!in) continue;
        std::string endpoint;
        in.width(513);
        if(in>>endpoint && endpoint.size()<=512) return endpoint;
        return {};
    }
    return "ws://127.0.0.1:38619/tc";
}
bool RoomRelay::validCode(std::string_view code) {
    return code.size()==10 && code.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")==code.npos;
}
bool RoomRelay::browse(const std::string& endpoint) {
    return connect(endpoint,"LIST "+version);
}
bool RoomRelay::join(const std::string& endpoint,const std::string& invite) {
    if(!validCode(invite)) return false;
    return connect(endpoint,"JOIN "+version+" "+invite);
}
bool RoomRelay::host(const std::string& endpoint,bool listed,int map,int players,int humans) {
    if(map<0 || map>customMapCode || players<2 || players>8 || humans<2 || humans>players) return false;
    return connect(endpoint,"HOST "+version+(listed?" 1 ":" 0 ")+std::to_string(map)+" "+
                   std::to_string(players)+" "+std::to_string(humans));
}
bool RoomRelay::connect(const std::string& endpoint,std::string hello) {
    if(demoEdition) return false;
    if(status!=Idle) return false;
    url=endpoint;
    command=std::move(hello);
    socket=std::make_unique<RelaySocket>();
    if(!socket->open(url)) {fail("Check the relay address.");return false;}
    status=Connecting;
    deadline=Clock::now()+15s;
    return true;
}
void RoomRelay::fail(const char* reason) {
    status=Failed;
    problem=reason;
    for(auto& edge:edges) if(edge) edge->phase=RelayEdge::Closed;
    socket.reset();
}
void RoomRelay::lost() {
    if(!locked || credential.empty()) {fail("Relay unavailable");return;}
    const auto now=Clock::now();
    if(status!=Retrying) deadline=now+20s;
    for(auto& edge:edges) if(edge) {
        edge->phase=RelayEdge::Closed;
        edge.reset();
    }
    status=Retrying;
    handshake=false;
    socket.reset();
    nextTry=now+350ms;
    command="RESUME "+version+" "+inviteCode+" "+credential;
}
bool RoomRelay::control(const std::string& message) {
    return socket && socket->send({reinterpret_cast<const std::uint8_t*>(message.data()),message.size()});
}
bool RoomRelay::signal(char kind,int peer) {
    const std::uint8_t msg[]{std::uint8_t(kind),std::uint8_t(peer)};
    return socket && socket->send(msg);
}
void RoomRelay::seal() {
    if(locked) return;
    locked=true;
    if(self==1 && !control("LOCK")) lost();
}
bool RoomRelay::pending() const {return socket && socket->pending();}
RoomRelay::Link RoomRelay::dial(int peer) {
    if(status!=Member || !validPeer(peer) || peer==self || edges[peer]) return {};
    if(!signal('O',peer)) return {};
    return edges[peer]=std::make_shared<RelayEdge>(peer);
}
RoomRelay::Link RoomRelay::accept() {
    if(status!=Member) return {};
    for(auto& edge:edges)
        if(edge && edge.use_count()==1 && edge->phase==RelayEdge::Ready) return edge;
    return {};
}
void RoomRelay::release(const Link& link) {
    if(!link || edges[link->id]!=link) return;
    edges[link->id].reset();
    link->phase=RelayEdge::Closed;
    if(status==Member && !signal('C',link->id)) lost();
}
bool RoomRelay::send(const Link& link,std::span<const std::uint8_t> payload) {
    if(!link || link->phase!=RelayEdge::Ready || status!=Member || payload.empty() || payload.size()>maxFrame) return false;
    std::vector<std::uint8_t> packet{'D',std::uint8_t(link->id)};
    packet.insert(packet.end(),payload.begin(),payload.end());
    return socket->send(packet);
}

bool RoomRelay::parse(std::vector<std::uint8_t>& frame) {
    if(frame.empty()) return false;
    if(status==Member && frame.size()>=2 && validPeer(frame[1])) {
        const int peer=frame[1];
        if(peer==self) return false;
        auto& link=edges[peer];
        if(frame[0]=='D') {
            if(!link) return true; // Already closed at our end.
            if(link->phase!=RelayEdge::Ready || frame.size()<3 || frame.size()>maxFrame+2) return false;
            if(link->buffered+frame.size()>3*maxFrame || link->frames.size()>=1024) {
                auto old=link;
                release(old);
                return true;
            }
            link->buffered+=frame.size()-2;
            link->frames.emplace_back(frame.begin()+2,frame.end());
            return true;
        }
        if(frame.size()!=2) return false;
        if(frame[0]=='C') {
            if(link) {link->phase=RelayEdge::Closed;link.reset();}
        } else if(frame[0]=='I') {
            // Both peers can open the same edge during a handover.
            // Keep the link already held by the dialing Transport.
            if(!link) link=std::make_shared<RelayEdge>(peer);
            link->phase=RelayEdge::Ready;
        } else if(frame[0]=='A') {
            if(link) link->phase=RelayEdge::Ready;
        } else return false;
        return true;
    }
    if(frame.size()>4096 || std::find(frame.begin(),frame.end(),0)!=frame.end()) return false;
    const std::string msg(frame.begin(),frame.end());
    if(msg.starts_with("ERR ")) {
        if(status==Retrying && msg=="ERR FULL") return false;
        fail(msg=="ERR FULL"?"Room is full.":msg=="ERR NOT_FOUND" || msg=="ERR LOCKED"?
             "Room unavailable.":msg=="ERR VERSION"?"Incompatible match":"Relay unavailable");
        return true;
    }
    if(msg=="LIST" || msg.starts_with("LIST\n")) {
        if(status!=Connecting || !command.starts_with("LIST ")) return false;
        std::istringstream input(msg);
        std::string row;
        std::getline(input,row);
        while(std::getline(input,row)) {
            std::istringstream fields(row);
            Room room;
            std::string tail;
            if(!(fields>>room.code>>room.map>>room.players>>room.humans>>room.joined) ||
               fields>>tail || !validCode(room.code) || room.map<0 || room.map>customMapCode ||
               room.players>8 || room.humans>room.players || room.humans<2 ||
               room.joined<1 || room.joined>room.humans || listings.size()>=64) return false;
            listings.push_back(std::move(room));
        }
        status=Directory;
        socket.reset();
        return true;
    }
    if(msg.starts_with("OK ") && (status==Connecting || status==Retrying)) {
        std::istringstream fields(msg.substr(3));
        std::string code,token,tail;
        int id{};
        if(!(fields>>code>>id>>token) || fields>>tail || !validCode(code) || !validPeer(id) ||
           token.size()!=32 || token.find_first_not_of("0123456789abcdefABCDEF")!=token.npos ||
           (self && (self!=id || inviteCode!=code)) ||
           (command.starts_with("JOIN ") && (id==1 || !command.ends_with(code))) ||
           (command.starts_with("HOST ") && id!=1) || command.starts_with("LIST ")) return false;
        self=id;
        inviteCode=std::move(code);
        credential=std::move(token);
        status=Member;
        lastReply=nextPing=Clock::now();
        return true;
    }
    if(status!=Member || msg!="PONG "+std::to_string(pingNumber)) return false;
    lastReply=Clock::now();
    rtt=int(std::chrono::duration_cast<std::chrono::milliseconds>(lastReply-pingAt).count());
    return true;
}

void RoomRelay::poll() {
    if(status==Idle || status==Failed || status==Directory) return;
    const auto now=Clock::now();
    if(status!=Member && now>=deadline) {fail("Relay unavailable");return;}
    if(!socket) {
        if(now<nextTry) return;
        socket=std::make_unique<RelaySocket>();
        if(!socket->open(url)) {lost();return;}
    }
    if(!handshake && socket->connected()) {
        if(!control(command)) {lost();return;}
        handshake=true;
    }
    std::vector<std::uint8_t> frame;
    for(int n=0;n<256 && socket && socket->receive(frame);++n) {
        if(!parse(frame)) {lost();return;}
    }
    if(!socket) return;
    if(socket->failed()) {lost();return;}
    if(status!=Member) return;
    if(now-lastReply>10s) {lost();return;}
    if(now>=nextPing && pingAt<=lastReply) {
        pingAt=now;
        nextPing=now+2s;
        if(!control("PING "+std::to_string(++pingNumber))) lost();
    }
}
} // namespace tc
