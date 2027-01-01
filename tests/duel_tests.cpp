#include "launch.hpp"
#ifdef _WIN32
#include "benchmark.hpp"
#endif
#include <bit>
#include "keys.hpp"
#include "duel_protocol.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {
using namespace tc;
void require(bool ok,const char* why) {
    if(!ok) {std::fprintf(stderr,"Duel: %s\n",why);std::exit(1);}
}
Options parse(std::initializer_list<const wchar_t*> args) {
    return parseOptions(int(args.size()),args.begin());
}
void invalid(std::initializer_list<const wchar_t*> args) {
    try {parse(args);} catch(const std::exception&) {return;}
    require(false,"invalid launch accepted");
}
#ifdef _WIN32
void checkBenchmark() {
    const auto hidden=parse({L"game",L"--benchmark",L"5000"});
    require(hidden.benchmark==3600 && hidden.smoke==3605 && !hidden.benchmarkDisplay &&
            !hidden.benchmarkBattle && !hidden.benchmarkAudio,"default benchmark changed");
    const auto b=parse({L"game",L"--display-stats",L"--benchmark",L"9000",L"--battle-benchmark",
                        L"--weather",L"rain",L"--benchmark-audio"});
    require(b.benchmark==9000 && b.smoke==9005 && b.benchmarkDisplay && b.benchmarkAudio && b.demo &&
            !b.menu && b.match.players==8 && b.match.alliance[3]!=b.match.alliance[4] &&
            b.match.weatherMode==WeatherMode::Rain && b.match.tactic[7]==Tactic::Rush,"battle benchmark roster");
    invalid({L"game",L"--display-stats"});
    invalid({L"game",L"--benchmark",L"60",L"--battle-benchmark",L"--arena",L"cut"});
    invalid({L"game",L"--battle-benchmark",L"--benchmark",L"60",L"--menu"});
    invalid({L"game",L"--benchmark",L"60",L"--benchmark-audio",L"--host",L"1234"});

    DisplayCadence d;
    BenchmarkSample s;
    s.dxgi=s.valid=true;
    const auto poll=[&](unsigned image,unsigned refresh,unsigned sync) {
        s.image=image;
        s.refresh=refresh;
        s.sync=sync;
        s.qpc=sync*10;
        d.poll(s,1000);
    };
    poll(1,10,10);
    poll(1,10,11);
    poll(2,11,12); // Sync clock belongs to the next refresh.
    poll(3,13,13);
    require(d.observed==3 && d.intervals.count==2 && d.intervals.sum==30 &&
            d.intervals.percentile(95)==20 && d.missedRefresh==1,"DXGI duplicate poll and QPC alignment");
    poll(5,15,15); // Image 4 may have been displayed between polls.
    require(d.unobserved==1 && d.intervals.count==2 && d.missedRefresh==1,"missing ID counted as a dropped frame");
    s.valid=false;
    poll(6,16,16);
    s.valid=true;
    poll(7,17,17);
    poll(8,19,18);
    require(d.intervals.count==2,"premature interval across disjoint timing or missing timestamp");
    poll(8,19,19);
    require(d.intervals.count==3 && d.intervals.sum==50 && d.disjoint==1,"delayed display timestamp");
}
#endif
void rejectCustomMaps() {
    auto c=std::make_unique<Client>();
    c->audio.mute(true);
    c->reset(Arena::Pier,false);
    c->duel=std::make_unique<Duel>();
    c->charts.chosenFile="selected.tcmap";
    require(!c->duel->begin(*c,"",0,&c->setup) && !c->networked && !c->duel->port(),
            "host silently replaced the selected custom map");
    c->charts.chosenFile.clear();
    c->charts.activeFile="active.tcmap";
    require(!c->duel->begin(*c,"",0) && !c->networked && !c->duel->port(),
            "host advertised an active custom map");
    c->charts.activeFile.clear();
    auto authored=stockMap(Arena::Pier);
    authored.rich[0][0]=!authored.rich[0][0];
    c->reset(Arena::Pier,false,preset(2),&authored);
    require(!c->duel->begin(*c,"",0) && !c->networked && !c->duel->port(),
            "host advertised a fileless custom map from a checkpoint");
    require(!c->duel->begin(*c,"",0,&c->setup) && !c->networked && !c->duel->port(),
            "setup advertised a custom map with a stock title and no local file");
}
void checkSyncMath() {
    namespace m=titan::syncmath;
    for(int i=-512;i<=512;++i) {
        const float x=i*.137f;
        require(std::abs(m::sin(x)-std::sin(x))<2.e-7f && std::abs(m::cos(x)-std::cos(x))<2.e-7f,
                "lockstep angle reduction");
        require(std::abs(m::atan2(m::sin(x),m::cos(x))-std::atan2(m::sin(x),m::cos(x)))<3.e-7f,
                "lockstep heading quadrant");
        require(std::abs(m::falloff(-std::abs(x))-std::exp(-std::abs(x)))<1.e-7f,"terrain falloff");
    }
    require(std::bit_cast<unsigned>(m::sin(1.f))==0x3f576aa4 &&
            std::bit_cast<unsigned>(m::cos(1.f))==0x3f0a5140 &&
            std::bit_cast<unsigned>(m::atan2(-1.f,-1.f))==0xc016cbe4 &&
            std::bit_cast<unsigned>(m::falloff(-1.f))==0x3ebc5ab2,"lockstep math changed bits");
}

