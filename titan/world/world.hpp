// Immutable harbor geometry, mech rigs, textures and lighting shared by all backends.
#pragma once

#include <array>
#include <vector>

#include "world/mesh.hpp"


namespace titan {

struct MeshRange {
    std::uint32_t firstIndex{}, indexCount{};
};

struct DrawChunk {
    MeshRange mesh;
    Aabb bounds;
    bool castsShadow{true};
};

struct StaticLight {
    Vec3 position, color;
    float radius{};
};

inline constexpr std::size_t kMechCount = 2;  // chassis types, shared by all units
struct MechModel {
    static constexpr int maxParts=64;
    std::array<MeshRange,maxParts> parts{}, farParts{};
    Aabb bounds;                        // bounds in chassis space
};

struct CityLot {
    int index{};
    std::array<MeshRange,4> stages{};
    // Two well-separated broken windows per damage stage, in world space.
    std::array<std::array<Vec3,2>,2> vents{};
};

struct StreetMesh {
    MeshRange intact, debris, cable, lens;
};

struct WorldData {
    MeshData mesh;
    std::vector<DrawChunk> chunks;
    std::vector<CityLot> cityLots;
    std::vector<StreetMesh> streetMeshes;
    std::vector<StaticLight> lights;
    std::array<MechModel, kMechCount> mechs;
};

}  // namespace titan
