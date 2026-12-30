#include "client.hpp"
#include "net_orders.hpp"
#include "duel_protocol.hpp"
#include "keys.hpp"
#include "layout_ui.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

namespace tc {
struct DuelFixture {
    static bool submitted(const Duel& d,int seat) {return d.remotes[seat].submitted;}
    static bool hasVote(const Duel& d) {return d.migration.agreed!=0;}
    static void endGrace(Duel& d) {d.migration.reduceAt={};}
    static void nextRound(Duel& d) {d.migration.rotate={};}
    // Simulate one LAN participant while keeping every socket on this PC.
    static void markLanSeat(Duel& d,int seat) {
        if(d.loopbackSeats!=(d.humans&~1)) throw std::runtime_error("loopback seat detection");
        d.loopbackSeats&=~(1<<seat);
    }
    // Keep the original socket open at the other end, but let the voter
    // reconnect without consuming the successor's first Takeover.
    static void loseTakeover(Duel& voter,Transport& stale) {
        voter.remotes[voter.successor()].channel.swap(stale);
    }
};
}

namespace {
using namespace tc;
using Clock=std::chrono::steady_clock;

void check(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}

int local(int viewer,int seat) {
    return seat==viewer?0:seat==0?viewer:seat;
}

struct Room {
    std::vector<std::unique_ptr<Client>> clients;
    Skirmish rules=preset(8,2);
    int recovered{};

