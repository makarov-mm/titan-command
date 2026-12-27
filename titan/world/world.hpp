// Immutable harbor geometry, mech rigs, textures and lighting shared by all backends.
#pragma once

#include <array>
#include <vector>

#include "world/daylight.hpp"
#include "world/mesh.hpp"


namespace titan {

struct MeshRange {
    std::uint32_t firstIndex{}, indexCount{};
};

// A piece of static geometry: the unit of culling and detail selection.
struct DrawChunk {
    std::array<MeshRange, 3> lods{};  // an empty level is replaced by the previous one
    Aabb bounds;
    bool castsShadow{true};
    float lodDistance{120};           // distance to the first simplification, the second is three times farther
    float maxDistance{1e9f};
};

// Levels and layers of one texture: levels[mip * layers + layer].
struct TextureData {
    std::uint32_t width{}, height{}, layers{1}, mips{1};
    std::vector<std::vector<std::uint8_t>> levels;
};

struct StaticLight {
    Vec3 position, color, direction;
    float radius{}, innerCosine{1}, outerCosine{-2};
};

inline constexpr std::size_t kMechCount = 2;  // chassis types, shared by all units
struct MechModel {
    static constexpr int maxParts=64;
    std::array<MeshRange,maxParts> parts{}, farParts{};
    Aabb bounds;                        // bounds in chassis space
};

struct WorldData {
    MeshData mesh;
    std::vector<DrawChunk> chunks;
    std::vector<StaticLight> lights;
    std::array<MechModel, kMechCount> mechs;

    TextureData font, insignia;
    Vec3 sunDirection;
    Daylight daylight{}, nightLight{};

};

}  // namespace titan
