#pragma once
#include "battle.hpp"
#include "transport.hpp"
#include "lan.hpp"
#include "seat_view.hpp"
#include <bit>
#include <chrono>
#include <deque>
#include <memory>

namespace tc {
struct Client;
class NetOrders;

// One host coordinates fixed simulation turns for up to seven remote seats.
// Seat numbers always refer to the original roster, even after a host change.
class Duel {
public:
    // Version 26 uses edited ground for weapon poses, cover, street objects and works.
    static constexpr std::uint8_t protocolVersion=26;
    static constexpr unsigned short defaultPort=34127;
    Transport wire; // Guest uplink, or the host's connection to seat 1.
    bool guest{},ready{},peerLeft{};
    int seat{},humans=3,joined=1;
    int humanCount() const { return std::popcount(unsigned(humans)); }
    int joinedCount() const { return std::popcount(unsigned(joined)); }
    bool waiting() const { return !started && !greeting; }
    bool canFill() const { return !guest && waiting() && joined!=1 && joined!=humans; }
    bool canStartNow() const;
    void startNow(Client& c);
    void fillVacancies(Client& c);
    int coordinator() const {return leader;}
    int pauseOwner() const {return heldBy;}
    bool pauseRequested() const {return pausePending;}
    bool setPaused(bool value);
    static constexpr int chatLimit=160; // UTF-8 bytes per message.
    struct ChatLine {
        int seat;
        std::string text;
        std::chrono::steady_clock::time_point time;
    };
    bool say(std::string text);
    const std::deque<ChatLine>& chat() const {return messages;}
    bool migrating() const {return migration.target>=0;}
    int successor() const {return migration.target;}
    bool recovering() const { return until!=Clock::time_point{}; }
    bool canReplaceMissing() const {
        return !guest && recovering() && (humans&~(drop|missing|(1<<seat)))!=0;
    }
    int secondsLeft() const;
    unsigned short port() const { return portNumber; }
    const std::string& address() const { return peer; }
    // Only the waiting room uses these. They are never replicated or
    // consulted by the simulation or host election.
    int lobbyLatency() const { return lobbyRtt; }
    const DirectInvite* invite() const {
        return !guest && waiting() && !invites.empty()?&invites[inviteIndex]:nullptr;
    }
    bool multipleInvites() const {return invite() && invites.size()>1;}
    void cycleInvite(bool next);
    void leave();
    void finish();
    void flushFinalTurn();
    void close();
    void offline(Client& c);
    bool begin(Client& c,const std::string& ip,unsigned short port,const Skirmish* setup=nullptr,
               int humanMask=3,std::shared_ptr<RoomRelay> service={});
    bool internet() const { return bool(room); }
    std::string_view roomCode() const;
    std::string_view customTitle() const {return sector?std::string_view(sector->name):std::string_view{};}
    bool before(Client& c);
    void advance(Battle& b);
    NetOrders orders(Battle& b);
    void present(Client& c);
    const Battle& committed(const Battle& current) const {return preview?*preview:current;}
    void disconnect(Client& c,const char* why);
    const Skirmish& roster() const {return settings;}
    Arena map() const {return arena;}
    int compact() const {return settings.compact;}
private:
    friend struct DuelFixture;
    using Bytes=std::vector<std::uint8_t>;
    using Clock=std::chrono::steady_clock;
    struct Remote {
        Transport channel;
        std::array<unsigned,2> token{};
        Bytes orders,commit;
        bool assigned{},ack{},submitted{};
        Clock::time_point deadline{};
    };
    struct Endpoint {
        std::string address;
        unsigned short port{};
        std::array<unsigned,2> key{};
    };
    struct Election {
        int target=-1, agreed{}, round{};
        unsigned hash{};
        bool offered{};
        Clock::time_point retry{},deadline{},reduceAt{},rotate{};
    } migration;
    std::array<Endpoint,maxPlayers> endpoints{};
    int leader{},loopbackSeats{};
    Clock::time_point failoverAt{};
    Transport listener,candidate;
    std::shared_ptr<RoomRelay> room;
    std::optional<SectorMap> sector;
    std::string mapText;
    std::array<Remote,maxPlayers> remotes{};
    Transport& link(int i) {return !leader && !guest && i==1?wire:remotes[i].channel;}
    Bytes pending,local,lastBundle;
    std::array<unsigned,2> token{};
    int missing{},drop{};
    int heldBy=-1;
    bool pausePending{};
    Clock::time_point nextPausePing{};
    std::deque<ChatLine> messages;
    unsigned sent{},previousHash{};
    Skirmish settings{};
    Arena arena{};
    Clock::time_point drainUntil{},until{},nextAttempt{},attemptDeadline{},waitingSince{},heartbeat{};
    std::vector<DirectInvite> invites;
    std::size_t inviteIndex{};
    int lobbyRtt=-1;
    std::string peer;
    unsigned short portNumber{};
    bool dialing{},offered{},fromSetup{},fromLobby{},started{},greeting{},requested{},pendingCandidate{};
    std::unique_ptr<Battle> preview;
    std::array<SeatMemory,maxPlayers> memory;
    void flip(Battle& b,int seatNumber);
    struct Selection {
        Structure type=Structure::Count;
        int vehicle=-1;
        Vec3 pos{};
    } selection;
    Vec3 wallPoint{};
    bool anchored{};
    void restore(Client& c);
    void replayLocal(Battle& b) const;
    void remap(Client& c);
    bool hostLobby(Client& c);
    bool guestLobby(Client& c);
    bool distributeEndpoints();
    bool readEndpoints(const Bytes& data);
    void elect(Client& c);
    void abandonElection();
    void gatherVotes(Client& c);
    bool recordVote(Client& c,int i,const Bytes& data);
    void contactSuccessor(Client& c);
    bool reconcile(Client& c,const Bytes& data);
    Bytes migrationState(int recipient,bool commit=false) const;
    bool retryCommit(int i,const Bytes& data);
    void changeHost(Client& c);
    void updateListing(Client& c);
    void start(Client& c);
    bool collect(Client& c);
    bool receiveBundle(Client& c);
    void broadcast(const Bytes& data);
    void postChat(int sender,std::string text);
    Bytes pauseState() const;
    void publishPause(int owner);
    bool readGuest(Client& c,int i);
    bool applyBundle(Client& c);
    void interrupted(Client& c,int lost,bool resigned=false);
    void recover(Client& c);
    void acceptReconnect(Client& c);
    void replaceMissing(Client& c);
    void pauseOthers();
    void resumed(Client& c);
};
}
