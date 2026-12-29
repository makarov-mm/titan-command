#pragma once
#include "arena/terrain.hpp"
#include <array>
#include <bitset>
#include <filesystem>
#include <optional>
#include <string>

namespace tc {
// Metres in world X/Z. Named terrain templates pin coastlines, roads and lot IDs.
// Store the whole authored layer, independent of an installation's user maps.
struct SectorMap {
    titan::Arena arena{};
    std::string name;
    std::array<titan::Vec3,8> starts{};
    std::array<titan::Vec3,5> drills{};
    std::array<std::array<titan::Vec3,24>,2> ore{};
    std::array<std::array<bool,24>,2> rich{};
    std::bitset<std::tuple_size_v<titan::Layout>> altered;
    bool valid() const;
    bool save(const std::filesystem::path&) const;
    static std::optional<SectorMap> read(const std::filesystem::path&);
};
SectorMap stockMap(titan::Arena arena);
int deploymentSeat(int players,int slot);
inline constexpr const char* mapFiles[]={"pier.tcmap","canyon.tcmap","polar.tcmap",
    "jungle.tcmap","wind.tcmap","desert.tcmap"};
static_assert(std::size(mapFiles)==int(titan::Arena::Count));
}