    Client& host() {
        for(auto& c:clients) if(c->duel && !c->duel->guest) return *c;
        throw std::runtime_error("missing network host");
    }
    Client& player(int seat) {
        for(auto& c:clients) if(c->duel->seat==seat) return *c;
        throw std::runtime_error("missing network seat");
    }
    Client& add(int mask=0) {
        auto& c=*clients.emplace_back(std::make_unique<Client>());
        c.muted=true;
        c.audio.mute(true);
        c.duel=std::make_unique<Duel>();
        c.reset(mask?Arena::Pier:Arena::Polar,false,mask?rules:preset(2));
        c.panel=Panel::Network;
        if(mask) check(c.duel->begin(c,"",0,&c.setup,mask),"host");
        else check(c.duel->begin(c,"127.0.0.1",host().duel->port(),&c.setup),"join");
        return c;
    }
    explicit Room(int mask) {
        rules.colors={4,2,6,0,3,7,5,1};
        rules.positions={0,1,3,2,5,4,7,6};
        rules.victory=VictoryRule::Headquarters;
        rules.night=true;
        for(int p=0;p<8;++p) {
            rules.doctrine[p]=Doctrine(p%3);
            rules.difficulty[p]=Difficulty(p%4);
            rules.tactic[p]=Tactic((p+2)%4);
        }
        add(mask);
    }
    template<typename Done> void pump(Done done,const char* why,int target=-1) {
        const auto limit=Clock::now()+std::chrono::seconds(20);
        while(!done()) {
            if(Clock::now()>=limit) {
                for(auto& c:clients) std::fprintf(stderr,"seat=%d tick=%d ready=%d joined=%d notice=%s\n",
                    c->duel->seat,c->battle.ticks,c->duel->ready,c->duel->joined,c->notice.c_str());
                throw std::runtime_error(why);
            }
            for(auto& c:clients) {
                if(c->networked && (!c->duel->ready || c->battle.ticks<target)) c->tick();
                if(c->duel->recovering()) recovered|=1<<c->duel->seat;
            }
            std::this_thread::yield();
        }
    }
    void advance(int target) {
        pump([&]{
            bool all=true;
            for(auto& c:clients) {
                check(c->networked,"unexpected disconnect");
                if(!c->duel->ready || c->battle.ticks<target) all=false;
            }
            return all;
        },"turn timeout",target);
        for(auto& c:clients) check(c->battle.ticks==target,"missed tick boundary");
    }
    void roster(int humans,int leader=0) {
        int seats=0;
        for(const auto& c:clients) {
            auto& b=c->battle;
            const auto& s=b.settings;
            const int viewer=c->duel->seat;
            check(viewer>=0 && viewer<8 && !(seats&(1<<viewer)),"duplicate or invalid seat");
            seats|=1<<viewer;
            check(c->duel->coordinator()==leader && c->duel->guest==(viewer!=leader),"wrong coordinator");
            check(c->duel->humans==humans && b.arena==Arena::Pier && b.night &&
                  s.players==8 && s.victory==rules.victory,"wrong match");
            for(int p=0;p<8;++p) {
                const int q=local(viewer,p);
                check(s.colors[q]==rules.colors[p] && s.alliance[q]==rules.alliance[p] &&
                      s.positions[q]==rules.positions[p] &&
                      s.doctrine[q]==rules.doctrine[p] && s.difficulty[q]==rules.difficulty[p] &&
                      s.tactic[q]==rules.tactic[p],"slot settings");
                check(b.autoplay[q]==!(humans&(1<<p)),"wrong controller");
                check(lengthSq(b.bases[q]-host().battle.bases[local(leader,p)])<.001f &&
                      lengthSq(b.bases[q]-startPoint(b.arena,8,rules.positions[p]))<.001f,"wrong starting position");
            }
        }
        check(seats==humans,"wrong human roster");
    }
};

Structure purchase(int seat) {return seat%2?Structure::Power:Structure::Barracks;}
void build(Client& c,Structure type) {
    auto& b=c.battle;
    for(int z=-5;z<=5;++z) for(int x=-5;x<=5;++x) {
        const auto plot=snapBuild(type,b.bases[0]+Vec3{x*10.f,0,z*10.f});
        if(!b.canBuild(type,plot) && c.orders().build(type,plot)) return;
    }
    throw std::runtime_error("no opening build plot");
}

void sharedPause() {
    Room r(15);
    for(int i=1;i<=3;++i) r.add();
    r.advance(0);
    auto& owner=*r.player(3).duel;
    auto& observer=*r.player(2).duel;
    const auto funds=r.player(3).battle.credits[0];
    build(r.player(3),Structure::Power);
    r.advance(2);
    check(owner.setPaused(true) && owner.pauseRequested(),"guest requested a pause");
    auto all=[&](auto condition) {
        return std::all_of(r.clients.begin(),r.clients.end(),[&](const auto& c){
            check(c->networked,"lost a paused player");
            return c->duel->ready && condition(*c->duel);
        });
    };
    r.pump([&]{return all([](const Duel& d){return d.pauseOwner()==3;});},"shared pause",90);
    const int tick=r.host().battle.ticks;
    check(tick%network_detail::window==0 && !owner.pauseRequested(),"pause outside a turn");
    check(!observer.setPaused(false) && !r.host().duel->setPaused(false) &&
          !observer.setPaused(true),"another seat changed a guest pause");
    // The host must enforce ownership even if a client bypasses the menu.
    check(network_detail::sendNow(observer.wire,{network_detail::RequestPause,0}),"send unauthorized resume");
    check(!observer.say("") && !observer.say("    ") && !observer.say("two\nlines") &&
          !observer.say("\xc0\x80") && !observer.say(std::string(Duel::chatLimit+1,'x')),
          "accepted invalid chat");
    const std::string message="Rally at the depot \xe2\x86\x92";
    check(observer.say(message),"guest chat while paused");
    r.pump([&]{return all([](const Duel& d){return d.chat().size()==1;});},"relay guest chat",90);
    for(auto& c:r.clients) {
        const auto& d=*c->duel;
        check(d.pauseOwner()==3 && c->battle.ticks==tick,"pause bypassed");
        check(d.chat().back().seat==2 && d.chat().back().text==message,"wrong chat attribution");
    }

    // A non-owner can leave without releasing another player's pause.
    observer.leave();
    std::erase_if(r.clients,[](auto& c){return c->duel->seat==2;});
    r.pump([&]{return all([](const Duel& d){return d.joinedCount()==3;});},"leave while paused",90);
    owner.joined|=1<<2; // The last PauseState missed this voter.
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());
    r.pump([&]{return all([](const Duel& d){return d.coordinator()==1;});},"migration while paused",90);
    check(r.host().duel->say("Still here"),"successor chat");
    r.pump([&]{return all([](const Duel& d){return d.chat().size()==2;});},"chat after migration",90);
    for(auto& c:r.clients)
        check(c->battle.ticks==tick && c->duel->pauseOwner()==3 && c->duel->chat().back().seat==1,
              "host departure released another player's pause");
    check(owner.setPaused(false),"owner could not resume");
    r.advance(tick+30);
    r.roster(10,1);
    for(auto& c:r.clients) {
        const int team=local(c->duel->seat,3);
        check(c->duel->pauseOwner()==-1 && c->battle.credits[team]==funds-spec(Structure::Power).cost,
              "pause lost or replayed a purchase");
    }
}

