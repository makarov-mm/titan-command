#pragma once
#include "core/math.hpp"
#include <string_view>

namespace titan {
struct Cover { Vec3 center, half; };
inline constexpr float kLimit = 120;
enum class Arena { Pier, Canyon, Polar, Jungle, Wind, Desert, Count };
inline constexpr int arenaCount = int(Arena::Count);
inline constexpr std::array<std::string_view,arenaCount> arenaCodes{
    "pier", "canyon", "polar", "jungle", "wind", "desert"
};
using Layout = std::array<Cover,12>;
inline constexpr Layout kCover{{
    {{-38, 6, 55}, {14, 6, 9}}, {{43, 4, 67}, {13, 4, 7}},
    {{-85, 10, 25}, {12, 10, 20}}, {{82, 9, 25}, {14, 9, 14}},
    {{-32, 4, -5}, {9, 4, 12}}, {{35, 7, 5}, {10, 7, 14}},
    {{-59, 9, -53}, {16, 9, 12}}, {{59, 5, -46}, {15, 5, 9}},
    {{-8, 4, -76}, {17, 4, 7}}, {{87, 11, -92}, {15, 11, 12}},
    {{-93, 4, 89}, {11, 4, 8}}, {{93, 4, 93}, {13, 4, 8}}
}};

// World coordinates on the XZ plane, half footprint and full cover height.
// Camera, radar, ballistics and AI use exactly the same bounds as the meshes.
constexpr Cover block(float x,float z,float w,float d,float height) {
    return {{x,height*.5f,z},{w,height*.5f,d}};
}
inline constexpr std::array<Layout,arenaCount> layouts{{
    kCover,
    // Canyon: staggered sandstone fins across the two approach lanes.
    {{
        block(-42,73,9,23,17), block(46,57,12,16,10),
        block(-83,33,16,12,14), block(84,69,9,21,21),
        block(-24,22,10,14,20), block(24,7,9,18,16),
        block(-53,-31,17,10,11), block(57,-28,9,17,21),
        block(-12,-58,11,19,15), block(31,-61,13,9,8),
        block(-87,-79,19,9,18), block(85,-83,18,14,10)
    }},
    // Polar station: the central laboratories break the opening sightline.
    {{
        block(-57,83,18,9,8), block(58,85,18,9,8),
        block(-93,34,10,24,17), block(93,34,10,24,17),
        block(0,39,19,9,14), block(-47,34,10,10,8),
        block(44,-11,11,10,8), block(-29,-22,13,9,16),
        block(11,-53,18,10,13), block(-74,-66,18,11,9),
        block(72,-68,17,11,9), block(-6,-94,13,9,12)
    }},
    // Jungle: staggered temple courts with flanking paths through the ruins.
    {{
        block(-50,79,11,17,14), block(52,73,16,11,10),
        block(-90,44,12,17,11), block(89,52,10,19,17),
        block(-20,32,14,12,16), block(31,20,10,18,12),
        block(-29,-14,12,18,11), block(13,-43,15,12,17),
        block(-91,-66,12,15,15), block(83,-64,16,11,11),
        block(-38,-68,17,9,9), block(43,-13,11,7,9)
    }},
    // Wind cape: low battery banks, with long crossfire lanes.
    {{
        block(-64,75,24,7,6), block(65,75,24,7,6),
        block(-89,13,9,16,12), block(89,13,9,16,12),
        block(-45,34,16,7,7), block(48,43,14,7,7),
        block(18,-12,7,17,11), block(-25,0,7,17,11),
        block(-65,-57,20,7,7), block(66,-57,20,7,7),
        block(-9,-85,12,10,8), block(95,-94,9,9,13)
    }},
    // Sahara: a wide central approach between low, broken courtyard walls.
    {{
        block(-80,85,16,9,8), block(84,84,12,13,9),
        block(-40,52,10,17,12), block(51,48,20,8,7),
        block(18,9,8,13,9), block(-86,20,8,16,7),
        block(90,8,9,12,13), block(-33,-9,10,9,8),
        block(48,-36,15,10,11), block(-64,-60,18,12,13),
        block(-7,-77,14,11,9), block(84,-78,9,17,7)
    }}
}};
const Layout& coverFor(Arena arena);
} // namespace titan
