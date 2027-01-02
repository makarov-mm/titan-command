// Material table for buildings and props. The material number is stored in the vertex colour alpha.
#pragma once

#include "world/mesh.hpp"

namespace titan {

enum class Material : std::uint8_t {
    Concrete,
    ConcreteDark,
    GalvanizedSteel,
    PaintedMetal,
    DarkMetal,
    LampWarm,
    LampCold,
    SignalRed,
    SignalGreen,
    SignalAmber,
    WindowGlass,
    WindowLit,
    FacadeGlass,
    FacadeConcrete,
    FacadeBrick,
    Neon,
    Deck,
    Rock,
    Broadleaf,
    Needles,
    Grass,
    Bark,
    Count,
};

// Vertex colour of a material: the tint is linear, the shader squares what is stored.
inline Color tinted(Material m, const Vec3& tint = {1, 1, 1}) { return Color::linearTint(tint).withAlpha(std::uint8_t(m)); }

}  // namespace titan
