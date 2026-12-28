#include "battle.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
bool Skirmish::valid() const {
    if (players<2 || players>maxPlayers) return false;
    bool hostile=false;
    std::array<bool,maxPlayers> used{};
    for (int i=0;i<players;++i) {
        if (alliance[i]<0 || alliance[i]>=maxPlayers || colors[i]<0 ||
            colors[i]>=maxPlayers || used[colors[i]] ||
            difficulty[i]<Difficulty::Easy || difficulty[i]>=Difficulty::Count ||
            tactic[i]<Tactic::Balanced || tactic[i]>=Tactic::Count) return false;
        used[colors[i]]=true;
        hostile|=alliance[i]!=alliance[0];
    }
    return hostile;
}

Skirmish preset(int players,int teamSize) {
    Skirmish s;
    s.players=players;
    if (teamSize>0)
        for (int i=0;i<maxPlayers;++i) s.alliance[i]=i/teamSize;
    return s;
}

namespace {
bool matches(const Job& job,Role role,Design design,std::string_view name) {
    if(job.role!=role || job.planName!=name) return false;
    // Stock cards use the role's preset. Custom orders always identify a kit.
    return (name.empty() && role!=Role::Custom) || job.design==design;
}
}
int Battle::pending(Role role,Design d,std::string_view name) const {
    int jobs=0;
    for(const auto& site:buildings) if(!site.team)
        for(const auto& job:site.queue) jobs+=matches(job,role,d,name);
    return jobs;
}
bool Battle::cancelOrder(Role role,Design d,std::string_view name) {
    if(winner>=0) return false;
    Building* producer=nullptr;
    int newest=-1;
    std::size_t index{};
    // Independent producers can each own a copy of the same order. Prefer
    // the most recently paid copy rather than resetting an older job.
    for(auto& site:buildings) if(!site.team) {
        for(std::size_t i=site.queue.size();i>0;--i) {
            const auto& job=site.queue[i-1];
            if(job.sequence<=newest) break;
            if(!matches(job,role,d,name)) continue;
            newest=job.sequence;
            producer=&site;
            index=i-1;
            break;
        }
    }
    if(!producer) return false;
    auto& jobs=producer->queue;
    credits[0]+=orderType(jobs[index].role,jobs[index].design).cost;
    jobs.erase(jobs.begin()+index);
    refresh();
    return true;
}

void Battle::updateDepots() {
    const auto& lots=titan::coverFor(arena);
    for(int i=0;i<citySiteCount;++i) {
        auto& yard=city[i];
        if(!yard.depot) continue;
        yard.contested=false;
        yard.worker=-1;
        if(yard.hp<=0) {
            yard.owner=yard.capturing=-1;
            yard.progress=0;
            continue;
        }
        // The defeat of an owner frees the post without undoing the work of
        // another player who is already taking it.
        if(yard.owner>=0 && defeated[yard.owner]) yard.owner=-1;
        const Vec3 center=lots[i].center;
        int claimant=-1;
        Unit* patient=nullptr;
        for(auto& u:units) {
            if(mobility(u)==Mobility::Air || mobility(u)==Mobility::Water) continue;
            const auto d=u.pos-center;
            const float distance=d.x*d.x+d.z*d.z;
            if(distance<=depotRadius*depotRadius) {
                if(claimant>=0 && !allied(claimant,u.team)) {yard.contested=true; break;}
                if(claimant<0 || yard.capturing==u.team) claimant=u.team;
            }
            if(distance>depotServiceRadius*depotServiceRadius || !allied(u.team,yard.owner) ||
               unitSize(u)<=2 || u.hp>=u.maxHp || lengthSq(u.velocity)>1) continue;
            if(!patient || u.hp*patient->maxHp<patient->hp*u.maxHp) patient=&u;
        }
        if(yard.contested) continue;
        const bool enemy=claimant>=0 && !allied(claimant,yard.owner);
        if(enemy && (yard.capturing<0 || allied(claimant,yard.capturing))) {
            yard.capturing=claimant;
            yard.progress+=1.f/(5*tickRate);
            if(yard.progress>=.99999f) {
                yard.owner=claimant;
                yard.capturing=-1;
                yard.progress=0;
            }
        } else {
            yard.progress=std::max(0.f,yard.progress-1.f/(3*tickRate));
            if(yard.progress==0) yard.capturing=-1;
        }
        // One service bay per post. An attacker in the ring interrupts work
        // immediately, even before ownership changes hands.
        if(!enemy && patient) {
            yard.worker=patient->id;
            patient->hp=std::min(patient->maxHp,patient->hp+70.f/tickRate);
        }
    }
}

