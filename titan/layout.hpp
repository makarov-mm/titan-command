#pragma once
#include "core/math.hpp"
#include <string_view>

namespace titan {
enum class CoverKind { Local, Tenement, WestApproach, EastApproach };
struct Cover {
    Vec3 center, half;
    CoverKind kind=CoverKind::Local;
};
inline constexpr float kLimit = 600.f;
enum class Arena { Pier, Canyon, Polar, Jungle, Wind, Desert, Count };
inline constexpr int arenaCount = int(Arena::Count);
inline constexpr std::array<std::string_view,arenaCount> arenaCodes{
    "pier", "canyon", "polar", "jungle", "wind", "desert"
};
using Layout = std::array<Cover,144>;

// World coordinates on the XZ plane, half footprint and full cover height.
// Camera, radar, ballistics and AI use exactly the same bounds as the meshes.
constexpr Cover block(float x,float z,float w,float d,float height) {
    return {{x,height*.5f,z},{w,height*.5f,d}};
}
const Layout& coverFor(Arena arena);
} // namespace titan
