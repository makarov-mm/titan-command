#pragma once

#include "battle.hpp"
#include "world/materials.hpp"
#include "world/world.hpp"

namespace tc::art {
using namespace titan;
constexpr float pi = kPi<float>;
constexpr Vec3 up{0, 1, 0}, right{1, 0, 0}, back{0, 0, 1};
constexpr float sides[]{-1.f, 1.f};

inline Color metal(Vec3 rgb) { return tinted(Material::PaintedMetal, rgb); }
inline const auto black = metal({.013f, .022f, .036f});
inline const auto navy = metal({.043f, .077f, .116f});
inline const auto steel = metal({.19f, .25f, .33f});
inline const auto silver = tinted(Material::GalvanizedSteel, {.51f, .62f, .68f});
inline const auto ivory = metal({.86f, .90f, .92f});
inline const auto copper = metal({.73f, .25f, .06f});
inline const auto hazard = metal({.99f, .53f, .035f});

struct Livery {
    Color hull, stripe, lamp;
};
inline const Livery liveries[]{
    {metal({.025f, .22f, .63f}), ivory, tinted(Material::Neon, {.008f, .59f, 1})},
    {metal({.67f, .023f, .017f}), hazard, tinted(Material::Neon, {1, .05f, .006f})},
    {hazard, ivory, tinted(Material::Neon, {1, .48f, .012f})}
};

struct Kit : MeshBuilder {
    Livery paint;
    explicit Kit(int owner) : paint(liveries[owner]) {}

    void plate(Color finish, Vec3 p, Vec3 half, float cut = 0) {
        color = finish;
        if (cut > 0) beveledBox(p, half, cut);
        else box(p, half);
    }

    void pipe(Color finish, Vec3 a, Vec3 b, float r, int edges = 8) {
        color = finish;
        cylinder(a, b, r, r, edges);
    }

    void turntable(Color finish, float bottom, float top, float r0, float r1, int edges = 12) {
        color = finish;
        cylinder(up * bottom, up * top, r0, r1, edges);
    }

    void stack(Color finish, Vec3 bottom, float height, float r0, float r1, int edges = 12) {
        color = finish;
        cylinder(bottom, bottom + up*height, r0, r1, edges);
    }

    template<class F>
    void at(const Mat4& basis, F draw) {
        const Mat4 parent = transform;
        transform = parent * basis;
        draw();
        transform = parent;
    }

    void cable(Color finish, std::initializer_list<Vec3> path, float radius) {
        color = finish;
        tube(path, radius, 7);
    }

    MeshRange appendTo(WorldData& world) const {
        const MeshRange range{world.mesh.indexCount(), mesh.indexCount()};
        world.mesh.append(mesh);
        return range;
    }
};

inline Mat4 T(Vec3 p) { return Mat4::translation(p); }
inline Mat4 rx(float a) { return toMat4(Quat::axisAngle(right, a), {}); }
inline Mat4 ry(float a) { return toMat4(Quat::axisAngle(up, a), {}); }
inline Mat4 rz(float a) { return toMat4(Quat::axisAngle(back, a), {}); }

// Absolute index ranges. A moving part has its own bearing at local (0,0,0).
struct Assembly { MeshRange body{}, moving{}; };
struct Outpost {
    Assembly structures[2][int(Structure::Count)]{};
    Assembly drills[3]{};
    MeshRange mineral[3]{};
};

Outpost buildOutpost(WorldData& world);
} // namespace tc::art