void pauseDeparture() {
    Room r(15);
    for(int i=1;i<=3;++i) r.add();
    r.advance(4);
    auto& owner=*r.player(1).duel;
    check(owner.setPaused(true),"pause before reconnect");
    auto paused=[&](int seat) {
        return std::all_of(r.clients.begin(),r.clients.end(),[&](const auto& c){
            return c->networked && c->duel->ready && c->duel->pauseOwner()==seat;
        });
    };
    r.pump([&]{return paused(1);},"guest pause",90);
    const int tick=r.host().battle.ticks;
    // This seat already submitted its input. Keep the old socket open so
    // the host sees no EOF, then repeat with a complete TCP disconnect.
    Transport stale;
    owner.wire.swap(stale);
    r.pump([&]{return (r.recovered&2) && paused(1);},"early reconnect during pause",90);
    check(!(r.recovered&1) && r.host().battle.ticks==tick,"host timed out on a paused reconnect");
    r.recovered=0;
    owner.wire.close();
    r.pump([&]{return (r.recovered&2) && paused(1);},"restore paused guest",90);
    check(r.host().battle.ticks==tick,"reconnection released pause");
    owner.leave();
    std::erase_if(r.clients,[](auto& c){return c->duel->seat==1;});
    r.advance(tick+24);
    r.roster(13);
    check(r.host().duel->setPaused(true),"host pause");
    r.pump([&]{return paused(0);},"host pause confirmation",90);
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());
    r.advance(tick+48);
    r.roster(12,2);
    check(paused(-1),"departed host kept pause ownership");
}

void offlineChoice() {
    Room r(7);
    r.add();
    r.add();
    r.advance(0);
    auto& c=r.host();
    // Tick only the host so the remaining guest has no queued turn
    // masking the second disconnect during the reconnect countdown.
    c.duel->wire.close();
    for(int i=0;i<7;++i) c.tick();
    check(c.panel==Panel::Connection && c.duel->canReplaceMissing(),
          "host can keep playing online with the remaining guest");
    r.player(2).duel->wire.close();
    const auto limit=Clock::now()+std::chrono::seconds(5);
    while(c.duel->canReplaceMissing() && Clock::now()<limit) {
        c.tick();
        std::this_thread::yield();
    }
    check(c.networked && c.duel->recovering() && c.duel->humanCount()==3 && !c.duel->canReplaceMissing(),
          "last human should be offered offline play during recovery");
    c.key(VK_RETURN,false,false);
    check(!c.networked && c.panel==Panel::None && !c.battle.autoplay[0] &&
          c.battle.autoplay[1] && c.battle.autoplay[2],"offline action did not hand both armies to AI");
}

void wallChain() {
    Room r(3);
    auto& c=r.add();
    r.advance(0);
    auto& b=c.battle;
    const auto funds=b.credits[0];
    Vec3 start{};
    bool found=false;
    for(int z=-40;z<=40 && !found;z+=10) for(int x=-50;x<=20 && !found;x+=10) {
        start=snapBuild(Structure::Wall,b.bases[0]+Vec3{float(x),0,float(z)});
        found=true;
        for(int i=0;i<4;++i)
            if(b.canBuild(Structure::Wall,start+Vec3{buildCell*i,0,0})) found=false;
    }
    check(found,"four network wall cells");
    c.camera.resize(1920,1080);
    c.camera.center(start+Vec3{15,0,0});
    c.placing=Structure::Wall;
    c.wallAnchor=-1;
    auto click=[&](int i) {
        c.pointer(c.camera.screen(onGround(b.arena,start+Vec3{buildCell*i,0,0})));
        c.press(0,false);
        c.release(0,false);
    };
    click(0);
    const int predicted=c.wallAnchor;
    check(predicted>0 && predicted==b.wallAt(start),"initial network wall click");
    build(r.host(),Structure::Power); // Award the predicted ID to the other seat.
    r.advance(1);
    check(c.wallAnchor==b.wallAt(start) && b.wallAt(start)>0,"lost pending anchor");
    click(3);
    const auto end=start+Vec3{3*buildCell,0,0};
    r.advance(7);
    check(c.wallAnchor==b.wallAt(end) && c.wallAnchor>0,"wall anchor after the first commit");
    r.advance(20);
    const auto& remote=r.host().battle;
    check(b.wallAt(start)!=predicted && c.wallAnchor==b.wallAt(end) && b.credits[0]==remote.credits[1] &&
          b.credits[0]==funds-4*spec(Structure::Wall).cost,"wall cost or anchor after reconciliation");
    for(int i=0;i<4;++i) {
        const auto* site=remote.building(b.wallAt(start+Vec3{buildCell*i,0,0}));
        check(site && site->team==1 && site->type==Structure::Wall,"wall not replicated");
    }
}

