#pragma once
#include "renderer.hpp"
#include <string_view>

namespace tc {
using Ink=uint32_t;
constexpr Ink rgb(uint32_t hex,int a=255) {
    return (hex >> 16) | (hex & 0x00ff00u) | ((hex & 255)<<16) | (uint32_t(a)<<24);
}
constexpr Ink alpha(Ink c,float a) { return (c&0xffffffu) | (uint32_t(saturate(a)*255)<<24); }
constexpr Ink ice=rgb(0x5dedff), red=rgb(0xff6759), gold=rgb(0xfac369), white=rgb(0xf1f8fa), dim=rgb(0x9ab3bf);
constexpr Ink faction(int team) { return team==0?ice:team==1?red:gold; }
struct Rect {
    float x,y,w,h;
    bool contains(Vec2 p) const { return p.x>=x && p.x<=x+w && p.y>=y && p.y<=y+h; }
};
struct Hud {
    struct Glyph { float x,y,w,h,advance; };
    static constexpr int maxGlyphs = 328;
    Glyph glyphs[2][maxGlyphs]{};
    Atlas makeAtlas(const std::filesystem::path& folder);
    static Rect radarUV(Arena arena);
    std::vector<OverlayVertex>* vertices{};
    void tri(Vec2 a,Vec2 b,Vec2 c,Ink ink);
    void line(Vec2 a,Vec2 b,float width,Ink ink);
    void circle(Vec2 p,float radius,Ink ink);
    void ring(Vec2 p,float radius,float width,Ink ink,float progress=1);
    void rect(Rect r,Ink ink);
    void outline(Rect r,Ink ink,float width=1);
    void image(Rect r,Rect uv,Ink ink);
    void text(float x,float y,float size,std::string_view s,Ink ink=white,float align=0,bool bold=true,float tracking=0);
    float measure(float size,std::string_view s,bool bold=true,float tracking=0) const;
    static bool supports(std::string_view text);
    void roleIcon(int role, Vec2 center, float size, Ink ink);
    void buildingIcon(int index, Vec2 center, float size, Ink ink);
};
} // namespace tc
