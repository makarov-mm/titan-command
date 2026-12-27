#pragma once
#include <cstdint>

namespace titan {
// Stable IDs shared by the save file, combat simulation and renderer.
// 0/1/2 = regular legs / assault legs / tracks.
// Each side: 0/1 = rotary gun / laser. Roof: 0/1 = rocket battery / mortar.
struct Loadout {
    int drive{}, left{}, right{}, secondary{};
    bool operator==(const Loadout&) const = default;
};
} // namespace titan
