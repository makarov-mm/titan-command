// Material table for buildings and props. The material number is stored in the vertex colour alpha.
#pragma once

#include <vector>

#include "world/mesh.hpp"

namespace titan {

struct MaterialData {
    Vec4 tint;      // rgb, w is the roughness multiplier
    Vec4 surface;   // texture layer, scale 1/m, metalness, relief strength
    Vec4 emissive;  // rgb, w — MaterialFlags
};

enum MaterialFlags : std::uint32_t {
    kMaterialTriplanar = 1,  // coordinates from the world position
    kMaterialBlink = 8,      // blinking signal
    kMaterialFacade = 64,    // wall of a high-rise: the shader draws its windows, by night many of them are lit
    kMaterialLamp = 128,     // glows as strongly by day as by night
};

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
    Count,
};

std::vector<MaterialData> materialTable();

// Vertex colour of a material: the tint is linear, the shader squares what is stored.
inline Color tinted(Material m, const Vec3& tint = {1, 1, 1}) { return Color::linearTint(tint).withAlpha(std::uint8_t(m)); }

}  // namespace titan
