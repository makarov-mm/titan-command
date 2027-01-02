#pragma once
#include "battle.hpp"

namespace tc {
// A map stores a slot on a physical pad. Resolve faction equipment after
// the players choose their starts, leaving the authored layer reusable.
constexpr Role mapUnit(Doctrine side,Role role) {
    if(specialistTank(role)) return specialistTank(side);
    if(role==Role::Listener && side==Doctrine::Caravan) return Role::Surveyor;
    if(robotInfantry(role)) return specialistBot(side);
    if(role==Role::Rocketeer || role==Role::Grenadier) return heavyInfantry(side);
    if(siegeVehicle(role) || role==Role::Surveyor) return deployableFor(side);
    if(escort(role)) return escortFor(side);
    if(role==Role::Helicopter || role==Role::Rotorcraft) return aircraftFor(side);
    return role;
}
constexpr Structure mapBuilding(Doctrine side,Structure type) {
    if(type==Structure::Missile) return defenseFor(side);
    if(type==Structure::Bunker) return fortFor(side);
    if(type==Structure::Wall) return wallFor(side);
    return type;
}

// Old TCMAP 3 maps and embedded TCS4 maps put a 2x2 bunker at a grid
// intersection. Take one of its original cells. Leave malformed coordinates
// alone so normal map validation still rejects them.
inline void upgradeBunker(MapPiece& p) {
    if(p.unit || p.kind!=int(Structure::Bunker)) return;
    const auto old=snapBuild(Structure::Power,p.pos);
    if(old.x==p.pos.x && old.z==p.pos.z) p.pos=snapBuild(Structure::Bunker,p.pos);
}
} // namespace tc
