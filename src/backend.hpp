#pragma once
#include "renderer.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

namespace tc {
struct Backend {
    virtual ~Backend()=default;
    virtual void upload(const MeshData& mesh)=0;
    virtual DrawResult draw(const Frame& frame,const std::filesystem::path& capture)=0;
    virtual std::string gpuName() const=0;
    virtual bool rayTracing() const { return false; }
};
struct DeviceRequest {
    NativeWindow window{};
    std::filesystem::path root;
    int adapter=-1; // DXGI EnumAdapters1 index, -1 chooses default
    bool warp=false;
    bool lite=false;
    uint32_t luidLow{}, luidHigh{};
    bool rt=true;
#ifdef __APPLE__
    bool fullRT=false;
    bool measureDisplay=false;
#endif
};
// Screen-space passes between the scene and the display. Every backend owns
// the same images and runs the same list. See shaders/post.glsl.
namespace post {
struct Extent { uint32_t width,height; };
// The resolved scene, half-resolution sky visibility, six levels of bloom
// and the finished picture.
inline constexpr int Scene=0, Shade=1, Bloom=2, Display=Bloom+6, ImageCount=Display+1;
constexpr Extent extent(int image,Extent full) {
    const int halvings=image==Shade?1:image>=Bloom && image<Display?image-Bloom+1:0;
    const auto reduced=[&](uint32_t size) {return std::max(1u,(size+(1u<<halvings)-1)>>halvings);};
    return {reduced(full.width),reduced(full.height)};
}
// Widen adds to the image already in its target. Finish also reads the
// first bloom level and the sky visibility.
enum class Shader { Ambient, Bloom, Widen, Finish };
struct Params { Vec4 step,tune; };
struct Pass { Shader shader; int source,target; Params params; };
// The picture can be larger than the scene, and is scaled by the last pass.
inline auto passes(const Uniforms& s,Extent scene,Extent display) {
    std::array<Pass,2+2*(Display-Bloom-1)+1> list;
    auto next=list.begin();
    const auto add=[&](Shader shader,int source,int target,Vec4 tune) {
        const auto from=extent(source,scene),to=target==Display?display:extent(target,scene);
        *next++={shader,source,target,{{1.f/from.width,1.f/from.height,float(to.width),float(to.height)},tune}};
    };
    // The view axis and the screen-down axis are perpendicular.
    const float rise=std::max(.1f,s.eye.y);
    const bool studio=s.lens.w==0;
    add(Shader::Ambient,Scene,Shade,{2*s.viewport.z,-std::sqrt(std::max(0.f,1-rise*rise)),rise,0});
    add(Shader::Bloom,Scene,Bloom,{0,1,0,0});
    for(int i=Bloom;i+1<Display;++i) add(Shader::Bloom,i,i+1,{1,1,0,0});
    for(int i=Display-2;i>=Bloom;--i) add(Shader::Widen,i+1,i,{2,.66f,0,0});
    add(Shader::Finish,Scene,Display,{s.sun.w,studio?.75f:.95f,.075f,studio?.9f:.62f});
    return list;
}
}
void gpuLog(std::string_view message);
void savePng(const std::filesystem::path& path,unsigned width,unsigned height,unsigned char* bgra);
std::unique_ptr<Backend> makeD3D11(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeD3D12(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeMetal(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeGL(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeVulkan(const DeviceRequest&,const Atlas&);
} // namespace tc
