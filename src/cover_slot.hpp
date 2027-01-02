#pragma once

// Free strip between the HUD glyphs, radar charts and sidebar enamel.
namespace tc::coverArt {
inline constexpr int left=3136,top=476,width=620,height=440;
// A single atlas upload for the wordmark and eight nine-slice pressings.
constexpr int titleH=196, keyW=308, keyH=60;
enum Finish { Steel, Lit, Latched, Down, Locked, Light, LightHot, LightDown };
static_assert(2*keyW<=width && titleH+4*keyH<=height);
}
