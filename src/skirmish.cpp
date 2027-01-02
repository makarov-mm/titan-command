#include "battle.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
bool Skirmish::valid() const {
    if (unsigned(weatherMode)>=unsigned(WeatherMode::Count)) return false;
    if (players<2 || players>maxPlayers || mission<0 || mission>trainingMission) return false;
    if (mission==trainingMission && (compact!=2 || players!=2)) return false;
    if (compact && ((compact!=2 && compact!=4) || players>compact || (mission && mission!=trainingMission))) return false;
    if (victory!=VictoryRule::AllBases && (!mission || victory!=VictoryRule::Headquarters)) return false;
    std::array<bool,maxPlayers> occupied{};
    for (int i=0;i<maxPlayers;++i) {
        const int pad=positions[i];
        if (pad<0 || pad>=maxPlayers || occupied[pad]) return false;
        if (compact && (i>=compact ? pad!=i : pad>=compact)) return false;
        occupied[pad]=true;
    }
    bool hostile=false;
    std::array<bool,maxPlayers> used{};
    for (int i=0;i<players;++i) {
        if (alliance[i]<0 || alliance[i]>=maxPlayers || colors[i]<0 ||
            colors[i]>=maxPlayers || used[colors[i]] ||
            difficulty[i]<Difficulty::Easy || difficulty[i]>=Difficulty::Count ||
            doctrine[i]<Doctrine::Standard || doctrine[i]>Doctrine::Caravan ||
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
int Battle::pending(Role role,Design d,std::string_view name,float* furthest) const {
    int jobs=0;
    float progress=0;
    for(const auto& site:buildings) if(!site.team) {
        for(const auto& job:site.queue) if(matches(job,role,d,name)) {
            ++jobs;
            progress=std::max(progress,job.progress);
        }
    }
    if(furthest) *furthest=progress;
    return jobs;
}
bool Battle::cancelOrder(Role role,Design d,std::string_view name) {
    if(winner>=0) return false;
    Building* producer=nullptr;
    int newest=-1;
    std::size_t index{};
    // A transferred job can predate the job ahead of it. Check payment
    // sequence across all copies, independent of their current line or slot.
    for(auto& site:buildings) if(!site.team) {
        for(std::size_t i=0;i<site.queue.size();++i) {
            const auto& job=site.queue[i];
            if(job.sequence<=newest || !matches(job,role,d,name)) continue;
            newest=job.sequence;
            producer=&site;
            index=i;
        }
    }
    if(!producer) return false;
    auto& jobs=producer->queue;
    spend(0,-jobs[index].paid);
    jobs.erase(jobs.begin()+index);
    refresh();
    return true;
}

namespace {
// Resume work already paid for and started before drawing from the backlog.
bool earlierJob(const Job& a,const Job& b) {
    if((a.progress>0)!=(b.progress>0)) return a.progress>0;
    return a.sequence<b.sequence;
}
}

const Building* Battle::alternateLine(const Building& site) const {
    if(site.queue.empty()) return nullptr;
    for(const auto& other:buildings)
        if(other.id!=site.id && other.type==site.type && other.team==site.team &&
           other.hp>0 && other.progress==1) return &other;
    return nullptr;
}

void Battle::retireLine(Building& site) {
    // Park work on a surviving line before erasing the building or changing
    // its owner. The next refresh distributes it across enabled peers.
    if(auto* other=alternateLine(site)) {
        auto& jobs=buildings[other-buildings.data()].queue;
        const int keep=!jobs.empty() && jobs.front().progress>0;
        for(auto& job:site.queue) jobs.push_back(std::move(job));
        std::sort(jobs.begin()+keep,jobs.end(),earlierJob);
    }
    site.queue.clear();
}

void Battle::balanceLines() {
    // Refresh only runs when an order or building changes. Skip families
    // without work and leave balanced queues and their rally assignments alone.
    std::array<std::array<bool,int(Structure::Count)>,maxPlayers> checked{};
    std::vector<Building*> lines;
    std::vector<Job> waiting;
    for(auto& source:buildings) {
        if(source.queue.empty() || checked[source.team][int(source.type)]) continue;
        checked[source.team][int(source.type)]=true;
        lines.clear();
        bool suspended=false;
        for(auto& site:buildings) {
            if(site.type!=source.type || site.team!=source.team || site.progress<1 || site.hp<=0) continue;
            if(site.disabled) suspended|=!site.queue.empty();
            else lines.push_back(&site);
        }
        if(lines.empty()) continue; // All switched off. Retain the orders in place.
        if(!suspended) {
            auto [fewest,most]=std::minmax_element(lines.begin(),lines.end(),[](auto* a,auto* b){
                return a->queue.size()<b->queue.size();
            });
            if((*most)->queue.size()<=(*fewest)->queue.size()+1) continue;
        }
        waiting.clear();
        for(auto& site:buildings) {
            if(site.type!=source.type || site.team!=source.team) continue;
            auto& jobs=site.queue;
            const std::size_t keep=!site.disabled && !jobs.empty() && jobs.front().progress>0;
            while(jobs.size()>keep) {
                waiting.push_back(std::move(jobs.back()));
                jobs.pop_back();
            }
        }
        std::sort(waiting.begin(),waiting.end(),earlierJob);
        auto job=waiting.begin();
        for(auto* line:lines) if(line->queue.empty() && job!=waiting.end())
            line->queue.push_back(std::move(*job++));
        for(std::size_t i=0;job!=waiting.end();++i)
            lines[i%lines.size()]->queue.push_back(std::move(*job++));
    }
}

void Battle::updateDepots() {
    const auto& lots=titan::coverFor(ground());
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
        const float capture=depotRadius(yard.depot),service=depotServiceRadius(yard.depot);
        for(auto& u:units) {
            if(u.hp<=0 || defeated[u.team] || !canClaim(yard.depot,u)) continue;
            const auto d=u.pos-center;
            const float distance=d.x*d.x+d.z*d.z;
            if(distance<=capture*capture) {
                if(claimant>=0 && !allied(claimant,u.team)) {yard.contested=true; break;}
                if(claimant<0 || yard.capturing==u.team) claimant=u.team;
            }
            if(distance>service*service || !allied(u.team,yard.owner) || serviceFor(u)!=yard.depot ||
               u.hp>=u.maxHp || lengthSq(u.velocity)>1) continue;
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
            patient->hp=std::min(patient->maxHp,patient->hp+depotRate/tickRate);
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

static int resalePrice(const Building& site) {
    return std::max(1,int(spec(site.type).cost*.5f*site.hp/site.maxHp));
}

int Battle::saleValue(int id) const {
    const auto* site=building(id);
    if(winner>=0 || !site || site->team!=0 || site->builder<0 || site->progress<1 || occupants(id)) return 0;
    if (site->type==Structure::HQ &&
        std::none_of(buildings.begin(),buildings.end(),[&](const Building& other){
            return other.id!=id && !other.team && other.type==Structure::HQ &&
                   other.progress==1 && other.hp>0;
        })) return 0;
    if (victoryTarget(*site,settings.victory) &&
        std::none_of(buildings.begin(),buildings.end(),[&](const Building& other){
            return other.id!=id && !other.team && victoryTarget(other,settings.victory);
        })) return 0;
    int amount=resalePrice(*site);
    if(!alternateLine(*site)) for(const auto& job:site->queue)
        amount+=job.paid;
    return amount;
}

bool Battle::sell(int id) {
    const int amount=saleValue(id);
    if (!amount) return false;
    const auto* sold=building(id);
    // Selling the structure returns capital. Only cancelled orders undo spending.
    const int price=resalePrice(*sold);
    credits[0]+=price;
    spend(0,price-amount);
    const bool pad=sold->type==Structure::Repair;
    retireLine(buildings[sold-buildings.data()]);
    std::erase_if(buildings,[&](const Building& site){return site.id==id;});
    updateVictory();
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

void Battle::updateVictory() {
    std::array<bool,maxPlayers> alive{};
    for (const auto& b:buildings) if (victoryTarget(b,settings.victory)) alive[b.team]=true;

    int survivor=-1;
    bool opposed=false;
    for (int p=0;p<settings.players;++p) if (alive[p]) {
        if (survivor<0) survivor=p;
        else if (!allied(p,survivor)) opposed=true;
    }
    // A simultaneous loss of all objectives is decided by the total surviving
    // strength of each alliance. A tie favors the lowest active slot.
    if (survivor<0) {
        std::array<int,maxPlayers> strength{};
        for (int p=0;p<settings.players;++p) strength[settings.alliance[p]]+=count(p);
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
        auto relinquish=[&](auto& post,Vec3 center,float radius,ServiceKind kind=NoService) {
            if(post.owner==p) post.owner=-1;
            if(post.capturing!=p) return;
            post.capturing=-1;
            for(const auto& u:units) {
                if(u.hp<=0 || !alive[u.team] || !allied(p,u.team) || !canClaim(kind,u)) continue;
                auto delta=u.pos-center;
                delta.y=0;
                if(lengthSq(delta)<=radius*radius) {post.capturing=u.team;return;}
            }
            post.progress=0;
        };
        for(auto& rig:relays) relinquish(rig,rig.pos,relayRadius);
        const auto& lots=titan::coverFor(ground());
        for(int i=0;i<citySiteCount;++i)
            if(city[i].depot) relinquish(city[i],lots[i].center,depotRadius(city[i].depot),city[i].depot);
        // Leave the final battlefield visible while the victory camera runs.
        if (winner>=0) continue;
        std::erase_if(garrisons,[&](const auto& entry) {
            if(entry.second.front().team!=p) return false;
            for(const auto& u:entry.second) wreck(u);
            if(entry.first>=cityTargetBase) city[entry.first-cityTargetBase].owner=-1;
            return true;
        });
        for(const auto& u:units) if(u.team==p) wreck(u);
        for(const auto& b:buildings) if(b.team==p) wreck(b);
        std::erase_if(units,[&](const Unit& u){return u.team==p;});
        std::erase_if(buildings,[&](const Building& b){return b.team==p;});
    }
}
} // namespace tc
