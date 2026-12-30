#pragma once
#include "core/math.hpp"
#include <string_view>
#include <vector>
#include <utility>

namespace titan {
enum class CoverKind { Local, Tenement, WestApproach, EastApproach };
struct Cover {
    Vec3 center, half;
    CoverKind kind=CoverKind::Local;
};
inline constexpr float kLimit = 600.f;
enum class Arena { Pier, Canyon, Polar, Jungle, Wind, Desert,
                   Industrial, Autumn, Flooded, Concrete, Breadbasket, Archipelago, Count };
inline constexpr int arenaCount = int(Arena::Count);
inline constexpr std::array<std::string_view,arenaCount> arenaCodes{
    "pier", "canyon", "polar", "jungle", "wind", "desert",
    "industrial", "autumn", "flooded", "concrete", "breadbasket", "archipelago"
};
using Layout = std::array<Cover,144>;

// A local static per arena avoids constructing unrelated sectors and
// remains safe when the renderer and simulation load the same one.
template<auto make>
inline const auto& arenaData(Arena arena) {
    static constexpr auto load=[]<std::size_t... I>(std::index_sequence<I...>) {
        return std::array{+[]() -> const auto& {
            static const auto data=make(Arena(I));
            return data;
        }...};
    }(std::make_index_sequence<arenaCount>{});
    return load[std::size_t(arena)]();
}

// World coordinates on the XZ plane, half footprint and full cover height.
// Camera, radar, ballistics and AI use exactly the same bounds as the meshes.
constexpr Cover block(float x,float z,float w,float d,float height) {
    return {{x,height*.5f,z},{w,height*.5f,d}};
}
const Layout& coverFor(Arena arena);
// Continuous ridge sections have no destructible lot IDs. Their footprints
// are shared by the graph, line of fire, construction, map editor and radar.
const std::vector<Cover>& cliffsFor(Arena arena);
const std::vector<Cover>& cliffFootprints(Arena arena);
inline bool touchesCliff(Arena arena,Vec3 center,Vec3 half={}) {
    for(const auto& box:cliffFootprints(arena))
        if(std::abs(center.x-box.center.x)<=half.x+box.half.x &&
           std::abs(center.z-box.center.z)<=half.z+box.half.z) return true;
    return false;
}
} // namespace titan