void predictedOrders() {
    Room r(3);
    auto& c=r.add();
    r.advance(0);
    auto& b=c.battle;
    const int truck=c.selected.front(),guard=c.selected.back();
    auto& driver=*std::find_if(b.units.begin(),b.units.end(),[&](const Unit& u){return u.id==truck;});
    driver.role=Role::BunkerTruck;
    for(int z=-50;z<=50 && b.deployIssue(truck);z+=10)
        for(int x=-50;x<=50 && b.deployIssue(truck);x+=10)
            driver.pos=onGround(b.arena,b.bases[0]+Vec3{float(x),0,float(z)});
    check(!b.deployIssue(truck),"no bunker plot");
    for(auto& u:r.host().battle.units) if(u.id==truck) {
        u.role=Role::BunkerTruck;
        u.pos=driver.pos;
    }
    c.selected={truck};
    c.key('J',false,false);
    const auto predicted=c.selectedBuilding;
    check(predicted>0 && !b.find(truck),"initial deployment");
    int soldier=-1;
    for(const auto& u:b.units) if(!u.team && u.role==Role::Rifleman) {soldier=u.id;break;}
    check(soldier>0,"rifleman fixture");
    check(c.orders().enter({soldier},predicted),"enter predicted bunker");
    build(r.host(),Structure::Power);
    r.advance(1);
    check(b.building(c.selectedBuilding) && b.building(c.selectedBuilding)->deployedFrom==truck &&
          !b.find(truck) && c.duel->committed(b).find(truck),
          "deployment flickered or affected the synchronized tick");
    r.advance(14);
    const int bunker=c.selectedBuilding;
    check(bunker!=predicted && b.building(bunker) && b.building(bunker)->type==Structure::FieldBunker &&
          b.building(bunker)->team==0 && !b.find(truck),"deployment selected a different player's site");
    for(auto& view:r.clients) {
        auto& world=view->battle;
        auto& crew=world.garrisons[bunker];
        if(!crew.empty()) {
            check(crew.front().id==soldier,"wrong garrison");
            continue;
        }
        check(world.find(soldier) && world.find(soldier)->boarding==bunker,"predicted bunker order lost");
        crew.push_back(*world.find(soldier));
        crew.back().boarding=-1;
        crew.back().path.clear();
        std::erase_if(world.units,[&](const Unit& u){return u.id==soldier;});
    }
    c.key('U',false,false);
    for(int tick:{15,19,26}) {
        r.advance(tick);
        check(c.selected==std::vector<int>{soldier} && b.find(soldier),"evacuation lost selection");
    }
    check(r.host().battle.find(soldier),"evacuation not replicated");
    c.selected={guard};
    c.key('K',false,false);
    r.advance(31);
    check(b.find(guard)->stance==Stance::Aggressive,"first stance lost");
    c.key('K',false,false);
    build(c,Structure::Barracks);
    r.advance(33);
    check(b.find(guard)->stance==Stance::Hold,"second stance used stale state");
    r.advance(44);
    check(r.host().battle.find(guard)->stance==Stance::Hold,"stance not synchronized");
    const int funds=spec(Role::Rifleman).cost;
    for(auto& view:r.clients) {
        const int team=local(view->duel->seat,1);
        auto& world=view->battle;
        for(auto& site:world.buildings) if(site.type==Structure::Barracks && site.team==team) site.progress=1;
        world.credits[team]=funds;
    }
    c.produce(Role::Rifleman);
    r.advance(49);
    check(b.pending(Role::Rifleman)==1 && !b.credits[0],"missing pending purchase");
    c.produce(Role::Rifleman);
    check(c.notice=="Insufficient credits" && b.pending(Role::Rifleman)==1,"stale production budget");
    c.produce(Role::Rifleman,{}, {},1,true);
    r.advance(51);
    check(b.pending(Role::Rifleman)==0 && b.credits[0]==funds,"pending cancellation lost");
    r.advance(64);
    check(!b.pending(Role::Rifleman) && b.credits[0]==funds && r.host().battle.credits[1]==funds,
          "purchase or refund replayed twice");
}

