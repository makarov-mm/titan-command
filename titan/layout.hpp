#pragma once
#include "core/math.hpp"
#include <string_view>
#include <vector>
#include <utility>

namespace titan {
enum class CoverKind { Local, Tenement, NorthApproach, SouthApproach };
struct Cover {
    Vec3 center, half;
    CoverKind kind=CoverKind::Local;
    bool dock{}; // Coastal service lot, reserved before the editor assigns house IDs.
};
inline constexpr float kLimit = 600.f;
enum class Arena { Pier, Canyon, Polar, Jungle, Wind, Desert,
                   Industrial, Autumn, Flooded, Concrete, Breadbasket, Archipelago,
                   Blossom, Giza, Timberland, Icebreaker, Pripyat, Count };
inline constexpr int arenaCount = int(Arena::Count);
inline constexpr std::array<std::string_view,arenaCount> arenaCodes{
    "pier", "canyon", "polar", "jungle", "wind", "desert",
    "industrial", "autumn", "flooded", "concrete", "breadbasket", "archipelago",
    "blossom", "giza", "timberland", "icebreaker", "pripyat"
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

// Each crossing interrupts a north-south road with a transverse channel.
// The approaches retain their paired map IDs. The two bank cuts are fixed
// terrain and the centre lane is the only part opened by Engineers.
namespace crossing {
inline constexpr float reach=51, halfCut=9, halfLane=11, halfSpan=16;
inline constexpr bool approach(CoverKind k) {
    return k==CoverKind::NorthApproach || k==CoverKind::SouthApproach;
}
inline Vec3 center(const Cover& c) {
    return {c.center.x,0,c.center.z+(c.kind==CoverKind::NorthApproach?halfSpan:-halfSpan)*.5f};
}
inline Cover reserve(Cover c) {
    if(!approach(c.kind)) return c;
    c.center=center(c);
    c.half={reach,0,halfCut};
    return c;
}
inline bool overlaps(const Layout& lots,Vec3 p,Vec3 half={}) {
    for(const auto& lot:lots) if(lot.kind==CoverKind::NorthApproach) {
        const auto d=p-center(lot);
        if(std::abs(d.x)<reach+half.x && std::abs(d.z)<halfCut+half.z) return true;
    }
    return false;
}
} // namespace crossing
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
