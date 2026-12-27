#pragma once
#include "camera.hpp"
#include "world/world.hpp"
#include <filesystem>
#include <memory>
#include <vector>

struct HWND__;
namespace tc {
struct Uniforms {
    Mat4 view, light;
    Vec4 eye, sun; // eye.w is elapsed simulation time, sun.w is arena index
    Vec4 viewport; // width, height, metres per pixel, construction overlay
    Vec4 relays[3]; // x, z, owner, capture radius
};
struct Draw {
    MeshRange mesh;
    Mat4 model;
    Vec4 params; // object kind, damage flash, team, reserved
    bool shadow = true;
};
struct OverlayVertex {
    Vec2 position;
    Vec2 uv;
    uint32_t color;
};
struct Atlas {
    static constexpr int width = 4096, height = 1024;
    std::vector<uint32_t> pixels;
};
struct Frame {
    Uniforms scene{};
    std::vector<Draw> draws;
    std::vector<Vec4> ground; // per-tile spans, then a variable number of ground marks
    std::vector<OverlayVertex> overlay;
};

class Renderer {
    struct Impl;
    std::unique_ptr<Impl> vk;
public:
    Renderer(HWND__* window, const std::filesystem::path& folder, const Atlas& atlas);
    ~Renderer();
    void upload(const MeshData& mesh);
    // Without a window the same pipelines render to an offscreen color attachment.
    void draw(const Frame& frame, const std::filesystem::path& capture = {});
    std::string gpuName() const;
};
}