void everyone() {
    Room r(255);
    for(int i=1;i<8;++i) r.add();
    r.advance(0);
    r.roster(255);
    std::array<int,8> guards{},scouts{},balance{};
    std::array<Vec3,8> origin{};
    for(int i=0;i<8;++i) {
        auto& c=r.player(i);
        check(c.selected.size()==2,"tank selection");
        guards[i]=c.selected[0];
        scouts[i]=c.selected[1];
        balance[i]=c.battle.credits[0];
        origin[i]=c.battle.find(scouts[i])->pos;
    }
    // All eight clients send commands in the same window, including one
    // rejected attempt to order their own ally's tank.
    for(int i=0;i<8;++i) {
        auto& c=r.player(i);
        check(!c.orders().setStance({guards[i^1]},Stance::Aggressive),"ordered allied unit");
        check(c.orders().setStance({guards[i]},Stance::Hold),"hold order");
        build(c,purchase(i));
        const auto dir=c.battle.bases[0].z<0?1.f:-1.f;
        check(!c.orders().move({scouts[i]},origin[i]+Vec3{0,0,dir*12}),"move order");
    }
    r.advance(1);
    r.player(5).duel->wire.close();
    r.player(2).duel->wire.close();
    r.advance(96);
    check((r.recovered&0x24)==0x24,"simultaneous guests never entered recovery");
    r.roster(255);
    for(const auto& c:r.clients) {
        const auto& b=c->battle;
        check(b.buildings.size()==16,"missing or duplicate purchases");
        for(int p=0;p<8;++p) {
            const int q=local(c->duel->seat,p);
            const auto* guard=b.find(guards[p]);
            const auto* scout=b.find(scouts[p]);
            check(guard && guard->team==q && guard->stance==Stance::Hold,"guard ownership or order");
            check(scout && scout->team==q && lengthSq(scout->pos-origin[p])>.01f &&
                  !lengthSq(scout->pos-r.host().battle.find(scouts[p])->pos),"movement diverged");
            check(b.credits[q]==balance[p]-spec(purchase(p)).cost,"purchase charged incorrectly");
            check(std::count_if(b.buildings.begin(),b.buildings.end(),[&](const auto& site){
                return site.team==q && site.type==purchase(p) && site.progress>0;
            })==1,"building owner or type");
        }
    }
    r.player(3).duel->leave();
    std::erase_if(r.clients,[](const auto& c){return c->duel->seat==3;});
    r.advance(138);
    r.roster(255^(1<<3));
    auto& last=r.player(7);
    auto mask=255^(1<<3);
    int tick=138;
    for(int departing:{0,1,2,4,5}) {
        auto& current=r.player(departing);
        check(!current.duel->guest,"wrong host before exit");
        if(departing==0) {
            current.key(VK_ESCAPE,false,false);
            current.activate(ReturnHome);
            check(!current.networked && current.panel==Panel::Main,"leave via pause");
        } else current.duel->leave();
        std::erase_if(r.clients,[&](const auto& c){return c->duel->seat==departing;});
        mask&=~(1<<departing);
        r.advance(tick+=24);
        r.roster(mask,std::countr_zero(unsigned(mask)));
        check(!last.battle.autoplay[0] && last.battle.find(guards[7])->stance==Stance::Hold,
              "takeover altered a survivor's orders");
        if(!departing) {
            last.duel->wire.close();
            r.advance(tick+=24);
            r.roster(mask,1);
        }
    }
    check(r.host().duel->seat==6,"last host");
    r.host().duel->leave();
    r.pump([&]{return !last.networked;},"last guest did not continue",tick+12);
    check(last.panel==Panel::None,"last guest required manual handover");
    const int paused=last.battle.ticks;
    check(last.battle.guestLayout==7,"wrong view after offline handover");
    for(int q=0;q<8;++q)
        check(last.battle.autoplay[q]==(q!=0) &&
              lengthSq(last.battle.bases[q]-last.battle.startingPoint(q))<.001f,"offline controller or spawn");
    last.tick();
    check(last.battle.ticks==paused+1,"offline battle did not resume");
}

