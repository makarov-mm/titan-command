#include "duel.hpp"
#include <algorithm>
#include <cassert>

namespace tc {
namespace {
// This permutation is its own inverse. Negative owners represent neutral
// objects and are left unchanged.
struct SwapSeat {
    int seat;
    void owner(int& value) const {
        if(value==0) value=seat;
        else if(value==seat) value=0;
    }
    unsigned char mask(unsigned char value) const {
        const unsigned differs=(value^(value>>seat))&1u;
        return static_cast<unsigned char>(value^differs^(differs<<seat));
    }
    void unit(Unit& u) const {
        owner(u.team);
        u.sonarContacts=mask(u.sonarContacts);
        for(auto& child:u.passengers) unit(child);
    }
};
} // namespace

// Exchange the host view with one commander. Always return to canonical
// order before switching to another commander or running the simulation.
void Duel::flip(Battle& b,int seatNumber) {
    if(!seatNumber) return;
    assert(seatNumber>0 && seatNumber<b.settings.players);
    const SwapSeat swap{seatNumber};
    const auto exchange=[seatNumber](auto& v){std::swap(v[0],v[seatNumber]);};
    exchange(b.credits);exchange(b.power);exchange(b.demand);exchange(b.capacity);
    exchange(b.bases);exchange(b.defeated);exchange(b.radar);exchange(b.queue);
    exchange(b.autoplay);exchange(b.baseHitAt);exchange(b.stats);
    exchange(b.settings.colors);exchange(b.settings.alliance);exchange(b.settings.doctrine);
    exchange(b.settings.difficulty);exchange(b.settings.tactic);exchange(b.settings.positions);
    exchange(b.productionCycle);exchange(b.nextRaid);exchange(b.fundedPads);
    exchange(b.reserveCarriers);exchange(b.replacementAt);
    swap.owner(b.winner);
    for(auto& u:b.units) swap.unit(u);
    for(auto& pair:b.garrisons) for(auto& u:pair.second) swap.unit(u);
    for(auto& site:b.buildings) {swap.owner(site.team);swap.owner(site.builder);}
    for(auto& site:b.relays) {swap.owner(site.owner);swap.owner(site.capturing);}
    for(auto& site:b.works) swap.owner(site.claimant);
    for(auto& site:b.city) {swap.owner(site.owner);swap.owner(site.capturing);}
    for(auto& mine:b.mines) swap.owner(mine.team);
    for(auto& e:b.effects) swap.owner(e.team);
    for(auto& e:b.remains) swap.owner(e.team);
    for(auto& hit:b.damageClaims) swap.owner(hit.team);

    for(auto& mask:b.sight) mask=swap.mask(mask);
    for(auto& mask:b.interference) mask=swap.mask(mask);
    constexpr int cells=Battle::sightSide*Battle::sightSide;
    if(!b.lastSeen.empty()) {
        auto first=b.lastSeen.begin();
        std::swap_ranges(first,first+cells,first+seatNumber*cells);
    }
    b.packedAt=-1;

    auto& view=memory[seatNumber];
    b.knownOre.swap(view.otherOre);
    b.knownOre.resize(b.fields.size(),-1);
    for(std::size_t i=0;i<b.fields.size();++i)
        if(b.canSee(0,b.fields[i].pos)) b.knownOre[i]=b.fields[i].amount;
    view.gone.resize(b.street.size());
    for(std::size_t i=0;i<b.street.size();++i) {
        auto& s=b.street[i];
        const bool known=s.knownGone;
        s.knownGone=s.prop.omitted || view.gone[i] || (s.hp<=0 && b.canSee(0,s.prop.pos));
        view.gone[i]=known;
    }
    for(int i=0;i<citySiteCount;++i) {
        auto& site=b.city[i];
        std::swap(site.knownStage,view.stages[i]);
        if(site.knownStage!=site.stage() && b.cityVisible(0,i)) site.knownStage=site.stage();
    }
}
} // namespace tc
