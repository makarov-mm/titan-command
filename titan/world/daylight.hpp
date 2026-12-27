// Lighting endpoints for the two harbor sky probes.
#pragma once
#include "core/math.hpp"

namespace titan {

struct Daylight {
    Vec3 sunlight;         // Direct sun or moon radiance.
    Vec4 fog;              // In-scattered color and extinction per meter.
    float clouds{};        // Additional cumulus cover.
    float night{};         // Night weight in the sky and local lights.
    Vec3 townGlow;         // Light from the terminal reflected off cloud cover.
    float droplets{};      // Fraction of color-neutral droplet scattering.
    float fogHeight{};     // Vertical extinction scale in meters.
    float shine{};         // Atmospheric glow around point lights.
};

Daylight harborSunset();
Daylight harborNight();

} // namespace titan