void migratedBattle() {
    // Host and three humans interleaved with four computers. Submit one
    // order before the cut and one while the previous input is in flight.
    Room r(0b10100101);
    for(int i=0;i<3;++i) r.add();
    r.advance(0);
    auto& successor=r.player(2);
    auto& guest=r.player(7);
    const int guard=successor.selected[0];
    const int scout=guest.selected[0];
    check(successor.orders().setStance({guard},Stance::Hold),"outstanding new host order");
    build(guest,Structure::Power);
    const int paid=guest.battle.credits[0];
    r.advance(1);
    check(guest.orders().setStance({scout},Stance::Hold),"next guest order");
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());
    r.advance(36);
    r.roster(0b10100100,2);
    for(auto& c:r.clients) {
        const auto& b=c->battle;
        check(b.find(guard)->stance==Stance::Hold && b.find(scout)->stance==Stance::Hold,
              "takeover lost pending orders");
        check(b.credits[local(c->duel->seat,7)]==paid,"purchase charged twice after takeover");
    }
    r.player(5).duel->leave();
    std::erase_if(r.clients,[](auto& c){return c->duel->seat==5;});
    r.advance(1800);
    r.roster(0b10000100,2);
    for(auto& c:r.clients)
        check(c->battle.stats[c->duel->seat].built>0,"former host AI did not build");
    guest.duel->wire.close();
    r.advance(1890);
    r.roster(0b10000100,2);
}

void minorityCannotElect() {
    Room r(31);
    for(int i=1;i<=4;++i) r.add();
    r.advance(6);
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());
    r.clients.resize(2); // Only two of four guests can reach one another.
    auto& candidate=r.player(1);
    auto& d=*candidate.duel;
    r.pump([&]{return DuelFixture::hasVote(d);},"missing minority vote",18);
    DuelFixture::endGrace(d);
    candidate.tick();
    check(d.coordinator()==0 && d.migrating() && d.recovering(),"half of the guests elected a host");
}

void simultaneousLoss() {
    Room r(15);
    for(int i=1;i<=3;++i) r.add();
    r.advance(6);
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());
    r.clients.pop_back();
    r.advance(30);
    r.roster(6,1);
}

void missedDepartureOfFirstCandidate(bool lan) {
    Room r(15);
    for(int i=1;i<=3;++i) r.add();
    r.advance(6);
    auto& informed=*r.player(2).duel;
    auto& stale=*r.player(3).duel;
    if(lan) {
        DuelFixture::markLanSeat(informed,1);
        DuelFixture::markLanSeat(stale,1);
    }
    check(stale.setPaused(true),"pause before losing first candidate");
    r.pump([&]{return informed.pauseOwner()==3 && stale.pauseOwner()==3;},"guest pause",90);
    r.player(1).duel->leave();
    std::erase_if(r.clients,[](auto& c){return c->duel->seat==1;});
    r.pump([&]{return informed.joined==13 && stale.joined==13;},"guest departure",90);
    stale.joined|=1<<1; // Last PauseState did not reach this guest.
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());
    r.pump([&]{return informed.migrating() && stale.migrating();},"begin split election",90);
    check(informed.successor()==2 && stale.successor()==1,"unexpected first candidates");
    // Advance the election clocks without sleeping through the first round.
    DuelFixture::nextRound(informed);
    DuelFixture::nextRound(stale);
    for(auto& c:r.clients) c->tick();
    check(informed.successor()==2 && stale.successor()==2,"different second candidates");
    r.pump([&]{return informed.ready && stale.ready;},"converge after missing PauseState",90);
    r.roster(12,2);
    check(informed.pauseOwner()==3 && stale.setPaused(false),"surviving pause owner lost control");
    r.advance(r.host().battle.ticks+30);
}

