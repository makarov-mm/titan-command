#include "duel.hpp"
#include "duel_protocol.hpp"
#include "client.hpp"
#include "net_orders.hpp"
#include <algorithm>
#include <random>

namespace tc {
using namespace network_detail;
using namespace std::chrono_literals;

// Each guest gets only its own pairwise rendezvous keys. These are separate
// from the live host's reconnect tokens. The host observes peer addresses
// on accepted sockets, so joining players never supply redirection addresses.
bool Duel::distributeEndpoints() {
    std::random_device random;
    std::array<std::array<std::array<unsigned,2>,maxPlayers>,maxPlayers> keys{};
    for(int i=1;i<settings.players;++i) if(has(humans,i))
        for(int j=1;j<i;++j) if(has(humans,j))
            keys[i][j]=keys[j][i]={random(),random()};

    for(int i=1;i<settings.players;++i) if(has(humans,i)) {
        Bytes data{StartTurn};
        for(int j=1;j<settings.players;++j) if(i!=j && has(humans,j)) {
            const auto& endpoint=endpoints[j];
            if(endpoint.address.empty() || endpoint.address.size()>15) return false;
            data.push_back(std::uint8_t(endpoint.address.size()));
            data.insert(data.end(),endpoint.address.begin(),endpoint.address.end());
            data.push_back(std::uint8_t(endpoint.port));
            data.push_back(std::uint8_t(endpoint.port>>8));
            for(auto word:keys[i][j]) push(data,word);
        }
        if(!sendNow(link(i),data)) return false;
    }
    return true;
}

bool Duel::readEndpoints(const Bytes& data) {
    if(data.empty() || data[0]!=StartTurn) return false;
    endpoints[seat].port=listener.port();
    loopbackSeats=peer.starts_with("127.")?1<<seat:0;
    int at=1;
    for(int i=1;i<settings.players;++i) if(i!=seat && has(humans,i)) {
        if(at>=int(data.size())) return false;
        int n=data[at++];
        if(!n || n>15 || at+n+10>int(data.size())) return false;
        auto& e=endpoints[i];
        e.address.assign(data.begin()+at,data.begin()+at+n);
        if(e.address.find_first_not_of("0123456789.")!=std::string::npos) return false;
        if(e.address.starts_with("127.")) loopbackSeats|=1<<i;
        at+=n;
        e.port=static_cast<unsigned short>(data[at]+256*data[at+1]);
        if(room && (e.address!="0.0.0.0" || e.port<2 || e.port>maxPlayers || e.port==listener.port())) return false;
        e.key={read32(data,at+2),read32(data,at+6)};
        at+=10;
    }
    return at==int(data.size());
}

void Duel::abandonElection() {
    candidate.close();
    pendingCandidate=false;
    for(auto& remote:remotes) remote.channel.close();
    migration={};
}

void Duel::elect(Client& c) {
    const auto now=Clock::now();
    if(!migrating() || now>=migration.rotate) {
        // A partial PauseState can leave peers with different first
        // candidates. Index each round from the committed roster so a
        // skipped departure never shifts all later votes out of phase.
        // Prefer LAN listeners. Only local guests can try a local fallback.
        const int guests=humans&~(1<<leader);
        std::array<int,maxPlayers> candidates{};
        int count=0;
        for(int mask:{guests&~loopbackSeats,guests&loopbackSeats})
            for(int i=1;i<settings.players;++i) if(has(mask,i)) candidates[count++]=i;
        const bool first=!migrating();
        const int round=first?0:migration.round+1;
        abandonElection();
        migration.round=round;
        for(int k=0;k<count;++k) {
            const int next=candidates[(round+k)%count];
            if(has(loopbackSeats,next) && !has(loopbackSeats,seat)) continue;
            if(has(joined,next) && endpoints[next].port) {
                migration.target=next;
                break;
            }
        }
        if(!migrating()) return;
        flip(c.battle,seat);
        migration.hash=signature(c.battle);
        flip(c.battle,seat);
        // A silent link is detected up to eight seconds later than an
        // explicit departure. Allow the initial votes to overlap.
        migration.reduceAt=now+(first?9s:4s);
        migration.rotate=now+(first?12s:6s);
    }
    if(migration.target==seat) gatherVotes(c);
    else contactSuccessor(c);
}

namespace {
constexpr int stateHeader=25;
bool matches(const Bytes& data,int previous,int from,int to,const std::array<unsigned,2>& key) {
    return data.size()>=stateHeader && data[1]==previous && data[2]==from && data[3]==to &&
           read32(data,5)==key[0] && read32(data,9)==key[1];
}
}

// The previous host can have reached a subset of its peers with its
// last broadcast. A second broadcast needs fresh input from every seat,
// so at most one complete turn separates the survivors.
Duel::Bytes Duel::migrationState(int recipient,bool commit) const {
    Bytes out{commit?Takeover:seat==migration.target?SyncTurn:Vote,std::uint8_t(leader),std::uint8_t(seat),
              std::uint8_t(recipient),std::uint8_t(joined)};
    for(auto word:endpoints[recipient].key) push(out,word);
    push(out,sent);
    push(out,migration.hash);
    push(out,previousHash);
    if(!commit) out.insert(out.end(),lastBundle.begin(),lastBundle.end());
    return out;
}

bool Duel::reconcile(Client& c,const Bytes& data) {
    // A PauseState can reach only some guests. Membership may differ,
    // but neither a new participant nor a different simulation is valid.
    const int roster=data[4];
    if((roster&~humans) || !has(roster,leader) || !has(roster,seat) || !has(roster,data[2])) return false;
    const auto turns=read32(data,13);
    if(turns!=sent) {
        if(turns!=sent+1 || data.size()<=stateHeader) return false;
        lastBundle.assign(data.begin()+stateHeader,data.end());
        auto& b=c.battle;
        flip(b,seat);
        const bool ok=applyBundle(c);
        if(ok) previousHash=signature(b);
        flip(b,seat);
        if(!ok) return false;
        // The outstanding local input was included in this broadcast.
        // Leave the next, unsent player commands in pending.
        local.clear();
        ++sent;
        for(int n=0;n<window;++n) c.stepWorld();
        flip(b,seat);
        migration.hash=signature(b);
        flip(b,seat);
    }
    return read32(data,17)==migration.hash && read32(data,21)==previousHash;
}

void Duel::gatherVotes(Client& c) {
    const auto now=Clock::now();
    if(!pendingCandidate && listener.accept(candidate)) {
        pendingCandidate=true;
        migration.deadline=now+2s;
    }
    if(pendingCandidate) {
        candidate.poll();
        Bytes data;
        if(candidate.failed() || now>=migration.deadline) {
            candidate.close();
            pendingCandidate=false;
        } else if(candidate.receive(data)) {
            pendingCandidate=false;
            const int i=data.size()>=stateHeader?data[2]:0;
            if(i>0 && i<settings.players && i!=seat && i!=leader && has(joined,i) &&
               data[0]==Vote && matches(data,leader,i,seat,endpoints[i].key)) {
                candidate.swap(remotes[i].channel);
                migration.agreed&=~(1<<i);
                if(!recordVote(c,i,data)) return;
            }
            candidate.close();
        }
    }
    for(int i=1;i<settings.players;++i) if(i!=seat && i!=leader && has(joined,i)) {
        auto& channel=remotes[i].channel;
        channel.poll();
        if(!channel.connected()) {migration.agreed&=~(1<<i);continue;}
        Bytes data;
        if(channel.receive(data) && !recordVote(c,i,data)) return;
    }
    // A guest with only a broken uplink cannot start a second match.
    // Wait for all known peers first. If another link was lost along
    // with the host, require a majority of the last committed guest
    // roster, including ourselves. Disjoint groups cannot both win.
    const int others=joined&~((1<<leader)|(1<<seat));
    if(!migration.agreed) return;
    if(migration.agreed!=others) {
        const int votes=1+std::popcount(unsigned(migration.agreed));
        if(now<migration.reduceAt || 2*votes<=std::popcount(unsigned(humans))-1) return;
        joined=(1<<leader)|(1<<seat)|migration.agreed;
    }
    for(int i=1;i<settings.players;++i) if(has(migration.agreed,i)) {
        auto& remote=remotes[i];
        remote.commit=migrationState(i,true);
        if(!sendNow(remote.channel,remote.commit)) remote.channel.close();
    }
    changeHost(c);
}

// Once the roster is committed the decision is final. If a link breaks
// during notification, repeat that decision on the replacement socket
// until this participant's first normal input has arrived.
bool Duel::retryCommit(int i,const Bytes& data) {
    const auto& remote=remotes[i];
    const auto& commit=remote.commit;
    return !commit.empty() && matches(data,commit[1],i,seat,remote.token) &&
           !(commit[4]&~data[4]) && std::equal(commit.begin()+5,commit.end(),data.begin()+5) && sendNow(candidate,commit);
}

bool Duel::recordVote(Client& c,int i,const Bytes& data) {
    auto& channel=remotes[i].channel;
    if(!matches(data,leader,i,seat,endpoints[i].key) || data[0]!=Vote) {
        migration.agreed&=~(1<<i);
        channel.close();
        return true;
    }
    const auto turns=read32(data,13);
    if(turns<sent && sent-turns==1) {
        if(!sendNow(channel,migrationState(i))) channel.close();
        return true;
    }
    const auto before=sent;
    if(!reconcile(c,data)) {disconnect(c,"Match out of sync");return false;}
    if(before!=sent) {
        // Earlier votes refer to the older boundary. Supply those players
        // with the missing turn and require new confirmations.
        for(int p=1;p<settings.players;++p) if(has(migration.agreed,p))
            if(!sendNow(remotes[p].channel,migrationState(p))) remotes[p].channel.close();
        migration.agreed=0;
    }
    migration.agreed|=1<<i;
    return true;
}

void Duel::contactSuccessor(Client& c) {
    const int next=migration.target;
    auto& channel=remotes[next].channel;
    const auto& endpoint=endpoints[next];
    const auto now=Clock::now();
    if(migration.deadline==Clock::time_point{}) {
        if(now<migration.retry) return;
        migration.retry=now+250ms;
        if(!(room?channel.joinRoom(room,endpoint.port):channel.join(endpoint.address,endpoint.port))) return;
        migration.deadline=now+2s;
    }
    channel.poll();
    if(channel.failed() || (!channel.connected() && now>=migration.deadline)) {
        channel.close();
        migration.offered=false;
        migration.deadline={};
        return;
    }
    if(!channel.connected()) return;
    if(!migration.offered) {
        migration.offered=sendNow(channel,migrationState(next));
        if(!migration.offered) channel.close();
        return;
    }
    Bytes data;
    if(!channel.receive(data)) return;
    if(!matches(data,leader,next,seat,endpoint.key) ||
       (data[0]!=SyncTurn && data[0]!=Takeover) || !reconcile(c,data)) {
        disconnect(c,"Match out of sync");
        return;
    }
    if(data[0]==Takeover) {
        if(data[4]&~joined) {disconnect(c,"Match out of sync");return;}
        joined=data[4];
        changeHost(c);
    } else if(!sendNow(channel,migrationState(next))) channel.close();
}

void Duel::changeHost(Client& c) {
    // Keep the original fixed seat order. Only the routing of future
    // order packets changes. Each player still sees their own army as 0.
    const int previous=leader;
    leader=migration.target;
    guest=leader!=seat;
    wire.close();
    candidate.close();
    pendingCandidate=dialing=offered=false;
    migration={};
    missing=drop=0;
    // A non-owner can leave during a manual pause, before another bundle
    // commits the change. Transfer those armies along with the former host.
    const int departed=(humans&~joined)|(1<<previous);
    humans=joined=humans&~departed;
    if(heldBy>=0 && !has(humans,heldBy)) heldBy=-1;
    pausePending=false;
    auto& b=c.battle;
    flip(b,seat);
    for(int i=0;i<settings.players;++i) if(has(departed,i)) handOver(b,i);
    previousHash=signature(b);
    flip(b,seat);

    // Rebuild the input header after AI takeover. This is the pending
    // turn already sent to the old host, not the next batch in pending.
    Bytes orders;
    if(local.size()>=9) orders.assign(local.begin()+9,local.end());
    if(guest) {
        wire.swap(remotes[leader].channel);
        if(!room) peer=endpoints[leader].address;
        portNumber=endpoints[leader].port;
        token=endpoints[leader].key;
        local={Input};
        push(local,sent-1);
        push(local,previousHash);
        local.insert(local.end(),orders.begin(),orders.end());
        if(!sendNow(wire,local)) wire.close();
    } else {
        peer.clear();
        portNumber=listener.port();
        local.swap(orders);
        for(int i=1;i<settings.players;++i) if(i!=seat && has(humans,i))
            remotes[i].token=endpoints[i].key;
    }
    until=waitingSince=heartbeat={};
    peerLeft=false;
    ready=true;
    if(!guest) publishPause(heldBy);
    c.panel=c.previous=Panel::None;
    c.commandMessage(guest?"Host changed. AI took over the former host's army.":"You are the host. AI took over the former host's army.");
    c.noticeTime=4;
}
} // namespace tc
