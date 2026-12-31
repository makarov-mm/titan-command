#include "battle.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
namespace {
float planarDistance(Vec3 a,Vec3 b) {
    return titan::syncmath::hypot(a.x-b.x,a.z-b.z);
}
}

// Pick vacant industrial plots on opposite flanks after custom spawns,
// drill sites and actual mineral cells have been placed. Preserve both
// factory exits even when a commander arrives from the opposite direction.
void Battle::initWorks() {
    works={};
    for(int i=0;i<2;++i) {
        const auto type=worksType(i);
        const float side=(i?1.f:-1.f)*titan::coasts[int(arena)].side;
        const Vec3 ideal{side*(i?149.f:271.f),0,i?-64.f:64.f};
        const float h=.5f*buildCell*footprint(type);
        float best=1.e6f;
        for(int z=-310;z<=310;z+=10) for(int x=-495;x<=495;x+=10) {
            const auto p=snapBuild(type,{float(x),0,float(z)});
            if(side*p.x<65 || planarDistance(p,ideal)>best ||
               titan::touchesRoad(ground(),p,{h,0,h}) || waterDepth(ground(),p)>-h*1.5f-12) continue;
            const auto overlap=[&](Vec3 center,float w,float d) {
                return std::abs(p.x-center.x)<w+h && std::abs(p.z-center.z)<d+h;
            };
            bool free=true;
            // Favor sites where the two closest starts can compete, independent of slot order.
            float closest=2000,second=2000;
            for(int j=0;j<settings.players;++j) {
                const auto d=planarDistance(bases[j],p);
                if(d<closest) {second=closest; closest=d;}
                else second=std::min(second,d);
            }
            if(closest<140 || titan::touchesCliff(ground(),p,{h+13,0,h+14})) continue;
            for(const auto& l:titan::coverFor(ground())) {
                const auto lot=titan::crossing::reserve(l);
                if(overlap(lot.center,lot.half.x+13,lot.half.z+14)) free=false;
            }
            for(const auto& r:relays) if(overlap(r.pos,34,34)) free=false;
            if(!free) continue;
            for(const auto& b:buildings) if(b.type!=Structure::HQ || b.pos!=bases[b.team]) {
                const auto radius=.5f*buildCell*footprint(b.type)+12;
                if(overlap(b.pos,radius,radius)) {free=false;break;}
            }
            for(const auto& u:units) if(mobility(u)!=Mobility::Air && overlap(u.pos,9,9)) {free=false;break;}
            if(!free) continue;
            for(const auto& ore:fields) if(overlap(ore.pos,13,13)) {free=false;break;}
            if(!free) continue;
            // The chosen yard gets a graded apron in buildGraph. Ignore
            // steep-ground masks here, but still require four dry exits.
            const auto exitClear=[&](Vec3 exit) {
                return !titan::touchesPaintedRoad(ground(),exit,{unitRadius,0,unitRadius}) &&
                       waterDepth(ground(),exit)<=bankLimit(arena,Mobility::Land) &&
                       passable(exit,Mobility::Walker);
            };
            if(!exitClear(p+Vec3{22,0,0}) || !exitClear(p-Vec3{22,0,0}) ||
               !exitClear(p+Vec3{0,0,22}) || !exitClear(p-Vec3{0,0,22})) continue;
            const auto at=onGround(ground(),p);
            float slope=0;
            for(float dx:{-h,h}) for(float dz:{-h,h})
                slope=std::max(slope,std::abs(titan::groundHeight(ground(),p+Vec3{dx,0,dz})-at.y));
            if(slope>3.f) continue;
            const auto score=planarDistance(p,ideal)+slope*20.f+(second-closest)*.5f;
            if(score<best) {
                best=score;
                works[i]={at,-1,0,true};
            }
        }
    }
    buildGraph();
}

void Battle::updateWorks() {
    bool changed=false;
    auto reserved=demand;
    for(int i=0;i<2;++i) {
        auto& yard=works[i];
        if(!yard.active) continue;
        int claimant=-1;
        bool contested=false;
        for(const auto& u:units) {
            if(u.hp<=0 || defeated[u.team] || mobility(u)==Mobility::Air || mobility(u)==Mobility::Water ||
               planarDistance(u.pos,yard.pos)>claimRange) continue;
            if(claimant>=0 && !allied(claimant,u.team)) {contested=true;break;}
            if(claimant<0 || u.team==yard.claimant) claimant=u.team;
        }
        if(contested || claimant<0) {
            yard.claimant=-1;
            yard.heldTicks=0;
            continue;
        }
        if(yard.claimant!=claimant) {
            yard.claimant=claimant;
            yard.heldTicks=0;
        }
        if(++yard.heldTicks<claimTicks) continue;
        yard.active=false;
        yard.heldTicks=0;
        yard.claimant=-1;
        place(worksType(i),claimant,yard.pos,true);
        buildings.back().builder=-1;
        // A passing column can complete a claim without an explicit AI order.
        const int load=-spec(worksType(i)).power;
        if(autoplay[claimant] && power[claimant]<reserved[claimant]+load)
            buildings.back().disabled=true;
        else reserved[claimant]+=load;
        changed=true;
    }
    if(changed) {
        buildGraph();
        refresh();
    }
}
} // namespace tc
