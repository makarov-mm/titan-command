#pragma once
#include "arena/terrain.hpp"
#include <array>
#include <bitset>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tc {
// The first two values also encode the old save format's service flag.
enum ServiceKind : unsigned char { NoService, Garage, Hospital, DryDock };
constexpr const char* serviceName(ServiceKind kind) {
    return kind==Garage?"Garage":kind==Hospital?"Hospital":kind==DryDock?"Dry Dock":"Service sites";
}
constexpr const char* serviceNotice(ServiceKind kind,bool lost) {
    if(kind==Hospital) return lost?"Hospital lost":"Hospital captured";
    if(kind==DryDock) return lost?"Dry Dock lost":"Dry Dock captured";
    return lost?"Garage lost":"Garage captured";
}
// Ownership follows a physical starting pad, even when F2 swaps two players.
struct MapPiece {
    int pad{};
    bool unit{};
    int kind{};
    titan::Vec3 pos{};
    bool operator==(const MapPiece&) const = default;
};
inline constexpr int maxMapPieces=256;
inline constexpr int maxTerrainStamps=256;
using TerrainTool=titan::TerrainTool;
inline titan::Vec3 snapTerrain(titan::Vec3 p) {
    return {10*std::round(p.x/10),0,10*std::round(p.z/10)};
}
constexpr float terrainRadius(TerrainTool t) {
    using enum TerrainTool;
    return t==Water?18.f:t==Raise || t==Lower?26.f:t==House?10.f:t==Rock?6.f:5.f;
}
// Metres in world X/Z. Named terrain templates pin coastlines, roads and lot IDs.
// Store the whole authored layer, independent of an installation's user maps.
struct SectorMap {
    titan::Arena arena{};
    std::string name;
    int compact{};
    int capacity() const { return compact?compact:8; }
    int deposits() const { return compact?4+2*compact:24; }
    bool hasPad(int i) const { return !compact || i==0 || i==4 || (compact==4 && (i==1 || i==5)); }
    std::array<titan::Vec3,8> starts{};
    std::array<titan::Vec3,5> drills{};
    std::array<std::array<titan::Vec3,24>,2> ore{};
    std::array<std::array<bool,24>,2> rich{};
    std::bitset<std::tuple_size_v<titan::Layout>> altered;
    std::vector<MapPiece> pieces;
    std::vector<titan::TerrainStamp> terrain;
    int formatVersion() const { return !terrain.empty()?4:!pieces.empty()?3:compact?2:1; }
    bool canPaint(TerrainTool tool,titan::Vec3 point) const;
    bool paint(TerrainTool tool,titan::Vec3 point);
    std::shared_ptr<const titan::TerrainLayer> landform() const;
    bool visibleLot(int index) const;
    ServiceKind depot(int index) const;
    bool editableLot(int index) const;
    bool accepts(const MapPiece& piece) const;
    bool operator==(const SectorMap&) const = default;
    bool valid() const;
    std::string encode() const;
    static std::optional<SectorMap> decode(std::string_view text);
    bool save(const std::filesystem::path&) const;
    static std::optional<SectorMap> read(const std::filesystem::path&);
};
constexpr float sectorLimit(int compact) {
    return compact==2?300.f:compact==4?400.f:titan::kLimit;
}
constexpr titan::Arena compactArena(int compact) {
    return compact==2?titan::Arena::Canyon:titan::Arena::Jungle;
}
// Stable file order and room IDs. Slots 6 and 7 belong to the compact sectors.
inline constexpr int customMapCode=titan::arenaCount+2;
constexpr int stockIndex(titan::Arena arena,int compact) {
    return compact?6+(compact==4):int(arena)+(arena>=titan::Arena::Industrial?2:0);
}
inline constexpr int compactPads[]{0,4,1,5};
SectorMap stockMap(titan::Arena arena,int compact=0);
int deploymentSeat(int players,int slot);
inline constexpr const char* mapFiles[]={"pier.tcmap","canyon.tcmap","polar.tcmap",
    "jungle.tcmap","wind.tcmap","desert.tcmap","industrial.tcmap","autumn.tcmap",
    "flooded.tcmap","concrete.tcmap","breadbasket.tcmap","archipelago.tcmap",
    "blossom.tcmap","giza.tcmap","timberland.tcmap","icebreaker.tcmap","pripyat.tcmap"};
static_assert(std::size(mapFiles)==int(titan::Arena::Count));
inline const char* stockFilename(const SectorMap& map) {
    return map.compact==2?"cut.tcmap":map.compact==4?"basin.tcmap":mapFiles[int(map.arena)];
}
}
