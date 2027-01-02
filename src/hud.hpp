#pragma once
#include "renderer.hpp"
#include "arena/terrain.hpp"
#include <string_view>

namespace tc {
using Ink=uint32_t;
constexpr Ink rgb(uint32_t hex,int a=255) {
    return (hex >> 16) | (hex & 0x00ff00u) | ((hex & 255)<<16) | (uint32_t(a)<<24);
}
constexpr Ink alpha(Ink c,float a) { return (c&0xffffffu) | (uint32_t(saturate(a)*255)<<24); }
constexpr Ink ice=rgb(0xa8d3df), red=rgb(0xf0644f), gold=rgb(0xf0b04a), white=rgb(0xf0f2f2), dim=rgb(0x9aa4aa);
// The same finish tokens drive beveled controls and their matching icon cutouts.
namespace chrome {
constexpr Ink panel=rgb(0x10161b,249),border=rgb(0x39464e),well=rgb(0x0b1115);
constexpr Ink selected=rgb(0x435f70),disabled=rgb(0x1b2329),muted=rgb(0x83919a);
constexpr Ink hint=rgb(0xc3dce8);
constexpr Ink button(bool hot) {return hot?rgb(0x3c505d):rgb(0x29343c);}
constexpr Ink primary(bool hot) {return hot?white:hint;}
}
inline constexpr Ink palette[]={rgb(0x55a9ff),red,rgb(0x5cdd89),rgb(0xffdb44),
                                rgb(0xb891ff),rgb(0xff913d),rgb(0x42ebed),rgb(0xff7ac1)};
constexpr Ink faction(int color) { return color>=0 && color<int(std::size(palette))?palette[color]:chrome::hint; }
struct Rect {
    float x,y,w,h;
    bool contains(Vec2 p) const { return p.x>=x && p.x<=x+w && p.y>=y && p.y<=y+h; }
};
// An orthographic view of the XZ plane in the camera's current orientation.
// The same transform drives the texture, tactical symbols, viewport and clicks.
struct RadarProjection {
    Vec2 center,east,south;
    float extent;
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
    Atlas makeAtlas();
    static Rect radarUV(Arena arena);
    static Rect terrainUV(Arena arena);
    void radarImage(const RadarProjection& projection,Arena arena,bool relief=false);
    void terrainMarks(Vec2 center,Vec2 east,Vec2 south,float extent,const std::vector<titan::TerrainStamp>& stamps,bool houses=true);
    std::vector<OverlayVertex>* vertices{};
    void tri(Vec2 a,Vec2 b,Vec2 c,Ink ink);
    void line(Vec2 a,Vec2 b,float width,Ink ink);
    void arrow(Rect box,bool right,Ink ink,bool page=false);
    void circle(Vec2 p,float radius,Ink ink);
    void ring(Vec2 p,float radius,float width,Ink ink,float progress=1);
    void rect(Rect r,Ink ink);
    void enamel(Rect r,float scale);
    void wordmark(Rect r);
    // Hit rectangles stay fixed while the face and its contents travel.
    float uiScale=1;
    Vec2 pointer{-1,-1}, contact{-1,-1};
    bool collectControls=false;
    std::vector<Rect> controls;
    Rect travel{};
    size_t faceStart{};
    void control(Rect r,Ink finish);
    void panel(Rect r);
    void recess(Rect r,Ink color=chrome::well);
    void settle();
    bool down(Rect r) const {return r.contains(contact) && r.contains(pointer);}
    void masthead(Vec2 position,float scale,Ink ink);
    void outline(Rect r,Ink ink,float width=1);
    void image(Rect r,Rect uv,Ink ink);
    void text(float x,float y,float size,std::string_view s,Ink ink=white,float align=0,bool bold=true,float tracking=0);
    void outlinedText(float x,float y,float size,std::string_view value,Ink color,bool bold,float radius);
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
