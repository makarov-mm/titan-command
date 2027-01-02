#include "duel.hpp"
#include "relay.hpp"
#include "duel_protocol.hpp"
#include "client.hpp"
#include "net_orders.hpp"
#include "layout_ui.hpp"
#include <random>
#include <algorithm>
#include <bit>
#include <cmath>

namespace tc {
using namespace std::chrono_literals;
using namespace network_detail;
namespace network_detail {
unsigned signature(const Battle& b) {
    // Diagnostic fingerprint of simulation state. Exclude local map memory.
    unsigned n=2166136261u;
    auto add=[&](unsigned x){n=(n^x)*16777619u;};
    auto real=[&](float f){add(std::bit_cast<unsigned>(f));};
    add(b.ticks);add(b.winner);add(b.nextId);add(b.nextOrder);
    if(!b.ticks) {
        add(unsigned(b.arena));add(b.night);add(unsigned(b.settings.victory));add(b.settings.players);
        add(b.settings.compact);
        if(b.landform) {
            add(unsigned(b.landform->stamps.size()));
            for(const auto& stamp:b.landform->stamps) {
                add(unsigned(stamp.tool));add(unsigned(stamp.x));add(unsigned(stamp.z));
            }
        }
        if(b.settings.weatherMode!=WeatherMode::Dynamic) add(unsigned(b.settings.weatherMode));
    }
    for(int p=0;p<b.settings.players;++p) {
        add(b.credits[p]);add(b.power[p]);add(b.demand[p]);add(b.defeated[p]);add(b.autoplay[p]);
        add(b.reserveCarriers[p]);add(b.fundedPads[p]);add(b.replacementAt[p]);
        if(!b.ticks) {
            add(b.settings.alliance[p]);add(b.settings.colors[p]);add(unsigned(b.settings.doctrine[p]));
            add(unsigned(b.settings.tactic[p]));add(unsigned(b.settings.difficulty[p]));
            add(b.settings.positions[p]);
        }
    }
    const auto addDesign=[&](Design d) {
        add(d.drive);add(d.hull);add(d.left);add(d.right);add(d.roof);add(d.platform);add(d.harvester);
    };
    const auto point=[&](Vec3 p){real(p.x);real(p.y);real(p.z);};
    add(unsigned(b.buildings.size()));
    for(const auto& site:b.buildings) {
        add(site.id);add(site.team);add(unsigned(site.type));
        real(site.pos.x);real(site.pos.z);real(site.hp);real(site.progress);
        add(site.builder);add(site.disabled);add(site.repairing);add(site.rallySet);
        if(site.rallySet) point(site.rally);
        add(site.target);add(site.nextScan);real(site.reload);add(site.harvesterPending);
        add(unsigned(site.queue.size()));
        for(const auto& job:site.queue) {add(unsigned(job.role));real(job.progress);addDesign(job.design);add(job.sequence);add(job.paid);}
    }
    const auto unit=[&](auto& self,const Unit& u)->void {
        add(u.id);add(u.team);add(unsigned(u.role));real(u.pos.x);real(u.pos.z);
        addDesign(u.design);real(u.deployment);add(u.deploying);add(u.rearmTicks);
        real(u.hp);real(u.maxHp);real(u.damageDealt);add(u.cargo);add(u.target);add(u.focus);add(unsigned(u.stance));
        add(u.stunnedUntil);add(u.bombs);add(u.returnTarget);add(u.recall);add(u.attackMove);
        for(int ready:u.ready) add(ready);
        add(u.repairId);add(u.repairPad);add(u.refitPad);add(u.refitTicks);add(u.refitPaid);
        if(u.refitPad>=0) addDesign(u.refitDesign);
        add(u.boarding);add(u.rescueTarget);add(u.serviceTicks);add(u.stars);
        add(u.nextPath);add(u.nextScan);add(u.lane);add(u.patrolling);add(u.pursuing);
        if(u.patrolling) {point(u.patrolStart);point(u.patrolEnd);}
        if(u.pursuing) point(u.post);
        add(unsigned(u.path.size()));
        for(auto p:u.path) point(p);
        add(unsigned(u.orders.size()));
        for(const auto& order:u.orders) {point(order.point);add(order.target);add(order.engage);}
        add(unsigned(u.passengers.size()));
        for(const auto& child:u.passengers) self(self,child);
    };
    add(unsigned(b.units.size()));
    for(const auto& u:b.units) unit(unit,u);
    for(const auto& [id,crew]:b.garrisons) {
        add(id);add(unsigned(crew.size()));
        for(const auto& u:crew) unit(unit,u);
    }
    for(const auto& e:b.effects) if(e.kind==Fx::Sonic || e.kind==Fx::Slag || e.kind==Fx::Shell || (e.kind==Fx::Rocket && e.structure==Structure::Missile)) {
        add(unsigned(e.kind));add(unsigned(e.role));add(e.team);add(e.shooter);
        if(e.kind==Fx::Sonic) {
            for(int id:e.sonicHits) add(id);
            add(e.sonicSite);
        }
        point(e.from);point(e.to);real(e.arc);real(e.age);real(e.duration);real(e.shotPower);
    }
    for(const auto& mine:b.mines) {
        add(mine.team);add(mine.source);add(mine.armedAt);real(mine.pos.x);real(mine.pos.z);real(mine.power);
    }
    for(const auto& site:b.works) {add(site.claimant);add(site.heldTicks);add(site.active);}
    for(const auto& site:b.relays) {add(site.owner);real(site.progress);real(site.pos.x);real(site.pos.z);}
    for(const auto& field:b.fields) {
        add(field.amount);
        if(!b.ticks) {real(field.pos.x);real(field.pos.z);}
    }
    for(const auto& s:b.street) real(s.hp);
    add(b.settings.wildlifeSeed);
    add(unsigned(b.wildlife.size()));
    for(const auto& a:b.wildlife) {
        add(unsigned(a.kind));point(a.pos);point(a.home);real(a.hp);real(a.incoming);
        real(a.yaw);real(a.heading);real(a.speed);real(a.stride);
        add(a.threat);add(a.decision);add(a.biteReady);add(a.deathTick);
    }
    for(const auto& site:b.city) {add(site.owner);real(site.hp);add(site.open);real(site.progress);}
    return n;
}

bool validMask(int mask,int players) {
    return players>=2 && players<=maxPlayers && mask>1 && (mask&1) && mask<(1<<players);
}
bool sendNow(Transport& t,const Bytes& data) {
    if(!t.send(data)) return false;
    t.poll();
    return t.connected();
}
void handOver(Battle& b,int slot) {
    if(b.defeated[slot]) return;
    b.autoplay[slot]=true;
    for(auto& site:b.buildings) if(site.team==slot) site.rallySet=site.rallyBlocked=false;
    for(auto& u:b.units) if(u.team==slot) {
        u.clearOrders();
        u.stance=Stance::Defensive;
        u.focus=u.lane=-1;
    }
}
} // namespace network_detail

std::string_view Duel::roomCode() const {return room?std::string_view(room->code()):std::string_view{};}

bool Duel::begin(Client& c,const std::string& ip,unsigned short port,const Skirmish* setup,int humanMask,
                 std::shared_ptr<RoomRelay> service) {
    if(demoEdition || (service && service->state()!=RoomRelay::Member)) return false;
    sector.reset();
    mapText.clear();
    settings=setup?*setup:c.battle.settings;
    arena=setup?c.arenaChoice:c.battle.arena;
    guest=service?service->id()!=1:!ip.empty();
    if(!setup && c.battle.ticks!=0) return false;
    if(!guest) {
        if(settings.mission || !settings.valid() || !validMask(humanMask,settings.players) ||
           unsigned(arena)>=titan::arenaCount || (settings.compact && arena!=compactArena(settings.compact)))
            return false;
        const auto& map=setup?c.charts.choice:c.charts.active;
        if(!(setup?c.charts.chosenFile:c.charts.activeFile).empty() || map!=stockMap(arena,settings.compact)) {
            if(!service || !setup || map.arena!=arena || map.compact!=settings.compact) return false;
            mapText=map.encode();
            if(mapText.empty()) return false;
            sector=map;
        }
    }
    room=std::move(service);
    if(room) {
        if(!(guest?wire.joinRoom(room,1):listener.listenRoom(room))) return false;
    } else if(!(guest?wire.join(ip,port):listener.host(port))) return false;
    peer=room?room->code():ip;
    portNumber=guest?wire.port():listener.port();
    lobbyRtt=-1;
    inviteIndex=0;
    invites.clear();
    if(!guest && !room) invites=localInvites(portNumber,!port);
    fromSetup=setup!=nullptr;
    fromLobby=c.panel==Panel::Network;
    humans=guest?3:humanMask;
    c.networked=true;
    c.cancelDrag();
    c.panel=Panel::Connection;
    c.noticeTime=0;
    return true;
}

void Duel::cycleInvite(bool next) {
    if(multipleInvites()) inviteIndex=(inviteIndex+(next?1:invites.size()-1))%invites.size();
}

void Duel::updateListing(Client& c) {
    if(!c.lan.active()) return;
    const int next=std::countr_zero(unsigned(humans&~joined));
    c.lan.roster(humanCount(),joinedCount(),next<settings.players && settings.alliance[next]==settings.alliance[0]);
}

bool Duel::canStartNow() const {
    if(!canFill()) return false;
    for(int i=1;i<settings.players;++i)
        if(!has(humans&~joined,i) && settings.alliance[i]!=settings.alliance[0]) return true;
    return false;
}

void Duel::startNow(Client& c) {
    if(!canStartNow()) return;
    // Leave preselected computers in the game. A cancelled guest can
    // leave a hole before another connected seat, including slot 1.
    const int active=((1<<settings.players)-1)&~(humans&~joined);
    Client::Roster finalRoster{settings,joined};
    finalRoster.keep(active);
    int n=1;
    for(int i=1;i<settings.players;++i) {
        if(!has(active,i)) {link(i).close();remotes[i].assigned=false;continue;}
        if(i!=n && has(joined,i)) {
            link(n).swap(link(i));
            remotes[n].assigned=true;
            remotes[i].assigned=false;
        }
        ++n;
    }
    settings=finalRoster.rules;
    humans=joined=finalRoster.humans;
    updateListing(c);
}

void Duel::fillVacancies(Client& c) {
    if(!canFill()) return;
    for(int i=1;i<maxPlayers;++i) if(!has(joined,i)) link(i).close();
    humans=joined;
    updateListing(c);
}

void Duel::start(Client& c) {
    c.lan.close();
    if(fromSetup) {
        // reset() installs the negotiated roster and map. Keep the local draft
        // available for a retry until every peer has confirmed the start.
        const auto draft=c.setup;
        const auto slots=c.networkSlots;
        const auto choice=c.arenaChoice;
        auto map=std::move(c.charts.choice);
        auto file=std::move(c.charts.chosenFile);
        c.charts.chosenFile.clear();
        c.reset(arena,false,settings,sector?&*sector:nullptr);
        c.setup=draft;
        c.networkSlots=slots;
        c.arenaChoice=choice;
        c.charts.choice=std::move(map);
        c.charts.chosenFile=std::move(file);
    } else if(guest || settings.players!=c.battle.settings.players)
        c.reset(arena,false,settings,sector?&*sector:nullptr);
    c.panel=Panel::Connection;
    c.staging=false;
    for(int i=0;i<settings.players;++i) c.battle.autoplay[i]=!has(humans,i);
    greeting=true;
    waitingSince=Clock::now();
}

bool Duel::hostLobby(Client& c) {
    const auto now=Clock::now();
    if(!greeting) {
        const int before=joined;
        // A nonblocking accept can miss a connection by microseconds.
        // Retry the first free seat next poll, while servicing existing peers.
        bool accepting=true;
        for(int i=1;i<settings.players;++i) if(has(humans,i)) {
            auto& channel=link(i);
            auto& entry=remotes[i];
            if(!entry.assigned) {
                if(!accepting) continue;
                if(!listener.accept(channel)) {accepting=false;continue;}
                entry.assigned=true;
                entry.deadline=now+15s;
            }
            channel.poll();
            Bytes data;
            bool lost=channel.failed() || (!has(joined,i) && now>entry.deadline);
            if(channel.receive(data)) {
                if(!has(joined,i) && data==Bytes{Join,protocolVersion}) joined|=1<<i;
                else lost=true;
            }
            if(lost) {
                channel.close();
                entry.assigned=false;
                accepting=false;
                joined&=~(1<<i);
            }
        }
        if(joined!=humans) {
            if(before!=joined || now>=heartbeat) {
                heartbeat=now+2s;
                updateListing(c);
                lobbyRtt=-1;
                for(int i=1;i<settings.players;++i) if(has(joined,i)) {
                    lobbyRtt=std::max(lobbyRtt,link(i).latencyMs());
                    sendNow(link(i),Bytes{Waiting,std::uint8_t(i),std::uint8_t(humans),std::uint8_t(joined),
                                          std::uint8_t(settings.players),mapCode(arena,settings.compact)});
                }
            }
            return false;
        }
        if(room) room->seal();
        std::random_device random;
        // A preloaded host world must keep the seed used to create its animals.
        if(fromSetup && !settings.wildlifeSeed) settings.wildlifeSeed=random() | 1u;
        start(c);
        const auto hash=signature(c.battle);
        for(int i=1;i<settings.players;++i) if(has(humans,i)) {
            auto& key=remotes[i].token;
            key={random(),random()};
            Bytes offer{Offer,protocolVersion,mapCode(arena,settings.compact),std::uint8_t(int(settings.night) | (int(settings.weatherMode)<<1)),
                        std::uint8_t(settings.victory),std::uint8_t(settings.players),
                        std::uint8_t(humans),std::uint8_t(i)};
            for(int p=0;p<settings.players;++p) {
                const auto& s=c.battle.settings;
                offer.insert(offer.end(),{std::uint8_t(s.alliance[p]),std::uint8_t(s.colors[p]),
                             std::uint8_t(s.doctrine[p]),std::uint8_t(s.difficulty[p]),std::uint8_t(s.tactic[p])});
            }
            for(int pad:settings.positions) offer.push_back(std::uint8_t(pad));
            push(offer,settings.wildlifeSeed);
            push(offer,hash);
            push(offer,key[0]);push(offer,key[1]);
            offer.insert(offer.end(),mapText.begin(),mapText.end());
            if(!sendNow(link(i),offer)) {disconnect(c,"Connection lost");return false;}
        }
    }
    bool complete=true;
    for(int i=1;i<settings.players;++i) if(has(humans,i) && !remotes[i].ack) {
        auto& channel=link(i);
        channel.poll();
        if(!channel.connected() || now-waitingSince>30s) {disconnect(c,"Connection lost");return false;}
        Bytes response;
        if(!channel.receive(response)) {complete=false;continue;}
        if(response.size()!=3 || response[0]!=Ack) {disconnect(c,"Incompatible match");return false;}
        endpoints[i].address=channel.remoteAddress();
        endpoints[i].port=room?channel.port():static_cast<unsigned short>(response[1]+256*response[2]);
        remotes[i].ack=true;
    }
    if(complete && !distributeEndpoints()) {disconnect(c,"Connection lost");return false;}
    return complete;
}

bool Duel::guestLobby(Client& c) {
    wire.poll();
    const auto now=Clock::now();
    if(wire.failed()) {disconnect(c,"Connection lost");return false;}
    if(!wire.connected()) return false;
    if(!requested) {
        waitingSince=now;
        requested=sendNow(wire,Bytes{Join,protocolVersion});
        if(!requested) {disconnect(c,"Connection lost");return false;}
    }
    Bytes data;
    if(!wire.receive(data)) {
        if(now-waitingSince>30s) disconnect(c,"Connection lost");
        return false;
    }
    auto invalid=[&](){disconnect(c,"Incompatible match");return false;};
    if(data==Bytes{Leave}) {disconnect(c,"Disconnected");return false;}
    if(greeting) {
        if(!readEndpoints(data)) return invalid();
        return true;
    }
    if(data.size()==6 && data[0]==Waiting) {
        if(!validMask(data[2],data[4]) || data[1]<1 || data[1]>=data[4] ||
           !has(data[3],data[1]) || (data[3]&~data[2]) || !(data[3]&1) ||
           !readMap(data[5],data[4],arena,settings.compact))
            return invalid();
        const int estimate=wire.latencyMs();
        if(estimate>=0) lobbyRtt=estimate;
        else if(!seat) lobbyRtt=int(std::chrono::duration_cast<std::chrono::milliseconds>(now-waitingSince).count());
        seat=data[1];humans=data[2];joined=data[3];
        settings.players=data[4];
        waitingSince=now;
        return false;
    }
    // Parse the entire final roster before replacing any local match.
    if(data.size()<8 || data[0]!=Offer || data[1]!=protocolVersion ||
       (data[3]>>1)>=int(WeatherMode::Count) || !validMask(data[6],data[5]) || data[7]<1 || data[7]>=data[5] ||
       !has(data[6],data[7])) return invalid();
    const auto fixed=24u+5u*data[5]+maxPlayers;
    if(data.size()<fixed || data.size()>fixed+(room?16384u:0u)) return invalid();
    auto rules=preset(data[5]);
    Arena location{};
    if(!readMap(data[2],rules.players,location,rules.compact)) return invalid();
    rules.night=(data[3]&1)!=0;
    rules.weatherMode=WeatherMode(data[3]>>1);
    rules.victory=VictoryRule(data[4]);
    int at=8;
    for(int p=0;p<rules.players;++p) {
        rules.alliance[p]=data[at++];
        rules.colors[p]=data[at++];
        rules.doctrine[p]=Doctrine(data[at++]);
        rules.difficulty[p]=Difficulty(data[at++]);
        rules.tactic[p]=Tactic(data[at++]);
    }
    for(auto& pad:rules.positions) pad=data[at++];
    rules.wildlifeSeed=read32(data,at);
    at+=4;
    if(!rules.valid()) return invalid();
    if(data.size()>fixed) {
        // Only plain map records. Never install a file chosen by a peer.
        sector=SectorMap::decode({reinterpret_cast<const char*>(data.data()+fixed),data.size()-fixed});
        if(!sector || sector->arena!=location || sector->compact!=rules.compact ||
           sector->capacity()<rules.players) return invalid();
    }
    if(room) room->seal();
    humans=joined=data[6];seat=data[7];
    settings=rules;
    arena=location;
    token={read32(data,at+4),read32(data,at+8)};
    start(c);
    auto& b=c.battle;
    if(read32(data,at)!=signature(b)) return invalid();
    flip(b,seat);
    c.camera.center(b.bases[0]);
    c.selected.clear();
    for(const auto& u:b.units) if(!u.team && u.role==Role::Tank) c.selected.push_back(u.id);
    // Only active multiplayer sessions need a standby listener. A machine
    // unable to bind can still play and connect to another successor.
    if(room) listener.listenRoom(room);
    else if(humanCount()>2) listener.hostEphemeral(peer.starts_with("127."));
    const auto port=listener.port();
    if(!sendNow(wire,Bytes{Ack,std::uint8_t(port),std::uint8_t(port>>8)})) disconnect(c,"Connection lost");
    return false;
}

void Duel::restore(Client& c) {
    if(!preview) return;
    auto& b=c.battle;
    // Keep references to speculative sites independent of the global ID allocator.
    if(auto* wall=b.building(c.wallAnchor);wall && !wall->team && wallType(wall->type)) {
        anchored=true;
        wallPoint=wall->pos;
    }
    if(auto* site=b.building(c.selectedBuilding);site && !site->team && !preview->building(site->id))
        selection={site->type,site->deployedFrom,site->pos};
    b=std::move(*preview);
    preview.reset();
}

void Duel::remap(Client& c) {
    auto& b=c.battle;
    if(anchored) {
        c.wallAnchor=b.wallAt(wallPoint);
        anchored=false;
    }
    if(selection.type==Structure::Count) return;
    c.selectedBuilding=-1;
    for(const auto& site:b.buildings) {
        if(site.team || site.type!=selection.type) continue;
        if(selection.vehicle>=0 ? site.deployedFrom==selection.vehicle :
           (site.pos.x==selection.pos.x && site.pos.z==selection.pos.z)) {
            c.selectedBuilding=site.id;
            break;
        }
    }
    if(c.selectedBuilding<0 && selection.vehicle>=0) {
        if(auto* u=b.find(selection.vehicle);u && !u->team) c.selected={selection.vehicle};
    }
    selection={};
}

void Duel::replayLocal(Battle& b) const {
    // The guest retains its framed input for retransmission. The host keeps raw orders.
    if(guest && local.size()>9) NetOrders::apply(b,std::span<const std::uint8_t>(local).subspan(9));
    if(!guest && !local.empty()) NetOrders::apply(b,local);
    if(!pending.empty()) NetOrders::apply(b,pending);
}

void Duel::present(Client& c) {
    if(preview || !ready) return;
    if(!pending.empty() || local.size()>(guest?9u:0u)) {
        preview=std::make_unique<Battle>(c.battle);
        replayLocal(c.battle);
    }
    remap(c);
}
void Duel::close() {
    wire.close();
    listener.close();
    candidate.close();
    for(auto& entry:remotes) entry.channel.close();
    room.reset();
    ready=false;
    heldBy=-1;
    pausePending=false;
    migration={};
    drainUntil=until={};
}
void Duel::leave() {
    if(guest) sendNow(wire,Bytes{Leave});
    else for(int i=1;i<maxPlayers;++i) if(i!=seat && has(joined,i)) sendNow(link(i),Bytes{Leave});
    finish();
}

void Duel::finish() {
    listener.close();
    ready=false;
    heldBy=-1;
    pausePending=false;
    until={};
    if(migrating()) abandonElection();
    drainUntil=Clock::now()+2s;
    flushFinalTurn();
}

// A large final turn can span several socket writes. Let result/menu
// frames flush the tail without blocking input or keeping a listener.
void Duel::flushFinalTurn() {
    if(drainUntil==Clock::time_point{}) return;
    bool pendingWrite=false;
    auto drain=[&](Transport& channel) {
        if(channel.hasPendingWrite()) channel.poll();
        if(channel.hasPendingWrite()) pendingWrite=true;
        else channel.close();
    };
    drain(wire);
    for(auto& remote:remotes) drain(remote.channel);
    if(!pendingWrite || Clock::now()>=drainUntil) close();
}
void Duel::disconnect(Client& c,const char* why) {
    c.lan.close();
    restore(c);
    close();
    c.networked=false;
    // Once start() replaced the previous battle, Back must not enter the
    // unconfirmed match. Waiting-room cancellations still keep a local game.
    if(!fromSetup || greeting) c.goHome(false);
    if(fromSetup) c.panel=fromLobby?Panel::Network:Panel::Maps;
    c.commandMessage(why,true);
}
NetOrders Duel::orders(Battle& b) {
    // Roll back the local preview before stepping the shared simulation.
    if(!preview) preview=std::make_unique<Battle>(b);
    return NetOrders(b,&pending,preview.get());
}

int Duel::secondsLeft() const {
    return std::max(0,int(std::chrono::ceil<std::chrono::seconds>(until-Clock::now()).count()));
}

void Duel::offline(Client& c) {
    restore(c);
    // Keep the remaining players together when a guest is missing.
    if(canReplaceMissing()) {
        replaceMissing(c);
        return;
    }
    leave();
    c.networked=false;
    auto& b=c.battle;
    // The local preview was rolled back above. Replay the two outstanding
    // batches in order when no further network turn will commit them.
    replayLocal(b);
    remap(c);
    local.clear();
    pending.clear();
    // Offline guest snapshots store the host's ordered deployment list,
    // plus the guest's seat. All other player data stays in local order.
    if(seat) std::swap(b.settings.positions[0],b.settings.positions[seat]);
    b.guestLayout=std::uint8_t(seat);
    b.autoplay[0]=false;
    for(int p=0;p<b.settings.players;++p) if(p!=seat && has(humans,p))
        handOver(b,p==0?seat:p);
    c.panel=c.previous=Panel::None;
    const int remote=guest?leader:std::countr_zero(unsigned(humans&~(1<<seat)));
    const int other=remote?remote:seat;
    if(humanCount()>2) c.commandMessage("Continuing offline");
    else if(other<b.settings.players && b.autoplay[other])
        c.commandMessage(b.allied(0,other)?"Computer took command of the allied army":
                                            "Computer took command of the opposing army");
}

void Duel::interrupted(Client& c,int lost,bool resigned) {
    restore(c);
    pausePending=false;
    if(guest) wire.close();
    else {
        link(lost).close();
        if(resigned) {
            drop|=1<<lost;
            joined&=~(1<<lost);
            if(heldBy>=0) publishPause(heldBy==lost?-1:heldBy);
            if(joined!=(1<<seat)) return;
        } else missing|=1<<lost;
    }
    c.cancelDrag();
    c.attackMode=c.hideUI=false;
    c.placing=Structure::Count;
    c.tool=None;
    c.refitting=c.refitPad=-1;
    c.noticeTime=0;
    c.panel=Panel::Connection;
    c.previous=Panel::None;
    ready=false;
    peerLeft=resigned;
    waitingSince={};
    if(resigned && !guest) {close();c.networked=false;return;}
    if(resigned && joinedCount()==2) {offline(c);return;}
    failoverAt=Clock::now()+(resigned?0s:2s);
    until=Clock::now()+25s;
    nextAttempt=guest?Clock::now()+125ms:Clock::time_point{};
    dialing=offered=false;
    heartbeat={};
}

void Duel::pauseOthers() {
    const auto now=Clock::now();
    if(now<heartbeat) return;
    heartbeat=now+1s;
    for(int i=1;i<settings.players;++i) if(i!=seat && has(joined&~missing,i))
        sendNow(link(i),Bytes{PauseTurn});
}

void Duel::resumed(Client& c) {
    until=waitingSince={};
    ready=true;
    if(!guest && heldBy>=0) publishPause(has(joined,heldBy)?heldBy:-1);
    if(migrating()) abandonElection();
    candidate.close();
    pendingCandidate=false;
    c.panel=Panel::None;
    c.commandMessage("Connection restored");
}

void Duel::replaceMissing(Client& c) {
    drop|=missing;
    joined&=~missing;
    missing=0;
    if(joined==(1<<seat)) {close();c.networked=false;return;}
    resumed(c);
}

// A guest may notice a broken link before the host does. Authenticate its
// replacement without waiting for the old socket to time out or pausing play.
void Duel::acceptReconnect(Client& c) {
    const auto now=Clock::now();
    if(!pendingCandidate) {
        if(!listener.accept(candidate)) return;
        pendingCandidate=true;
        attemptDeadline=now+2s;
    }
    candidate.poll();
    if(candidate.failed() || now>=attemptDeadline) {
        candidate.close();pendingCandidate=false;return;
    }
    Bytes data;
    if(!candidate.receive(data)) return;
    pendingCandidate=false;
    const bool vote=data.size()>=3 && data[0]==Vote;
    const bool resume=data.size()==14 && data[0]==ResumeLink;
    const int i=vote?data[2]:resume?data[1]:0;
    // A replacement may arrive after Input but before a slower seat submits.
    // Keep that Input and acknowledge without requesting a duplicate.
    if(!i || i==seat || i>=settings.players || !has(joined,i)) {
        candidate.close();return;
    }
    if(vote) {
        if(!retryCommit(i,data)) {candidate.close();return;}
    } else {
        const auto& key=remotes[i].token;
        const unsigned count=read32(data,10);
        if(read32(data,2)!=key[0] || read32(data,6)!=key[1] ||
           count>sent || sent-count>1) {candidate.close();return;}
        const bool repeat=count && count==sent && !remotes[i].submitted;
        if(!sendNow(candidate,Bytes{Accepted,std::uint8_t(repeat)}) ||
           (count && count<sent && !sendNow(candidate,lastBundle))) {
            candidate.close();return;
        }
    }
    link(i).swap(candidate);
    candidate.close();
    if(heldBy>=0) {
        remotes[i].deadline=now+8s;
        if(!sendNow(link(i),pauseState())) link(i).close();
    }
    missing&=~(1<<i);
    if(recovering() && !missing) resumed(c);
}

// A guest can trail the host by at most one committed turn. Preserve the
// last broadcast and one pending input per seat across a broken socket.
void Duel::recover(Client& c) {
    const auto now=Clock::now();
    if(now>=until) {
        if(guest && joinedCount()==2) offline(c);
        else if(guest) {close();c.networked=false;}
        else replaceMissing(c);
        return;
    }
    if(!guest) {
        // Detect simultaneous losses on the same recovery deadline.
        // Leave complete frames in their channels for the next collect().
        for(int i=1;i<settings.players;++i) if(i!=seat && has(joined&~missing,i)) {
            link(i).poll();
            if(!link(i).connected()) {link(i).close();missing|=1<<i;}
        }
        pauseOthers();
        acceptReconnect(c);
        return;
    }
    if(joinedCount()>2 && now>=failoverAt) {
        elect(c);
        // Keep retrying a broken individual uplink while no other player
        // has voted for a handover. Never commit to two coordinators.
        if(!recovering() || !c.networked || peerLeft || migration.offered || migration.agreed) return;
    }
    if(!dialing) {
        if(now<nextAttempt) return;
        nextAttempt=now+500ms;
        attemptDeadline=now+2s;
        offered=false;
        dialing=room?wire.joinRoom(room,portNumber):wire.join(peer,portNumber);
        if(!dialing) return;
    }
    wire.poll();
    if(wire.failed() || now>=attemptDeadline) {wire.close();dialing=false;return;}
    if(!wire.connected()) return;
    if(!offered) {
        Bytes request{ResumeLink,std::uint8_t(seat)};
        push(request,token[0]);push(request,token[1]);push(request,sent);
        offered=sendNow(wire,request);
        if(!offered) {wire.close();dialing=false;return;}
    }
    Bytes data;
    if(!wire.receive(data)) return;
    if(data.size()!=2 || data[0]!=Accepted || data[1]>1 ||
       (data[1] && (local.empty() || !sendNow(wire,local)))) {
        wire.close();dialing=false;return;
    }
    resumed(c);
}

// Control frames share the ordered TCP stream but never enter the simulation
// or its replayable input. Only the coordinator names a sender or pause owner.
void Duel::broadcast(const Bytes& data) {
    for(int i=1;i<settings.players;++i) if(i!=seat && has(joined&~missing,i))
        if(!sendNow(link(i),data)) link(i).close();
}

void Duel::postChat(int sender,std::string text) {
    if(!network_detail::validText(text,true)) return;
    if(!guest) {
        Bytes frame{RelayChat,std::uint8_t(sender)};
        frame.insert(frame.end(),text.begin(),text.end());
        broadcast(frame);
    }
    if(messages.size()==48) messages.pop_front();
    messages.push_back({sender,std::move(text),Clock::now()});
}

bool Duel::say(std::string text) {
    if(!ready || text.size()>chatLimit || !network_detail::validText(text,true)) return false;
    if(!guest) {postChat(seat,std::move(text));return true;}
    Bytes frame{SendChat};
    frame.insert(frame.end(),text.begin(),text.end());
    return sendNow(wire,frame);
}

Duel::Bytes Duel::pauseState() const {
    // Include departures so a second departure (the host) during the same
    // pause will not make the survivors wait for a player who already left.
    return {PauseState,std::uint8_t(heldBy+1),std::uint8_t(joined)};
}

void Duel::publishPause(int owner) {
    heldBy=owner;
    const auto now=Clock::now();
    waitingSince=now;
    nextPausePing=now+1s;
    if(owner>=0) for(auto& remote:remotes) remote.deadline=now+8s;
    broadcast(pauseState());
}

bool Duel::setPaused(bool value) {
    if(!ready || (value ? heldBy>=0 || pausePending : heldBy!=seat && !pausePending)) return false;
    if(!guest) {
        publishPause(value?seat:-1);
        return true;
    }
    if(!sendNow(wire,Bytes{RequestPause,std::uint8_t(value)})) return false;
    pausePending=value;
    return true;
}

// Keep reading even after the seat submitted its input. The resume request,
// chat, heartbeats and a deliberate exit can all follow that input.
bool Duel::readGuest(Client& c,int i) {
    auto& remote=remotes[i];
    auto& channel=link(i);
    for(int n=0;n<16;++n) {
        channel.poll();
        if(!channel.connected()) {interrupted(c,i,false);return false;}
        Bytes data;
        if(!channel.receive(data)) break;
        if(data==Bytes{Leave}) {
            interrupted(c,i,true);
            return c.networked;
        }
        if(data.size()==2 && data[0]==RequestPause && data[1]<=1) {
            if(data[1] && heldBy<0) publishPause(i);
            else if(!data[1] && heldBy==i) publishPause(-1);
            else sendNow(channel,pauseState());
            continue;
        }
        if(data==Bytes{PauseAck}) {
            remote.deadline=Clock::now()+8s;
            continue;
        }
        if(!data.empty() && data[0]==SendChat) {
            if(data.size()<=chatLimit+1) postChat(i,std::string(data.begin()+1,data.end()));
            continue;
        }
        if(remote.submitted || data.size()<9 || data.size()>9+NetOrders::tickBudget || data[0]!=Input ||
           read32(data,1)!=sent-1 || read32(data,5)!=previousHash) {
            disconnect(c,"Match out of sync");return false;
        }
        remote.commit.clear();
        remote.orders.assign(data.begin()+9,data.end());
        remote.submitted=true;
    }
    return true;
}

// Hold the next bundle at a six-tick boundary, preserving every submitted
// input until the owner releases the match or hands the seat over to AI.
bool Duel::collect(Client& c) {
    const auto now=Clock::now();
    if(waitingSince==Clock::time_point{}) waitingSince=now;
    bool complete=true;
    for(int i=1;i<settings.players;++i) if(i!=seat && has(joined,i)) {
        if(!readGuest(c,i)) return false;
        if(!has(joined,i)) continue;
        const auto& remote=remotes[i];
        if(heldBy>=0 ? now>=remote.deadline : !remote.submitted && now-waitingSince>8s) {
            interrupted(c,i,false);return false;
        }
        if(!remote.submitted) complete=false;
    }
    if(heldBy>=0 || !complete) {
        acceptReconnect(c);
        if(heldBy>=0) {
            if(now>=nextPausePing) {
                broadcast(pauseState());
                nextPausePing=now+1s;
            }
        } else if(now-waitingSince>2s) {
            c.notice="Waiting for player";c.noticeTime=.3f;
            pauseOthers();
        }
        return false;
    }
    // All seats have submitted. Drain late joins without retaining a
    // partial handshake across the next turn.
    if(pendingCandidate || listener.accept(candidate)) {
        candidate.close();
        pendingCandidate=false;
    }
    lastBundle={Bundle,std::uint8_t(drop)};
    push(lastBundle,sent-1);
    push(lastBundle,previousHash);
    for(int i=0;i<settings.players;++i) if(has(humans,i)) {
        auto& payload=i==seat?local:remotes[i].orders;
        push(lastBundle,unsigned(payload.size()));
        lastBundle.insert(lastBundle.end(),payload.begin(),payload.end());
        payload.clear();
        remotes[i].submitted=false;
    }
    return true;
}

bool Duel::receiveBundle(Client& c) {
    const auto now=Clock::now();
    if(waitingSince==Clock::time_point{}) waitingSince=now;
    for(int n=0;n<32;++n) {
        wire.poll();
        if(!wire.connected()) {interrupted(c,0);return false;}
        Bytes data;
        if(!wire.receive(data)) break;
        if(data==Bytes{Leave}) {interrupted(c,0,true);return false;}
        if(data==Bytes{PauseTurn}) {
            waitingSince=now;
            c.notice="Waiting for player";c.noticeTime=1.5f;
            continue;
        }
        if(data.size()==3 && data[0]==PauseState && data[1]<=settings.players &&
           !(data[2]&~humans) && has(data[2],seat) && has(data[2],leader) &&
           (!data[1] || has(data[2],data[1]-1))) {
            heldBy=int(data[1])-1;
            joined=data[2];
            pausePending=false;
            waitingSince=now;
            if(heldBy>=0 && !sendNow(wire,Bytes{PauseAck})) wire.close();
            continue;
        }
        if(data.size()>=2 && data[0]==RelayChat && data.size()<=chatLimit+2 &&
           data[1]<settings.players && has(humans,data[1])) {
            postChat(data[1],std::string(data.begin()+2,data.end()));
            continue;
        }
        heldBy=-1;
        lastBundle=std::move(data);
        return true;
    }
    if(now-waitingSince>8s) interrupted(c,0);
    else if(heldBy<0 && now-waitingSince>2s) {c.notice="Waiting for player";c.noticeTime=.3f;}
    return false;
}

bool Duel::applyBundle(Client& c) {
    const auto& data=lastBundle;
    if(data.size()<10 || data[0]!=Bundle || (data[1]&~humans) || has(data[1],leader) || has(data[1],seat) ||
       read32(data,2)!=sent-1 || read32(data,6)!=previousHash) return false;
    int pos=10;
    std::array<std::span<const std::uint8_t>,maxPlayers> inputs{};
    for(int i=0;i<settings.players;++i) if(has(humans,i)) {
        if(pos+4>int(data.size())) return false;
        const unsigned n=read32(data,pos);
        pos+=4;
        if(n>NetOrders::tickBudget || n>data.size()-pos) return false;
        inputs[i]=std::span<const std::uint8_t>(data).subspan(pos,n);
        pos+=int(n);
    }
    if(pos!=int(data.size())) return false;
    auto& b=c.battle;
    for(int i=0;i<settings.players;++i) if(!inputs[i].empty()) {
        flip(b,i);
        const bool valid=NetOrders::apply(b,inputs[i]);
        flip(b,i);
        if(!valid) return false;
    }
    for(int i=1;i<settings.players;++i) if(has(data[1],i)) {
        handOver(b,i);
        if(!b.defeated[i]) c.commandMessage(b.allied(seat,i)?"Computer took command of the allied army":
                                                            "Computer took command of the opposing army");
    }
    humans=joined=humans&~data[1];
    drop=0;
    return true;
}

bool Duel::before(Client& c) {
    if(room) {
        room->poll();
        if(room->state()==RoomRelay::Failed && !started) {
            disconnect(c,"Relay unavailable");
            return false;
        }
    }
    auto& b=c.battle;
    if(recovering()) {recover(c);return false;}
    if(!started) {
        if(!(guest?guestLobby(c):hostLobby(c))) return false;
        if(guest || fromSetup) c.prepareSetup();
        fromSetup=false;
        c.panel=Panel::None;
        c.commandMessage(humanCount()>2?"Players connected":
                         b.allied(0,guest?seat:std::countr_zero(unsigned(humans&~1)))?"Ally connected":"Opponent connected");
        started=ready=true;
        waitingSince={};
        return false;
    }
    if(b.ticks%window) {
        restore(c);
        // Keep flushing large orders and broadcasts on slow connections.
        if(guest) wire.poll();
        else for(int i=1;i<settings.players;++i) if(i!=seat && has(joined,i)) link(i).poll();
        return true;
    }
    if(sent && !(guest?receiveBundle(c):collect(c))) return false;
    restore(c);
    waitingSince={};
    flip(b,seat);
    if(sent && !applyBundle(c)) {
        flip(b,seat);disconnect(c,"Match out of sync");return false;
    }
    previousHash=signature(b);
    flip(b,seat);
    if(guest) {
        local={Input};
        push(local,sent);
        push(local,previousHash);
        local.insert(local.end(),pending.begin(),pending.end());
        pending.clear();
        if(!sendNow(wire,local)) wire.close();
    } else {
        if(sent) for(int i=1;i<settings.players;++i) if(i!=seat && has(humans,i)) {
            if(!sendNow(link(i),lastBundle)) link(i).close();
        }
        local.clear();
        local.swap(pending);
    }
    ++sent;
    return true;
}
void Duel::advance(Battle& b) {
    flip(b,seat);
    b.step();
    flip(b,seat);
}
NetOrders Client::orders() {
    if(networked) return duel->orders(battle);
    return NetOrders(battle,nullptr);
}
} // namespace tc
