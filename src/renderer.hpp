#pragma once
#include "camera.hpp"
#include "battle.hpp"
#include "world/world.hpp"
#include <cstddef>
#include <filesystem>
#include <memory>
#include <stdexcept>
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
// A moving point light. Explosions, fires and muzzle flashes compete for a
// fixed number of slots, see illuminate() in effects.cpp. The strongest come
// first, so slower devices light the scene with fewer of them.
inline constexpr int lampCount=16;
inline constexpr float reducedLamps=6;
struct PointLight {
    Vec4 place; // position, reach in metres
    Vec4 color; // linear radiance, falloff
};
struct Uniforms {
    Mat4 view, light;
    Vec4 eye, sun; // eye.w is elapsed simulation time, sun.w is arena index
    Vec4 viewport; // width, height, metres per pixel, construction overlay
    Vec4 grid; // map radius, tile size, tiles per axis, shadow scale
    Vec4 lens; // focus position, inverse eye distance (zero for a parallel view)
    Vec4 relays[drillCount]; // x, z, owner, capture radius
    Paint paint[maxPlayers];
    Vec4 reconnaissance; // sight records offset, grid dimension, wind velocity XZ
    Vec4 weather; // cloud cover, sunlight, settled snow and soil saturation
    Vec4 front; // cloud travel XZ, rainfall and snowfall
    Vec4 limits; // active lamps, DX shadow texel size, shadows disabled, scene reflections disabled
    PointLight lamps[lampCount];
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
// World-space effects, drawn after the opaque scene against its depth buffer.
// Colors premultiply their coverage, so light and smoke share one draw.
enum class Sprite { Glow, Gas, Streak, Ring, Jet, Chip };
struct SpriteVertex {
    Vec3 position;  // normalized device coordinates, reversed depth
    Vec2 uv;
    uint32_t color; // squared to linear in the shader, opacity in alpha
    float gain;     // radiance of a light source, or the heat of a gas
    float kind;     // Sprite, with a random phase in the fraction
};
static_assert(sizeof(SpriteVertex)==32);
// One world-space record replaces six projected vertices on every backend.
// The vertex shader reconstructs each quad in the original blending order.
enum class ParticleShape : uint32_t { Billboard, Ribbon, Ring, Spark, Exhaust };
struct Particle {
    Vec4 start, end, extra;
    uint32_t color;
    float gain, kind;
    ParticleShape shape;
};
static_assert(sizeof(Particle)==64 && offsetof(Particle,color)==48);
struct Atlas {
    static constexpr int width = 4096, height = 2560;
    static constexpr int portraitsY = 1536, portraitTile = 128;
    std::vector<uint32_t> pixels;
};
struct BenchmarkSample;
struct Frame {
    Uniforms scene{};
    std::vector<Draw> draws;
    std::vector<Vec4> ground; // per-tile spans, then a variable number of ground marks
    std::vector<SpriteVertex> sprites;
    bool gpuParticles=false;
    bool testingQuality=false;
    int minimumScale=60;
    std::vector<Particle> particles;
    std::vector<OverlayVertex> overlay;
#ifdef _WIN32
    // Borrowed only for one benchmark draw. Nothing is sampled in normal play.
    BenchmarkSample* benchmarkSample{};
#endif
};

enum class DrawResult { Presented, Skipped, CaptureFailed };
struct DeviceLost : std::runtime_error { using std::runtime_error::runtime_error; };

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
    bool lost=false;
public:
    Renderer(NativeWindow window, const std::filesystem::path& folder, const Atlas& atlas, Graphics choice={});
    void recreate(NativeWindow window, const std::filesystem::path& folder, const Atlas& atlas, Graphics choice);
    ~Renderer();
    void upload(const MeshData& mesh);
    // Without a window the same pipelines render to an offscreen color attachment.
    DrawResult draw(const Frame& frame, const std::filesystem::path& capture = {});
    std::string gpuName() const;
    bool rayTracing() const;
};
}
