#pragma once
#include "camera.hpp"
#include "battle.hpp"
#include "world/world.hpp"
#include <filesystem>
#include <memory>
#include <vector>

#ifdef _WIN32
struct HWND__;
using NativeWindow=HWND__*;
#else
using NativeWindow=void*; // NSView, borrowed for the renderer lifetime
#endif
namespace tc {
inline constexpr int groundTiles=64;
inline constexpr float groundTileSize=2.f*kLimit/groundTiles;
inline constexpr int shadowSize=3072;
// Linear colors for the selected livery of each player. Keep in sync with common.glsl.
struct Paint { Vec4 hull, stripe, lamp; };
static_assert(maxPlayers == 8 && sizeof(Paint) == 48);
struct Uniforms {
    Mat4 view, light;
    Vec4 eye, sun; // eye.w is elapsed simulation time, sun.w is arena index
    Vec4 viewport; // width, height, metres per pixel, construction overlay
    Vec4 grid; // map radius, tile size, tiles per axis, shadow scale
    Vec4 lens; // focus position, inverse eye distance (zero for a parallel view)
    Vec4 relays[drillCount]; // x, z, owner, capture radius
    Paint paint[maxPlayers];
    Vec4 reconnaissance; // sight records offset and grid dimension
    Vec4 weather; // cloud cover, sunlight, settled snow and soil saturation
    Vec4 front; // cloud travel XZ, rainfall and snowfall
};
struct Draw {
    MeshRange mesh;
    Mat4 model;
    Vec4 params; // object kind, damage flash, owner, appearance flags
    bool shadow = true;
};
struct OverlayVertex {
    Vec2 position;
    Vec2 uv;
    uint32_t color;
};
struct Atlas {
    static constexpr int width = 4096, height = 2048;
    std::vector<uint32_t> pixels;
};
struct Frame {
    Uniforms scene{};
    std::vector<Draw> draws;
    std::vector<Vec4> ground; // per-tile spans, then a variable number of ground marks
    std::vector<OverlayVertex> overlay;
};

enum class DrawResult { Presented, Skipped, CaptureFailed };

enum class Api { Auto, Vulkan, DX11, DX12, OpenGL, Safe, Warp, Metal };
struct Graphics {
    Api api=Api::Auto;
    int adapter=-1;
    bool lite=false;
    uint32_t luidLow{},luidHigh{};
    bool rt=true;
#ifdef __APPLE__
    bool fullRT=false;
    bool measureDisplay=false;
#endif
};
struct Backend;
class Renderer {
    std::unique_ptr<Backend> backend;
    bool first=true;
public:
    Renderer(NativeWindow window, const std::filesystem::path& folder, const Atlas& atlas, Graphics choice={});
    ~Renderer();
    void upload(const MeshData& mesh);
    // Without a window the same pipelines render to an offscreen color attachment.
    DrawResult draw(const Frame& frame, const std::filesystem::path& capture = {});
    std::string gpuName() const;
    bool rayTracing() const;
};
}
