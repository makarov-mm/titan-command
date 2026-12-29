#include "client.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {
using namespace tc;
using Clock=std::chrono::steady_clock;

void check(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}

void build(Client& c,Structure type,Vec3 offset) {
    const auto center=c.battle.bases[0]+offset;
    for(int r=0;r<=8;++r) for(int x=-r;x<=r;++x) for(int z=-r;z<=r;++z) {
        if(std::max(std::abs(x),std::abs(z))!=r) continue;
        auto p=snapBuild(type,center+Vec3{10.f*x,0,10.f*z});
        if(!c.battle.canBuild(type,p) && c.orders().build(type,p)) return;
    }
    throw std::runtime_error(spec(type).name);
}

std::vector<int> army(const Battle& b) {
    std::vector<int> ids;
    for(const auto& u:b.units) if(!u.team && u.range>0) ids.push_back(u.id);
    return ids;
}

int ore(const Battle& b) {
    int total=0;
    for(const auto& deposit:b.fields) total+=deposit.amount;
    return total;
}

void play() {
    auto host=std::make_unique<Client>(),guest=std::make_unique<Client>();
    for(auto c:{host.get(),guest.get()}) {
        c->muted=true;
        c->audio.mute(true);
        c->duel=std::make_unique<Duel>();
    }
    auto config=preset(2);
    config.victory=VictoryRule::Headquarters;
    config.doctrine[0]=Doctrine::Caravan;
    config.doctrine[1]=Doctrine::Union;
    host->reset(Arena::Pier,false,config);
    guest->reset(Arena::Pier,false);
    check(host->duel->begin(*host,"",0),"start local host");
    check(guest->duel->begin(*guest,"127.0.0.1",host->duel->port()),"join local host");
    auto& a=host->battle;
    auto& b=guest->battle;
    auto until=Clock::now()+std::chrono::seconds(30);
    auto advance=[&](int limit) {
        auto due=[&](Client& c) {
            if(c.battle.winner>=0) return false;
            if(!c.networked) {
                std::fprintf(stderr,"Disconnected at %d: %s\n",c.battle.ticks,c.notice.c_str());
                throw std::runtime_error("unexpected disconnect");
            }
            return !c.duel->ready || c.battle.ticks<limit;
        };
        // Drive two independent frame cadences and let the sockets resolve
        // turn boundaries. Neither peer can advance the other's simulation.
        while(due(*host) || due(*guest)) {
            check(Clock::now()<until,"timed out waiting for a turn");
            const auto previous=a.ticks+b.ticks;
            for(int i=0;i<5 && due(*host);++i) host->tick();
            for(int i=0;i<3 && due(*guest);++i) guest->tick();
            if(previous==a.ticks+b.ticks) std::this_thread::yield();
        }
        const auto& left=host->duel->committed(a);
        const auto& right=guest->duel->committed(b);
        check(left.ticks==right.ticks,"disagreed on final tick");
        check(left.fields.size()==right.fields.size(),"field count diverged");
        for(std::size_t i=0;i<left.fields.size();++i)
            check(left.fields[i].amount==right.fields[i].amount,"ore depletion diverged");
        for(int i:{0,1}) {
            const auto& ours=left.stats[i];
            const auto& theirs=right.stats[1-i];
            check(left.credits[i]==right.credits[1-i] && ours.income==theirs.income && ours.kills==theirs.kills &&
                  ours.lost==theirs.lost && ours.built==theirs.built,"economy or scoreboard diverged");
        }
        check(left.units.size()==right.units.size() && left.buildings.size()==right.buildings.size(),"entity counts diverged");
        for(const auto& u:left.units) {
            const auto* v=right.find(u.id);
            check(v && u.team==1-v->team && u.hp==v->hp && u.pos.x==v->pos.x && u.pos.z==v->pos.z &&
                  u.cargo==v->cargo && u.stars==v->stars,"unit state diverged");
        }
        for(const auto& site:left.buildings) {
            const auto* other=right.building(site.id);
            check(other && site.team==1-other->team && site.hp==other->hp && site.progress==other->progress &&
                  site.repairing==other->repairing && site.queue.size()==other->queue.size(),
                  "building state diverged");
        }
    };
    advance(0);
    int hq=-1;
    for(const auto& site:a.buildings) if(!site.team && site.type==Structure::HQ) hq=site.id;
    check(hq>=0 && b.settings.victory==VictoryRule::Headquarters,"enemy headquarters");
    const auto startingOre=ore(a);
    // Stagger the build orders across turn boundaries. No game state is
    // injected after the handshake. Each side pays for its own orders.
    build(*host,Structure::Refinery,{-40,0,0});
    advance(5);
    build(*guest,Structure::Factory,{40,0,0});
    advance(16);
    build(*guest,Structure::Refinery,{-40,0,0});
    advance(33);
    build(*host,Structure::Power,{15,0,-25});
    advance(52);
    build(*guest,Structure::Power,{15,0,25});
    advance(900);
    check(a.stats[0].built==2 && b.stats[0].built==3 && !a.lowPower() && !b.lowPower(),"power and factories");
    for(int i=0;i<2;++i) check(guest->orders().produce(Role::Tank),"queue tanks");
    advance(2000);
    check(ore(a)<startingOre && a.stats[0].income>0 && b.stats[0].income>0,
          "both starting harvesters should have delivered ore");
    check(army(b).size()==7,"guest tank reinforcements");
    check(!guest->orders().move(army(b),b.bases[1],true),"advance on enemy base");
    // The first wave rushes the HQ. The defender repairs it while the
    // guest spends fresh income on armor for a second, slower attack.
    bool targeted=false,orderedRepair=false,sawRepair=false;
    for(int tick=2100;tick<=18000 && a.winner<0;tick+=100) {
        advance(tick);
        if(a.winner>=0) break;
        if(tick==3000 || tick==4600 || tick==6300) {
            for(int i=0;i<3;++i) check(guest->orders().produce(Role::Tank),"train second wave");
        }
        if(tick==8000) {
            check(!guest->orders().move(army(b),b.bases[1],true),"second advance");
            targeted=false;
        }
        if(const auto* site=b.building(hq)) {
            if(!targeted && b.canSee(0,site->pos) && (tick<8000 || army(a).size()<=2)) {
                targeted=guest->orders().attack(army(b),hq);
            }
            sawRepair|=site->repairing;
            if(site->hp<site->maxHp && !orderedRepair) {
                check(host->orders().toggleRepair(hq),"repair the damaged headquarters");
                orderedRepair=true;
            }
        }
    }
    check(a.stats[0].kills>0 && a.stats[1].kills>0 && a.stats[0].lost>0 && a.stats[1].lost>0,
          "both armies must inflict casualties");
    check(targeted && sawRepair && !a.building(hq) && !b.building(hq),"headquarters destruction");
    check(a.defeated[0] && b.defeated[1] && !a.defeated[1] && !b.defeated[0],"defeated seat");
    check(a.winner==1 && b.winner==0 && !host->networked && !guest->networked,"guest wins");
    check(host->panel==Panel::Result && guest->panel==Panel::Result,"victory and defeat screens");
    std::printf("Guest victory in %d ticks. Casualties %d/%d. Income %d/%d.\n",
                a.ticks,a.stats[0].lost,a.stats[1].lost,a.stats[0].income,a.stats[1].income);
}
}

int main() try {
    play();
    std::puts("Two-peer battle passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Duel battle failed: %s\n",e.what());
    return 1;
}
