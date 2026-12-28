#pragma once
#include "renderer.hpp"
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
void gpuLog(std::string_view message);
void savePng(const std::filesystem::path& path,unsigned width,unsigned height,unsigned char* bgra);
std::unique_ptr<Backend> makeD3D11(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeD3D12(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeMetal(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeGL(const DeviceRequest&,const Atlas&);
std::unique_ptr<Backend> makeVulkan(const DeviceRequest&,const Atlas&);
} // namespace tc