bool Battle::toggleRepair(int id) {
    const auto* site=building(id);
    if(winner>=0 || !site || site->team!=0 || site->progress<1 ||
       (!site->repairing && site->hp>=site->maxHp)) return false;
    auto& b=buildings[site-buildings.data()];
    b.repairing=!b.repairing;
    return true;
}

bool Battle::togglePower(int id) {
    const auto* site=building(id);
    if(winner>=0 || !site || site->team!=0 || site->progress<1 || spec(site->type).power>=0)
        return false;
    auto& b=buildings[site-buildings.data()];
    b.disabled=!b.disabled;
    b.target=-1;
    b.nextScan=ticks;
    refresh();
    updateSight();
    return true;
}

int Battle::saleValue(int id) const {
    const auto* site=building(id);
    if(winner>=0 || !site || site->team!=0 || site->progress<1) return 0;
    if (site->type==Structure::HQ &&
        std::none_of(buildings.begin(),buildings.end(),[&](const Building& other){
            return other.id!=id && !other.team && other.type==Structure::HQ &&
                   other.progress==1 && other.hp>0;
        })) return 0;
    int amount=std::max(1,int(spec(site->type).cost*.5f*site->hp/site->maxHp));
    for (const auto& job:site->queue) {
        amount+=orderType(job.role,job.design).cost;
    }
    return amount;
}

bool Battle::sell(int id) {
    const int amount=saleValue(id);
    if (!amount) return false;
    credits[0]+=amount;
    const bool pad=building(id)->type==Structure::Repair;
    std::erase_if(buildings,[&](const Building& site){return site.id==id;});
    updateHeadquarters();
    buildGraph();
    // The foundation must already be gone when we lower a vehicle, even
    // when the simulation is stopped in staging.
    if(pad) for(auto& u:units) {
        if(u.repairPad==id && u.role!=Role::Carrier) {
            cancelRepair(u);
            u.rescueDeclinedAt=0;
        }
        if(u.refitPad==id) {
            u.path.clear();
            cancelRefit(u);
        }
    }
    refresh();
    updateSight();
    return true;
}

void Battle::updateHeadquarters() {
    std::array<bool,maxPlayers> alive{};
    for (const auto& b:buildings) if (b.type==Structure::HQ && b.progress==1) {
        if (!alive[b.team]) bases[b.team]=b.pos;
        alive[b.team]=true;
    }

    int survivor=-1;
    bool opposed=false;
    for (int p=0;p<settings.players;++p) if (alive[p]) {
        if (survivor<0) survivor=p;
        else if (!allied(p,survivor)) opposed=true;
    }
    // A simultaneous loss of all HQs is decided by the total surviving
    // strength of each alliance. A tie favors the lowest active slot.
    if (survivor<0) {
        std::array<int,maxPlayers> strength{};
        for (const Unit& u:units) ++strength[settings.alliance[u.team]];
        for (int p=0;p<settings.players;++p) if (!defeated[p] &&
            (survivor<0 || strength[settings.alliance[p]]>strength[settings.alliance[survivor]]))
            survivor=p;
    }
    if (!opposed) winner=survivor;

    for (int p=0;p<settings.players;++p) if (!alive[p] && !defeated[p]) {
        defeated[p]=true;
        autoplay[p]=false;
        // An ally still in the ring can finish an interrupted takeover.
        // Losing the former owner alone does not reset a rival's progress.
        auto relinquish=[&](auto& post,Vec3 center,float radius) {
            if(post.owner==p) post.owner=-1;
            if(post.capturing!=p) return;
            post.capturing=-1;
            for(const auto& u:units) {
                if(u.hp<=0 || !alive[u.team] || !allied(p,u.team) ||
                   mobility(u)==Mobility::Air || mobility(u)==Mobility::Water) continue;
                auto delta=u.pos-center;
                delta.y=0;
                if(lengthSq(delta)<=radius*radius) {post.capturing=u.team;return;}
            }
            post.progress=0;
        };
        for(auto& rig:relays) relinquish(rig,rig.pos,relayRadius);
        const auto& lots=titan::coverFor(arena);
        for(int i=0;i<citySiteCount;++i)
            if(city[i].depot) relinquish(city[i],lots[i].center,depotRadius);
        // Leave the final battlefield visible while the victory camera runs.
        if (winner>=0) continue;
        for(const auto& u:units) if(u.team==p) wreck(u);
        for(const auto& b:buildings) if(b.team==p) wreck(b);
        std::erase_if(units,[&](const Unit& u){return u.team==p;});
        std::erase_if(buildings,[&](const Building& b){return b.team==p;});
    }
}
} // namespace tc
