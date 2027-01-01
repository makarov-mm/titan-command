#include <windows.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <wincodec.h>
#include <algorithm>
#include <cctype>
#include <string>
#include <fstream>
#include <format>
#include <sstream>
#include <vector>
#include "graphics.hpp"
#include "profile.hpp"

namespace tc {
namespace fs=std::filesystem;
using Microsoft::WRL::ComPtr;
namespace {
std::ofstream logFile;
ULONGLONG epoch;
fs::path pending;
bool booted{};
void ensure(bool ok,const char* msg) { if(!ok) throw std::runtime_error(msg); }
std::string utf8(const wchar_t* name) {
    std::string s(WideCharToMultiByte(CP_UTF8,0,name,-1,nullptr,0,nullptr,nullptr),'\0');
    if(!s.empty()) {WideCharToMultiByte(CP_UTF8,0,name,-1,s.data(),int(s.size()),nullptr,nullptr);s.pop_back();}
    return s;
}
struct Candidate {
    int index=-1;
    LUID luid{};
    bool conservative{};
    SIZE_T memory{};
};
std::vector<Candidate> enumerate() {
    gpuLog("DXGI: enumerating adapters before API initialization");
    ComPtr<IDXGIFactory1> factory;
    HRESULT hr=CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if(FAILED(hr)) {gpuLog(std::format("DXGI unavailable HRESULT={:08x}",unsigned(hr)));return {};}
    std::vector<Candidate> cards;
    for(UINT i=0;;i++) {
        ComPtr<IDXGIAdapter1> adapter;
        if(FAILED(factory->EnumAdapters1(i,&adapter))) break;
        DXGI_ADAPTER_DESC1 d{};
        if(FAILED(adapter->GetDesc1(&d))) continue;
        const auto label=utf8(d.Description);
        LARGE_INTEGER driver{};
        adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),&driver);
        const auto ver=driver.QuadPart;
        bool software=(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)!=0;
        auto cautious=compatibilityGpu(label,d.VendorId,d.DedicatedVideoMemory>>20);
        gpuLog(std::format("DXGI [{}] {} PCI {:04X}:{:04X} driver {}.{}.{}.{} dedicated {} MiB, shared {} MiB, {}",
             i,label,d.VendorId,d.DeviceId,(ver>>48)&65535,(ver>>32)&65535,(ver>>16)&65535,ver&65535,
             d.DedicatedVideoMemory>>20,d.SharedSystemMemory>>20,software?"software":cautious?"integrated or low memory (heuristic)":"performance"));
        if(!software) cards.push_back({int(i),d.AdapterLuid,cautious,d.DedicatedVideoMemory});
    }
    return cards;
}
void runtime(const wchar_t* module) {
    // Preload the system DLL before executing any delay-loaded entry point.
    if(!LoadLibraryExW(module,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32))
        throw std::runtime_error(utf8(module)+" unavailable, Win32 "+std::to_string(GetLastError()));
}
}
void gpuLog(std::string_view message) {
    if(logFile.is_open()) logFile<<'['<<(GetTickCount64()-epoch)<<" ms] "<<message<<std::endl;
}
void startLog(const fs::path& root,const fs::path& local,bool interactive) {
    epoch=GetTickCount64();
    std::error_code ec;
    fs::create_directories(local,ec);
    logFile.open(root/"TitanCommand.log",std::ios::trunc);
    if(!logFile) logFile.open(local/"TitanCommand.log",std::ios::trunc);
    if(interactive) pending=local/"graphics.pending";
    SYSTEMTIME now{};
    GetSystemTime(&now);
    DWORD build=0,bytes=sizeof(build);
    wchar_t number[40]{};
    bytes=sizeof(number);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber",
        RRF_RT_REG_SZ,nullptr,number,&bytes)==ERROR_SUCCESS) build=_wtoi(number);
    gpuLog(std::format("Titan Command 0.15.0 Win64 | {}-{:02}-{:02} {:02}:{:02}:{:02} UTC | Windows build {} | MSVC {} | {}",
        now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,build,_MSC_FULL_VER,
        "Universal Vulkan 1.3, D3D11, D3D12, OpenGL 4.3"
    ));
}
std::string apiName(Api api) {
    constexpr const char* names[]={"Auto","Vulkan","DX11","DX12","OpenGL","Safe","WARP","Metal"};
    return names[int(api)];
}
void applyPreset(Graphics& cfg,int preset) {
    // IDs 0, 1 and 2 are also written by the 0.10 profile format.
    constexpr Api modes[]{Api::Auto,Api::Safe,Api::Safe,Api::Vulkan,Api::DX12,Api::OpenGL,Api::Warp};
    static_assert(std::size(modes)==graphicsCount);
    cfg.api=modes[std::clamp(preset,0,graphicsCount-1)];
    cfg.lite=preset==2;
}
bool dxgiDeviceLost(long hr) {
    return hr==DXGI_ERROR_DEVICE_REMOVED || hr==DXGI_ERROR_DEVICE_RESET ||
           hr==DXGI_ERROR_DEVICE_HUNG || hr==DXGI_ERROR_DRIVER_INTERNAL_ERROR;
}
bool compatibilityGpu(std::string name,unsigned vendor,size_t localMiB) {
    for(char& c:name) c=char(std::tolower(static_cast<unsigned char>(c)));
    const auto has=[&](const char* text){return name.find(text)!=std::string::npos;};
    return localMiB<2048 || has("vega 3") || has("vega3") || has("610m") || has("radeon(tm) graphics") ||
        (vendor==0x8086 && !has("arc")) || has("intel uhd") || has("iris xe");
}
std::vector<Api> sequence(Api api,bool weak) {
    if(api==Api::Safe || (api==Api::Auto && weak)) return {Api::DX11,Api::Warp};
    if(api==Api::Auto) return {Api::Vulkan,Api::DX11,Api::Warp};
    return {api};
}
std::vector<Graphics> candidates(Graphics request) {
    gpuLog(std::format("Requested: {} adapter={} lite={} RT={}",apiName(request.api),request.adapter,request.lite,request.rt));
    const auto cards=enumerate();
    if(request.api==Api::Warp && request.adapter>=0) throw std::runtime_error("WARP has no hardware adapter index.");
    if(request.api==Api::OpenGL && request.adapter>=0) throw std::runtime_error("OpenGL adapter selection is controlled by Windows.");
    auto best=cards.end();
    for(auto it=cards.begin();it!=cards.end();++it) {
        if(request.adapter>=0 && request.adapter!=it->index) continue;
        if(best==cards.end() || (best->conservative && !it->conservative) ||
          (best->conservative==it->conservative && best->memory<it->memory)) best=it;
    }
    if(request.adapter>=0 && best==cards.end()) throw std::runtime_error("No hardware adapter with requested DXGI index.");
    if(best!=cards.end() && request.api!=Api::OpenGL) {
        request.adapter=best->index;
        request.luidLow=best->luid.LowPart;request.luidHigh=uint32_t(best->luid.HighPart);
    }
    bool weak=best==cards.end() || best->conservative || request.lite;
    if(weak) gpuLog("Conservative selection: integrated/unknown adapter, low memory or Lite request");
    if(!pending.empty() && request.api==Api::Auto) {
        std::string previous;
        std::ifstream(pending)>>previous;
        if(previous=="Vulkan" || previous=="OpenGL" || previous=="DX12") {
            weak=true;
            gpuLog("Previous startup did not reach a frame. Bypassing advanced APIs");
        }
        if(previous=="DX11") {
            request.api=Api::Warp;
            gpuLog("Previous DX11 startup did not reach a frame. Trying WARP");
        }
    }
    std::vector<Graphics> list;
    for(Api api:sequence(request.api,weak)) {
        auto cfg=request;
        cfg.api=api;
        cfg.rt=request.rt && (api==Api::Vulkan || api==Api::DX12) && !cfg.lite;
        if(api==Api::Warp) cfg.adapter=-1;
        list.push_back(cfg);
    }
    return list;
}
void startAttempt(Graphics cfg) {
    if(!pending.empty()) std::ofstream(pending)<<apiName(cfg.api)<<std::endl;
    gpuLog(std::format("Starting {} adapter={} {}",apiName(cfg.api),cfg.adapter,cfg.api==Api::Warp?"software":"hardware request"));
}
bool hasFrame() {return booted;}
void clearPending() {
    std::error_code ec;
    if(!pending.empty()) fs::remove(pending,ec);
}
void savePng(const fs::path& path, UINT w, UINT h, BYTE* data) {
    using Microsoft::WRL::ComPtr;
    auto ok=[](HRESULT r){ ensure(SUCCEEDED(r),"Could not write PNG capture."); };
    ComPtr<IWICImagingFactory> factory;
    ok(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    ComPtr<IWICStream> stream;
    ok(factory->CreateStream(&stream));
    ok(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;
    ok(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
    ok(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    ok(encoder->CreateNewFrame(&frame,nullptr));
    ok(frame->Initialize(nullptr));
    ok(frame->SetSize(w,h));
    WICPixelFormatGUID fmt=GUID_WICPixelFormat24bppBGR;
    ok(frame->SetPixelFormat(&fmt));
    ensure(IsEqualGUID(fmt,GUID_WICPixelFormat24bppBGR),"The PNG encoder needs a different pixel format.");
    // HUD coverage is not transparency. Drop that channel without writing
    // back to mapped GPU memory or allocating a second full-size image.
    std::vector<BYTE> row(size_t(w)*3);
    for(UINT y=0;y<h;++y) {
        const auto* src=data+size_t(y)*w*4;
        for(UINT x=0;x<w;++x) std::copy_n(src+x*4,3,row.data()+x*3);
        ok(frame->WritePixels(1,w*3,w*3,row.data()));
    }
    ok(frame->Commit());
    ok(encoder->Commit());
}
Renderer::Renderer(HWND window,const fs::path& root,const Atlas& atlas,Graphics cfg) {
    recreate(window,root,atlas,cfg);
}
void Renderer::recreate(HWND window,const fs::path& root,const Atlas& atlas,Graphics cfg) {
    // Flip-model swapchains must release their window before a replacement
    // can claim it. Keep the Renderer address and the boot success marker.
    backend.reset();
    first=true;
    lost=false;
    const DeviceRequest request{window,root,cfg.adapter,cfg.api==Api::Warp,cfg.lite,cfg.luidLow,cfg.luidHigh,cfg.rt};
    switch(cfg.api) {
    case Api::Auto:
    case Api::Vulkan: runtime(L"vulkan-1.dll");backend=makeVulkan(request,atlas);break;
    case Api::DX12: runtime(L"d3d12.dll");backend=makeD3D12(request,atlas);break;
    case Api::OpenGL:runtime(L"opengl32.dll");backend=makeGL(request,atlas);break;
    case Api::DX11: case Api::Warp: default:backend=makeD3D11(request,atlas);break;
    }
    gpuLog("Graphics ready: "+backend->gpuName());
}
Renderer::~Renderer()=default;
void Renderer::upload(const MeshData& mesh) {
    if(lost) return;
    gpuLog(std::format("Uploading {} vertices, {} triangles, {:.1f} MiB",
        mesh.vertices.size(),mesh.indices.size()/3,(mesh.vertices.size()*sizeof(titan::Vertex)+mesh.indices.size()*4)/1048576.));
    try {backend->upload(mesh);}
    catch(const DeviceLost& e) {
        // Map changes can happen inside the window procedure. Finish the
        // change, then rebuild the latest scene at the next draw boundary.
        if(!hasFrame()) throw;
        gpuLog(e.what());
        lost=true;
        return;
    }
    gpuLog("Scene upload complete");
}
DrawResult Renderer::draw(const Frame& f,const fs::path& path) {
    if(lost) throw DeviceLost("Device lost during scene upload");
    if(first) gpuLog(std::format("First draw: {} objects, output {}x{}, overlay {} vertices",
        f.draws.size(),int(f.scene.viewport.x),int(f.scene.viewport.y),f.overlay.size()));
    const auto result=backend->draw(f,path);
    if(first && result==DrawResult::Presented) {
        first=false;
        gpuLog(backend->rayTracing()?"Ray tracing active":"Raster rendering active");
        booted=true;
        clearPending();
        gpuLog((path.empty()?"First frame presented: ":"First frame captured: ")+gpuName());
    }
    return result;
}
bool Renderer::rayTracing() const { return backend->rayTracing(); }
std::string Renderer::gpuName() const { return backend->gpuName(); }
} // namespace tc
