#include "battle.hpp"

#include <algorithm>
#include <cmath>

namespace tc {
// Explosion particles, sounds and damage use the existing, short event.
// Only the visual pose survives the handoff. Its age stays continuous.
void Battle::retireEffects(float elapsed) {
    for(auto& e:remains) e.age+=elapsed;
    std::erase_if(remains,[](const Effect& e){ return e.age>=e.restLifetime(); });
    std::erase_if(effects,[&](const Effect& e) {
        if(e.age<e.duration) return false;
        if(e.kind==Fx::Wreck && e.age<e.restLifetime()) {
            if(remains.capacity()<remainsBudget) remains.reserve(remainsBudget);
            if(remains.size()<remainsBudget) remains.push_back(e);
            else {
                const auto oldest=std::max_element(remains.begin(),remains.end(),
                    [](const Effect& a,const Effect& b){ return a.age<b.age; });
                *oldest=e;
            }
        }
        return true;
    });
}

void Battle::recordImpacts() {
    // Merge overlapping strikes before uploading the ground grid. Repeated
    // bombardment of one target should not increase that tile's shader cost.
    const auto stamp=[&](Vec3 p,float radius,bool foundation) {
        if(currentSurface(p)==Surface::Water) return;
        p=titan::onGround(ground(),p);
        const Scar mark{p,radius,radius,foundation};
        for(auto& old:scars) {
            if(old.foundation!=foundation) continue;
            const float dx=p.x-old.pos.x,dz=p.z-old.pos.z;
            const float spacing=foundation?2.f:std::max(4.5f,.82f*std::max(old.halfX,radius));
            if(dx*dx+dz*dz>=spacing*spacing) continue;
            if(old.halfX<radius) old=mark;
            return;
        }
        if(scars.capacity()<scarBudget) scars.reserve(scarBudget);
        if(scars.size()<scarBudget) scars.push_back(mark);
        else {
            scars[nextScar]=mark;
            nextScar=(nextScar+1)%scarBudget;
        }
    };
    std::vector<Effect> smoke;
    for(const auto& e:effects) {
        if(e.kind==Fx::Wreck && e.age==0 && !e.fallenSoldier()) {
            const bool site=e.structure!=Structure::Count;
            if(site && e.phase<=0) continue;
            if(site) stamp(e.from,.5f*buildCell*footprint(e.structure),true);
            stamp(e.from,site?3.f+2.f*footprint(e.structure):robotInfantry(e.role)?2.25f:
                  e.design.hull?6.7f:5.2f,false);
        } else if(e.kind==Fx::Explosion && e.age==0 && e.phase==0) {
            stamp(e.to,5.9f,false);
        } else if(e.kind==Fx::Impact && e.age==0 && e.phase==0) {
            // A guided missile becomes its own impact in updateEffects.
            // It can still change course after a direct rocket would hit.
            if(e.to.y-titan::groundHeight(ground(),e.to)<12.f) stamp(e.to,2.55f,false);
        } else if(e.kind==Fx::Cannon || (e.kind==Fx::Rocket && !e.guidedMissile())) {
            // These are direct-fire events. Stamp once as the projectile
            // reaches its target, and skip hits on high flying aircraft.
            const float impact=e.flightTime();
            if(e.age<impact || e.age-1.f/tickRate>=impact) continue;
            if(e.to.y-titan::groundHeight(ground(),e.to)<12.f)
                stamp(e.to,e.kind==Fx::Cannon?3.7f:2.55f,false);
            // The shot is over in a fraction of a second. Its smoke is not.
            Effect cloud{Fx::Impact,e.to,e.to,e.team,0,e.kind==Fx::Cannon?1.35f:1.15f,e.role};
            cloud.phase=e.kind==Fx::Cannon?1.15f:.95f;
            smoke.push_back(cloud);
        }
    }
    effects.insert(effects.end(),smoke.begin(),smoke.end());
}
} // namespace tc
