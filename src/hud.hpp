#pragma once
#include "renderer.hpp"
#include <string_view>

namespace tc {
using Ink=uint32_t;
constexpr Ink rgb(uint32_t hex,int a=255) {
    return (hex >> 16) | (hex & 0x00ff00u) | ((hex & 255)<<16) | (uint32_t(a)<<24);
}
constexpr Ink alpha(Ink c,float a) { return (c&0xffffffu) | (uint32_t(saturate(a)*255)<<24); }
constexpr Ink ice=rgb(0xa8d3df), red=rgb(0xf0644f), gold=rgb(0xf0b04a), white=rgb(0xf0f2f2), dim=rgb(0x9aa4aa);
inline constexpr Ink palette[]={rgb(0x55a9ff),red,rgb(0x5cdd89),rgb(0xffdb44),
                                rgb(0xb891ff),rgb(0xff913d),rgb(0x42ebed),rgb(0xff7ac1)};
constexpr Ink faction(int color) { return color>=0 && color<int(std::size(palette))?palette[color]:gold; }
struct Rect {
    float x,y,w,h;
    bool contains(Vec2 p) const { return p.x>=x && p.x<=x+w && p.y>=y && p.y<=y+h; }
};
// An orthographic view of the XZ plane in the camera's current orientation.
// The same transform drives the texture, tactical symbols, viewport and clicks.
struct RadarProjection {
    Vec2 center,east,south;
    RadarProjection(const Camera& camera,Rect bounds);
    Vec2 direction(Vec3 v) const { return east*v.x+south*v.z; }
    Vec2 project(Vec3 p) const { return center+direction(p); }
    Vec3 unproject(Vec2 p) const;
    bool contains(Vec2 p) const;
    std::vector<Vec2> footprint(const Camera& camera) const;
};
struct Hud {
    struct Glyph { float x,y,w,h,advance; };
    static constexpr int maxGlyphs = 328;
    Glyph glyphs[2][maxGlyphs]{};
    Atlas makeAtlas(const std::filesystem::path& folder);
    static Rect radarUV(Arena arena);
    void radarImage(const RadarProjection& projection,Arena arena);
    std::vector<OverlayVertex>* vertices{};
    void tri(Vec2 a,Vec2 b,Vec2 c,Ink ink);
    void line(Vec2 a,Vec2 b,float width,Ink ink);
    void circle(Vec2 p,float radius,Ink ink);
    void ring(Vec2 p,float radius,float width,Ink ink,float progress=1);
    void rect(Rect r,Ink ink);
    void gradient(Rect r,Ink start,Ink end,bool horizontal=false);
    void enamel(Rect r,float scale);
    void plate(Rect r,Ink top,Ink bottom,float cut);
    void outline(Rect r,Ink ink,float width=1);
    void image(Rect r,Rect uv,Ink ink);
    void text(float x,float y,float size,std::string_view s,Ink ink=white,float align=0,bool bold=true,float tracking=0);
    float measure(float size,std::string_view s,bool bold=true,float tracking=0) const;
    static bool supports(std::string_view text);
    void radarFog(const RadarProjection& projection,const Battle& battle);
    void portrait(Rect r,Role role,Design design={},bool locked=false);
    void portrait(Rect r,Structure type,bool locked=false);
    void wrench(Vec2 head,float scale,Ink ink);
    void roleIcon(int role, Vec2 center, float size, Ink ink);
    void buildingIcon(int index, Vec2 center, float size, Ink ink);
};
} // namespace tc