void mixedAddresses() {
    Room r(15);
    for(int i=1;i<=3;++i) r.add();
    r.advance(6);
    for(auto& c:r.clients) if(c->duel->guest) DuelFixture::markLanSeat(*c->duel,3);
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());
    r.advance(24);
    r.roster(14,3);
    // The remaining two local guests can host for each other again.
    r.host().duel->leave();
    std::erase_if(r.clients,[](auto& c){return c->duel->seat==3;});
    r.advance(42);
    r.roster(6,1);
}

void asymmetricDisconnect() {
    Room r(3);
    auto& guest=r.add();
    r.advance(0);
    const int funds=guest.battle.credits[0];
    build(guest,Structure::Power);
    // The guest loses its uplink before submitting. The host sees no EOF.
    Transport stale;
    guest.duel->wire.swap(stale);
    r.advance(24);
    r.roster(3);
    check(r.recovered==2,"host timed out before accepting a guest reconnect");
    check(guest.battle.credits[0]==funds-spec(Structure::Power).cost &&
          r.host().battle.credits[1]==guest.battle.credits[0],"resumed input lost or charged twice");
}

void earlyResumeAfterInput() {
    Room r(7);
    auto& guest=r.add();
    r.add();
    r.advance(0);
    const int funds=guest.battle.credits[0];
    build(guest,Structure::Power);
    // Keep seat 2 at tick zero until seat 1 has submitted and reconnected.
    auto slow=std::move(r.clients.back());
    r.clients.pop_back();
    r.advance(6);
    auto& host=*r.host().duel;
    r.pump([&]{return DuelFixture::submitted(host,1);},"waiting for fast guest",7);
    Transport stale;
    guest.duel->wire.swap(stale);
    r.pump([&]{return (r.recovered&2) && guest.duel->ready;},"resume after submitting input",7);
    check(!(r.recovered&1) && DuelFixture::submitted(host,1),"lost the submitted input");
    r.clients.push_back(std::move(slow));
    r.advance(24);
    r.roster(7);
    check(guest.battle.credits[0]==funds-spec(Structure::Power).cost,"reconnected input applied twice");
}

void missedTakeover() {
    Room r(7);
    r.add();
    r.add();
    r.advance(0);
    auto& leader=r.player(1);
    auto& voter=r.player(2);
    const int funds=voter.battle.credits[0];
    build(voter,Structure::Power);
    r.advance(6);
    r.host().duel->leave();
    r.clients.erase(r.clients.begin());

    // Stop exactly after the decision reaches the successor's send buffer.
    const auto limit=Clock::now()+std::chrono::seconds(5);
    while(leader.duel->guest && Clock::now()<limit) {
        leader.tick();
        if(leader.duel->guest) voter.tick();
    }
    check(leader.duel->ready && !leader.duel->guest && voter.duel->successor()==1,
          "missed the takeover notification window");
    Transport stale;
    DuelFixture::loseTakeover(*voter.duel,stale);
    check(stale.connected(),"no live notification socket");
    r.advance(30);
    r.roster(6,1);
    check(!(r.recovered&2),"successor timed out before accepting a repeated vote");
    check(voter.battle.credits[0]==funds-spec(Structure::Power).cost &&
          leader.battle.credits[2]==voter.battle.credits[0],"lost or duplicated input after repeated vote");
}