void checkFingerprint() {
    auto world=std::make_unique<Battle>();
    auto& b=*world;
    b.ticks=12; // Check the recurring turn hash, not the initial map handshake.
    auto& carrier=b.units.emplace_back();
    carrier.role=Role::Carrier;
    auto& vehicle=carrier.passengers.emplace_back();
    vehicle.role=Role::APC;
    auto& passenger=vehicle.passengers.emplace_back();
    passenger.role=Role::Rifleman;
    auto& defender=b.garrisons[cityTargetBase].emplace_back();
    defender.role=Role::Rocketeer;
    b.mines.emplace_back();
    b.city[1].bridge=true;
    auto change=[&](auto& field,auto value,const char* why) {
        const auto before=network_detail::signature(b);
        field=value;
        require(before!=network_detail::signature(b),why);
    };
    change(carrier.ready[0],13,"weapon cooldown missing from fingerprint");
    change(carrier.bombs,8,"ammunition missing from fingerprint");
    change(carrier.damageDealt,12.f,"veterancy missing from fingerprint");
    carrier.path.emplace_back();
    change(carrier.path.back().z,22.f,"movement path missing from fingerprint");
    auto& site=b.buildings.emplace_back();
    change(site.disabled,true,"disabled building missing from fingerprint");
    auto& order=site.queue.emplace_back();
    change(order.sequence,3,"production order missing from fingerprint");
    change(order.paid,115,"production payment missing from fingerprint");
    b.effects.push_back({Fx::Shell});
    change(b.effects.back().to.x,91.f,"shell impact missing from fingerprint");
    change(vehicle.hp,320.f,"suspended vehicle HP missing from fingerprint");
    change(passenger.hp,42.f,"nested passenger HP missing from fingerprint");
    change(defender.hp,75.f,"garrison HP missing from fingerprint");
    change(b.works[0].claimant,1,"forward factory claimant missing from fingerprint");
    change(b.works[1].heldTicks,11,"helipad capture duration missing from fingerprint");
    change(b.works[1].active,true,"helipad activation missing from fingerprint");
    change(b.mines.front().armedAt,15,"mine arming time missing from fingerprint");
    change(b.mines.front().pos.x,11.f,"mine location missing from fingerprint");
    change(b.city[1].progress,.5f,"bridge progress missing from fingerprint");
    change(b.city[1].open,true,"bridge opening missing from fingerprint");
}
void rejectIncompatibleGuest(Client& host) {
    const auto port=host.duel->port();
    Transport other;
    require(other.join("127.0.0.1",port),"incompatible guest connection");
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    bool sent=false;
    while(!other.failed()) {
        require(std::chrono::steady_clock::now()<deadline,"incompatible guest was not rejected");
        host.tick();
        other.poll();
        if(other.connected() && !sent) {
            const std::uint8_t request[]{network_detail::Join,std::uint8_t(Duel::protocolVersion+1)};
            require(other.send(request),"send incompatible join");
            sent=true;
        }
        std::this_thread::yield();
    }
    require(sent && host.networked && host.panel==Panel::Connection && host.duel->waiting() &&
            host.duel->joinedCount()==1 && host.duel->port()==port,"invalid join ended the lobby");
}
void cancelWaiting() {
    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.reset(Arena::Jungle,false);
    c.staging=false;
    for(int i=0;i<32;++i) c.tick();
    const auto oldTicks=c.battle.ticks;
    c.togglePanel(Panel::Maps);
    c.charts.choose(Arena::Pier);
    c.applyMapChoice();
    c.duel=std::make_unique<Duel>();
    require(c.duel->begin(c,"",0,&c.setup),"start listening from setup");
    c.tick();
    require(c.battle.ticks==oldTicks && c.panel==Panel::Connection,"live game advanced in lobby");
    const auto button=LayoutUI(c).px(LayoutUI(c).box(LeaveLink));
    c.pointer({button.x+10,button.y+10}); c.press(0,false);
    require(!c.networked && c.panel==Panel::Maps && c.battle.ticks==oldTicks &&
            c.battle.arena==Arena::Jungle && c.arenaChoice==Arena::Pier,"cancel replaced a local match");
    c.activate(NetworkSetup);
    c.duel=std::make_unique<Duel>();
    require(c.panel==Panel::Network && c.duel->begin(c,"",0,&c.setup),"start listening from network screen");
    c.key(VK_ESCAPE,false,false);
    require(!c.networked && c.panel==Panel::Network && c.battle.ticks==oldTicks,"return to network screen");
}
void interruptedStart() {
    auto host=std::make_unique<Client>(), guest=std::make_unique<Client>(), other=std::make_unique<Client>();
    for(auto c:{host.get(),guest.get(),other.get()}) {
        c->audio.mute(true);
        c->reset(Arena::Polar,false);
        c->togglePanel(Panel::Maps);
        c->duel=std::make_unique<Duel>();
    }
    host->activate(NetworkSetup);
    host->charts.choose(Arena::Pier);
    host->applyMapChoice();
    host->setup=preset(3);
    host->resetNetworkSlots(7);
    require(host->duel->begin(*host,"",0,&host->setup,7),"three-player host");
    for(auto c:{guest.get(),other.get()})
        require(c->duel->begin(*c,"127.0.0.1",host->duel->port(),&c->setup),"three-player guest");
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    auto wait=[](auto until) {
        require(std::chrono::steady_clock::now()<until,"interrupted start timed out");
        std::this_thread::yield();
    };
    // Tick the host last so neither guest can respond in the Offer tick.
    while(host->duel->waiting()) {
        guest->tick();other->tick();host->tick();
        wait(deadline);
    }
    while(guest->duel->waiting()) {guest->tick();wait(deadline);}
    require(host->networked && guest->networked && !host->duel->ready && !guest->duel->ready &&
            other->duel->waiting(),"missed the pre-start acknowledgement window");
    other->duel->wire.close(); // Drop this guest before Ack.
    while(host->networked || guest->networked) {
        if(host->networked) host->tick();
        if(guest->networked) guest->tick();
        wait(deadline);
    }
    require(host->panel==Panel::Network && host->networkRoster().humans==7,"host lost its lobby draft");
    require(guest->panel==Panel::Maps && guest->arenaChoice==Arena::Polar && guest->setup.players==2,
            "guest lost local map setup");
    host->key(VK_ESCAPE,false,false);
    for(auto c:{host.get(),guest.get()}) {
        c->key(VK_ESCAPE,false,false);
        require(c->panel==Panel::Main && !c->canContinue,"Back entered an unconfirmed match");
    }
}
void play(bool deliberateLeave) {
    auto a=std::make_unique<Client>(), b=std::make_unique<Client>();
    for(auto c:{a.get(),b.get()}) {
        c->audio.mute(true);
        c->duel=std::make_unique<Duel>();
    }
    Skirmish config=preset(2);
    config.night=true;
    config.weatherMode=WeatherMode::Snow;
    config.doctrine[0]=Doctrine::Caravan;
    config.doctrine[1]=Doctrine::Union;
    std::swap(config.colors[1],config.colors[5]);
    a->reset(Arena::Pier,false,config);
    b->reset(Arena::Polar,false);
    b->togglePanel(Panel::Maps);
    auto address=LayoutUI(*b).px(LayoutUI(*b).box(PeerAddress));
    b->pointer({address.x+5,address.y+5});
    b->press(0,false);
    for(char ch:std::string("127.0.0.1")) b->key(ch=='.'?VK_OEM_PERIOD:ch,false,false);
    require(b->duelAddress=="127.0.0.1" && b->arenaChoice==Arena::Polar,"direct duel control");
    require(a->duel->begin(*a,"",0,&a->setup),"host");
    if(deliberateLeave) rejectIncompatibleGuest(*a);
    require(b->duel->begin(*b,b->duelAddress,a->duel->port(),&b->setup),"join");
    auto& host=a->battle;
    auto& guest=b->battle;
    auto advance=[&](int limit){
        const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);
        while(!a->duel->ready || !b->duel->ready || guest.ticks<limit || host.ticks<limit) {
            if(std::chrono::steady_clock::now()>=until) {
                std::fprintf(stderr,"Timeout at %d/%d of %d, ready %d/%d\n",host.ticks,guest.ticks,limit,a->duel->ready,b->duel->ready);
                require(false,"timed out waiting for turn");
            }
            if(!a->duel->ready || host.ticks<limit) a->tick();
            if(!b->duel->ready || guest.ticks<limit) b->tick();
            if(!a->networked || !b->networked) {
                std::fprintf(stderr,"At ticks %d/%d\n",host.ticks,guest.ticks);
                require(false,"unexpected disconnect");
            }
            std::this_thread::yield();
        }
    };
    advance(0);
    require(guest.arena==Arena::Pier && guest.night && guest.settings.weatherMode==WeatherMode::Snow &&
            guest.settings.wildlifeSeed!=0 && guest.settings.wildlifeSeed==host.settings.wildlifeSeed &&
            guest.weather.snowfall>0 && guest.settings.doctrine[0]==Doctrine::Union &&
            host.settings.doctrine[0]==Doctrine::Caravan && !guest.autoplay[1] && !host.autoplay[1],"negotiation");
    require(guest.settings.colors[0]==5 && host.settings.colors[1]==5,"colors");
    b->profile.plans.push_back({"Field 7",{}});
    b->activate(Edit);
    require(b->panel==Panel::None && b->networked,"a live blueprint opened the workshop");
    b->key(VK_ESCAPE,false,false);
    require(b->panel==Panel::Pause && b->playing() && b->duel->pauseRequested(),
            "pause request should leave the network pump active");
    require(!a->speedAvailable() && !b->speedAvailable(),"network speed control visible");
    a->activate(FastForward);
    require(a->gameSpeed==1,"network fast forward allowed");
    b->activate(Resume);
    require(a->selected.size()==2 && b->selected.size()==2,"tank selection");
    int first=a->selected.front(),second=b->selected.front();
    require(first!=second && host.find(first)->team==0 && guest.find(second)->team==0 &&
            host.find(second)->team==1 && guest.find(first)->team==1,"seat mapping");
    require(host.find(first)->maxHp==1125 && guest.find(second)->maxHp==1400 &&
            host.find(first)->speed>guest.find(second)->speed,"doctrine vehicles");
    require(a->orders().setStance({first},Stance::Hold),"host command");
    require(b->orders().setStance({second},Stance::Hold),"guest command");
    const auto p=host.bases[0]+Vec3{40.f*titan::coasts[int(host.arena)].side,0,0};
    require(a->orders().build(Structure::Factory,p),"factory");
    advance(1);
    require(a->duel->committed(host).buildings.size()==2 && guest.buildings.size()==2,"speculative orders leaked");
    require(host.buildings.size()==3,"local construction preview disappeared");
    advance(13);
    require(host.buildings.size()==3 && guest.buildings.size()==3 && guest.buildings.back().team==1 &&
            host.credits[0]==guest.credits[1],"factory not replicated");
    for(int id:{first,second}) require(host.find(id)->stance==Stance::Hold && guest.find(id)->stance==Stance::Hold,"stance");
    b->orders().move({second},guest.bases[0]+Vec3{0,0,-38});
    a->orders().move({first},host.bases[0]+Vec3{0,0,38});
    advance(900);
    for(const auto& u:host.units) {
        auto* v=guest.find(u.id);
        require(v && v->team==1-u.team && v->pos.x==u.pos.x && v->pos.z==u.pos.z && v->hp==u.hp,"position divergence");
    }
    require(host.lowPower(),"an isolated factory needs more power");
    bool plant=false;
    for(int z=-4;z<=4 && !plant;++z) for(int x=-4;x<=4 && !plant;++x) {
        const auto plot=snapBuild(Structure::Power,host.bases[0]+Vec3{x*10.f,0,z*10.f});
        if(!host.canBuild(Structure::Power,plot)) plant=a->orders().build(Structure::Power,plot);
    }
    require(plant,"place power plant");
    advance(1440);
    require(!host.lowPower() && !guest.lowPower(1),"grid did not come online");
    require(a->orders().produce(Role::Tank),"production");
    advance(2100);
    require(host.units.size()>10 && host.units.size()==guest.units.size(),"production outcome");
    require(host.credits[0]==guest.credits[1] && host.power[0]==guest.power[1],"production replicated");
    // Drop the link after the host has emitted a turn containing a purchase.
    // The guest may already have the frame, or it may need it resent.
    const int funds=host.credits[0];
    const auto count=host.units.size();
    require(a->orders().produce(Role::Tank),"purchase around disconnect");
    a->tick();
    a->duel->wire.close();
    for(int i=0;i<6 && !a->duel->recovering();++i) a->tick();
    require(a->duel->recovering() && a->panel==Panel::Connection,"missing recovery state");
    advance(2700);
    require(host.credits[0]==funds-spec(Role::Tank).cost && host.credits[0]==guest.credits[1] &&
            host.units.size()==count+1 && guest.units.size()==count+1,"recovery charged twice or lost an order");

    // Reverse the lead and close the opposite endpoint. This time a locally
    // predicted order has not yet been committed.
    require(b->orders().setStance({second},Stance::Defensive),"guest prediction");
    b->duel->wire.close();
    b->tick();
    require(b->duel->recovering() && guest.find(second)->stance==Stance::Hold,"uncommitted prediction");
    advance(2760);
    require(guest.find(second)->stance==Stance::Defensive && host.find(second)->stance==Stance::Defensive,
            "guest command lost during recovery");
    if(deliberateLeave) {
        const auto balance=guest.credits;
        const int paused=guest.ticks;
        require(b->orders().setStance({second},Stance::Hold),"last guest order");
        a->key(VK_ESCAPE,false,false);
        a->activate(ReturnHome);
        for(int i=0;i<100 && b->networked;++i) b->tick();
        require(!b->networked && b->duel->peerLeft && b->panel==Panel::None,
                "explicit departure triggered connection retries");
        require(guest.find(second)->stance==Stance::Hold,"offline handover lost latest order");
        require(b->playing() && b->battle.autoplay[1] && !b->battle.autoplay[0] &&
                guest.credits==balance && guest.ticks==paused,"AI takeover reset match");
        b->tick();
        require(guest.ticks==paused+1,"offline battle did not resume");
        return;
    }
    guest.credits[0]++;
    for(int i=0;i<60 && a->networked && b->networked;++i) {a->tick();b->tick();}
    require(!a->networked || !b->networked,"divergence undetected");
}
}
int main() {
#ifdef _WIN32
    checkBenchmark();
#endif
    auto opts=parse({L"game",L"--host",L"4040",L"--night",L"--arena",L"pier"});
    require(opts.port==4040 && opts.peer.empty() && opts.match.night && !opts.menu,"host CLI");
    require(parse({L"game",L"--join",L"127.0.0.1",L"3000"}).peer=="127.0.0.1","guest CLI");
    const auto wet=parse({L"game",L"--arena",L"flooded",L"--weather",L"rain",L"--players",L"3"});
    require(wet.arena==Arena::Flooded && wet.match.weatherMode==WeatherMode::Rain,"forecast CLI");
    invalid({L"game",L"--weather",L"foggy"});
    for(int code=0;code<titan::arenaCount+2;++code) {
        Arena arena{};
        int compact=0;
        require(network_detail::readMap(code,2,arena,compact) &&
                network_detail::mapCode(arena,compact)==code,"stable LAN map ID");
    }
    const auto probe=parse({L"game",L"--smoke-migration",L"0"});
    require(probe.duelProbe==0 && probe.migrationProbe && probe.windowed && probe.smoke &&
            probe.match.players==3,"migration probe launch");
    invalid({L"game",L"--smoke-duel",L"65536"});
    invalid({L"game",L"--smoke-duel",L"0",L"--smoke-coop",L"0"});
    invalid({L"game",L"--smoke-coop",L"1",L"--host",L"4040"});
    invalid({L"game",L"--host",L"0"});
    invalid({L"game",L"--host",L"70000"});
    invalid({L"game",L"--host",L"1",L"--demo"});
    require(parse({L"game",L"--teams",L"1122",L"--host",L"34127"}).match.players==4,"co-op host CLI");
    invalid({L"game",L"--players",L"3",L"--join",L"127.0.0.1",L"1"});
    invalid({L"game",L"--join",L"",L"443"});
    invalid({L"game",L"--host",L"1",L"--mission",L"2"});
    require(parse({L"game",L"--host",L"34127",L"--humans",L"8"}).match.players==8,"eight human host");
    require(parse({L"game",L"--lobby",L"--teams",L"11112222",L"--humans",L"5"}).humanPlayers==5,"mixed host");
    invalid({L"game",L"--host",L"34127",L"--humans",L"9"});
    invalid({L"game",L"--host",L"34127",L"--players",L"2",L"--humans",L"3"});
    invalid({L"game",L"--join",L"127.0.0.1",L"34127",L"--humans",L"3"});
    rejectCustomMaps();
    checkSyncMath();
    checkFingerprint();
    cancelWaiting();
    interruptedStart();
    play(true);
    play(false);
}
