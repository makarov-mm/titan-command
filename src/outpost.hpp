#pragma once

#include "battle.hpp"
#include "world/materials.hpp"
#include "world/world.hpp"

namespace tc::art {
using namespace titan;
constexpr float pi = kPi<float>;
constexpr Vec3 up{0, 1, 0}, right{1, 0, 0}, back{0, 0, 1};
constexpr float sides[]{-1.f, 1.f};
// Local outlet centers for both the forge mesh and its wind-driven exhaust.
inline constexpr Vec3 forgeFlues[]{{-5.05f,15.5f,-5.22f},{5.05f,13.3f,-5.22f}};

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
// Reserved vertex material IDs. scene.vert maps these to the owner's paint
// and the original surface finish. Neutral drills keep their fixed pigments.
enum PaintRole : std::uint8_t { Hull=32, Stripe, Lamp, Accent, Visor };
inline const Livery playerPaint{ivory.withAlpha(Hull), ivory.withAlpha(Stripe), ivory.withAlpha(Lamp)};
inline const Livery neutralPaint{hazard, ivory, tinted(Material::Neon, {1, .48f, .012f})};

struct Kit : MeshBuilder {
    Livery paint;
    explicit Kit(int variant) : paint(variant==2 ? neutralPaint : playerPaint) {}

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
struct Assembly { MeshRange body{}, moving{}, barrel{}; };
inline constexpr Vec3 impeller{1.28f,6.12f,-1.23f}; // Refinery roof bearing
struct Outpost {
    Assembly structures[2][int(Structure::Count)]{};
    Assembly drills[3]{};
    MeshRange rotaryDrum; // Six tubes, instanced once per side of the Union mount.
    // Each prefix contains the same gravel and a growing number of gems.
    // Depletion therefore never rerolls the surviving crystals.
    std::array<MeshRange,37> mineral{}, prismatic{};
    MeshRange deposit(int amount, int initial,bool rich=false) const {
        const auto fraction = float(std::clamp(amount,0,std::max(initial,0))) / std::max(initial,1);
        const float density=std::min(1.f,float(initial)/200.f);
        return (rich?prismatic:mineral)[std::size_t(std::ceil(fraction*density*(mineral.size()-1)))];
    }
};

Outpost buildOutpost(WorldData& world);
} // namespace tc::art