void missedBroadcast(int lagger) {
    // All three survivors submitted their purchases. Only two saw the
    // broadcast before the host exited. The lagger can be the new host.
    Room r(0b10100101);
    for(int i=0;i<3;++i) r.add();
    r.advance(0);
    const int funds=r.player(lagger).battle.credits[0];
    for(int p:{2,5,7}) build(r.player(p),Structure::Power);
    r.advance(6);
    auto& lag=r.player(lagger);
    const int guard=lag.selected[0];
    check(lag.orders().setStance({guard},Stance::Hold),"next unsent order");
    auto& old=r.host();
    const auto end=Clock::now()+std::chrono::seconds(3);
    while(old.battle.ticks==6 && Clock::now()<end) old.tick();
    check(old.battle.ticks==7,"host failed to commit");
    lag.duel->wire.close();
    old.duel->leave();
    r.clients.erase(r.clients.begin());
    r.advance(54);
    r.roster(0b10100100,2);
    for(auto& c:r.clients) {
        const auto& b=c->battle;
        check(b.find(guard)->stance==Stance::Hold,"unsent order lost during replay");
        for(int p:{2,5,7}) {
            const int team=local(c->duel->seat,p);
            check(b.credits[team]==funds-spec(Structure::Power).cost,"replayed purchase charged incorrectly");
            check(std::count_if(b.buildings.begin(),b.buildings.end(),[&](const auto& site){
                return site.team==team && site.type==Structure::Power;
            })==1,"lost or duplicated replayed building");
        }
    }
}

void fewerPlayers() {
    Room r(0b00010111);
    auto& d=*r.host().duel;
    r.add();
    r.pump([&]{return d.joined==3;},"wait for teammate");
    auto& other=r.add();
    r.pump([&]{return other.duel->seat==2;},"wait for opponent");
    r.player(1).key(VK_ESCAPE,false,false);
    r.clients.erase(r.clients.begin()+1);
    r.pump([&]{return d.joined==5;},"vacant early seat");
    check(d.canStartNow(),"two opponents cannot start early");
    r.host().activate(StartNow);
    r.advance(36);
    check(d.humans==3 && other.duel->seat==1,"did not move connected guest");
    constexpr int kept[]{0,2,3,5,6,7};
    for(const auto& client:r.clients) {
        auto& b=client->battle;
        check(b.settings.players==6,"empty seats were filled");
        for(int p=0;p<6;++p) {
            const int q=local(client->duel->seat,p);
            check(b.autoplay[q]==(p>=2) && b.settings.colors[q]==r.rules.colors[kept[p]] &&
                  b.settings.tactic[q]==r.rules.tactic[kept[p]] &&
                  b.settings.startIndex(q)==r.rules.startIndex(kept[p]),"early start changed existing players");
        }
    }
}

void mixed() {
    Room r(0b10100101);
    auto& listener=*r.host().duel;
    check(!listener.canFill(),"host alone can replace all players");
    auto& temporary=r.add();
    r.pump([&]{return listener.joinedCount()==2 && temporary.duel->seat>0;},"waiting for first guest");
    const int vacant=temporary.duel->seat;
    check(vacant==2,"first guest takes the first open human seat");
    temporary.key(VK_ESCAPE,false,false);
    check(!temporary.networked && temporary.panel==Panel::Network,"cancel waiting guest");
    r.clients.pop_back();
    r.pump([&]{return listener.joinedCount()==1;},"unreleased seat");
    auto& replacement=r.add();
    r.pump([&]{return listener.joinedCount()==2 && replacement.duel->seat>0;},"replacement join");
    check(replacement.duel->seat==vacant,"cancelled seat not reused");
    auto& other=r.add();
    r.pump([&]{return listener.joinedCount()==3 && other.duel->seat>0;},"third player");
    check(listener.canFill() && !(listener.joined&~0b10100101) && !listener.ready,"wrong open seats");
    const int claimed=listener.joined;
    r.host().activate(StartWithAI);
    r.advance(0);
    r.roster(claimed);
    r.advance(42);
    r.roster(claimed);
}
} // namespace

int main() try {
    sharedPause();
    pauseDeparture();
    offlineChoice();
    wallChain();
    predictedOrders();
    everyone();
    migratedBattle();
    minorityCannotElect();
    simultaneousLoss();
    missedDepartureOfFirstCandidate(false);
    missedDepartureOfFirstCandidate(true);
    mixedAddresses();
    asymmetricDisconnect();
    earlyResumeAfterInput();
    missedTakeover();
    missedBroadcast(2);
    missedBroadcast(7);
    fewerPlayers();
    mixed();
    std::puts("Eight-player orders, repeated host migration, missed broadcasts, recovery and mixed slots passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Network 8: %s\n",e.what());
    return 1;
}
