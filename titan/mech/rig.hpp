// Titan chain and gameplay attachment points. Positions use metres, angles radians.
#pragma once
#include "world/world.hpp"
#include "arena/terrain.hpp"
#include "modules.hpp"
#include "layout.hpp"
#include <cstdint>

namespace titan {

struct RigInput {
    Vec3 pos{}, velocity{};                // world space, pos is on the surface below the pelvis
    float yaw{}, pitch{}, phase{};        // positive right/up, left foot strikes at phase 0, right at pi
    float recoil{}, hurt{}, death{}, time{}; // impulses 0..1, death/time in seconds
    Loadout kit{};
    float heavyRecoil{}, baseYaw{}, elevation{}; // carriage angle, tube elevation in radians
    float recoilRight{};                     // independent of left barrel recoil
    Ground arena{Arena::Pier};
};

struct RigPose {
    std::array<Mat4, MechModel::maxParts> parts{};
    Vec3 gun{}, missile{}, leftFoot{}, rightFoot{};
    Vec3 gunLeft{};
    std::uint64_t visible{~0ull};
};

void buildRigs(WorldData&);
RigPose animateRig(int model, const RigInput&);

}  // namespace titan
