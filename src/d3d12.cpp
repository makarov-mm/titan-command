// Native Direct3D 12 path. D3D11 shares the compiled HLSL and mesh format,
// but no device, context, presentation surface or resource allocator.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <initializer_list>
#include <stdexcept>
#include "graphics.hpp"
#include "adaptive.hpp"
#include "benchmark.hpp"
#include "dxshaders.hpp"
#include <unordered_map>
#ifdef TC_DXR_SHADERS
namespace tc::dx {
#include "tc_dxrVS.inc"
#include "tc_dxrPS.inc"
}
#endif

namespace tc {
namespace {
using Microsoft::WRL::ComPtr;
using Resource=ComPtr<ID3D12Resource>;
using Heap=ComPtr<ID3D12DescriptorHeap>;
constexpr UINT buffered=2;
constexpr DXGI_FORMAT rgba=DXGI_FORMAT_R8G8B8A8_UNORM, depthFormat=DXGI_FORMAT_D32_FLOAT;
constexpr DXGI_FORMAT radiance=DXGI_FORMAT_R16G16B16A16_FLOAT, coverage=DXGI_FORMAT_R8G8_UNORM;
constexpr auto sampled=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
constexpr auto renderTarget=D3D12_RESOURCE_STATE_RENDER_TARGET;

void check(HRESULT hr,const char* op,bool removed=false) {
    if(SUCCEEDED(hr)) return;
    const auto error=std::format("DX12: {} failed (HRESULT 0x{:08X})",op,unsigned(hr));
    if(removed || dxgiDeviceLost(hr)) throw DeviceLost(error);
    throw std::runtime_error(error);
}
template<class... Args>
void log12(std::format_string<Args...> fmt,Args&&... args) {
    gpuLog("DX12: "+std::format(fmt,std::forward<Args>(args)...));
}
struct Event {
    HANDLE value{};
    ~Event() { if(value) CloseHandle(value); }
};
enum Pass { Shadow, WorldPass, RayPass, EffectPass, AmbientPass, BloomPass, WidenPass, FinishPass,
            ResamplePass, HudPass, PassCount };
static_assert(sizeof(OverlayVertex)==20 && sizeof(Vertex)==32);

struct SceneTargets {
    Resource shadow,depth,msaa;
    std::array<Resource,post::Display> images;
};
struct Flight {
    ComPtr<ID3D12CommandAllocator> commands;
    UINT64 ticket{};
    Resource uniforms,marks,ui,sprites,instances;
    Resource timing;
    bool timed{};
    SceneTargets retired;
};
// Keep a second set of scene descriptors for the previous submission when
// changing internal resolution. The HUD, materials and mark buffers persist.
enum Texture : UINT { Icons, Finish, Ground0, ShadowMap=Ground0+buffered, Image0 };
constexpr UINT bankSize=1+post::Display;
// Color views: the swapchain, the multisampled scene and interface, images.
enum View : UINT { SceneView=buffered, InterfaceView, ImageView0 };
struct Dx12 final : Backend {
    HWND window{};
    bool lite{},full{},presented{},uma{},tracing{};
    UINT samples=1,sceneSamples=1,bank{};
    AdaptiveResolution adaptive;
    ComPtr<ID3D12QueryHeap> timestamps;
    UINT64 frequency{};
    bool adjusting{};
#ifdef TC_DXR_SHADERS
    ComPtr<ID3D12Device5> rtDevice;
    ComPtr<ID3D12GraphicsCommandList4> rtList;
    struct RayScene {
        std::unordered_map<UINT64,D3D12_GPU_VIRTUAL_ADDRESS> meshes;
        std::vector<Resource> pages;
        UINT64 bytes{},next{},free{};
        struct Slot { Resource tlas,scratch,instances,materials; };
        std::array<Slot,buffered> frame;
    } rays;
    bool supportsQueries();
    Resource accelerationMemory(UINT64 size,bool scratch);
    bool buildScene(const Frame& frame,UINT flight);
#endif
    UINT width{},height{},sceneW{},sceneH{},shadowDim{};
    UINT64 submitted{},frameIndex{};
    std::string name;
    Event ready;
    ComPtr<IDXGIFactory4> factory;
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<IDXGISwapChain3> swap;
    ComPtr<ID3D12RootSignature> root;
    std::array<ComPtr<ID3D12PipelineState>,PassCount> pipelines;
    Heap rtv,dsv,srv;
    std::array<Flight,buffered> frames;
    std::array<Resource,buffered> output;
    SceneTargets targets;
    Resource atlas,finishMap,display,geometry;
    InstanceBatches batches;
    D3D12_VERTEX_BUFFER_VIEW vertices{};
    D3D12_INDEX_BUFFER_VIEW indices{};

    ~Dx12() override;
    void init(const DeviceRequest& request,const Atlas& image);
    void upload(const MeshData& mesh) override;
    DrawResult draw(const Frame& frame,const std::filesystem::path& path) override;
    bool rayTracing() const override {return tracing;}
    std::string gpuName() const override {
        const auto mode=tracing?"DX12 RT":"DX12 raster";
        if(!sceneW) return std::string(mode)+" | "+name;
        return std::format("{} | {} | {}x{}",mode,name,sceneW,sceneH);
    }
    void wait(UINT64 ticket);
    void drain();
    void begin(Flight& f);
    UINT64 execute();
    void barrier(const Resource& resource,D3D12_RESOURCE_STATES before,D3D12_RESOURCE_STATES after);
    Heap descriptors(D3D12_DESCRIPTOR_HEAP_TYPE type,UINT count);
    D3D12_CPU_DESCRIPTOR_HANDLE cpu(const Heap& heap,UINT index) const;
    void bind(UINT slot,UINT index);
    void buildPipelines();
    Resource allocate(const D3D12_RESOURCE_DESC& desc,D3D12_RESOURCE_STATES state,
                      D3D12_HEAP_TYPE type,const D3D12_CLEAR_VALUE* clear=nullptr);
    Resource buffer(UINT64 size,D3D12_HEAP_TYPE type);
    Resource surface(UINT w,UINT h,DXGI_FORMAT format,D3D12_RESOURCE_STATES state,UINT samples=1);
    void copyTextures(const Atlas& image);
    void startTiming();
    void adjust(UINT flight,bool testing,int minimum);
    void sceneTargets(UINT w,UINT h,UINT sun,Flight* previous=nullptr);
    void resize(UINT w,UINT h);
    void viewport(UINT w,UINT h);
    void populate(const Frame& frame,UINT flight);
    void models(const Flight& flight,Pass pass);
    void screenPass(Pass pass,UINT view,post::Extent size,const post::Params& params,std::initializer_list<int> sources);
    void postprocess(const Frame& frame);
    void report();
};

void Dx12::wait(UINT64 ticket) {
    if(!ticket) return;
    if(fence->GetCompletedValue()<ticket) {
        check(fence->SetEventOnCompletion(ticket,ready.value),"fence event");
        DWORD status=WaitForSingleObject(ready.value,15000);
        if(status!=WAIT_OBJECT_0) {
            const auto error=status==WAIT_FAILED ? HRESULT_FROM_WIN32(GetLastError()) : DXGI_ERROR_WAIT_TIMEOUT;
            check(device->GetDeviceRemovedReason(),"device during fence wait",true);
            check(error,"fence wait");
        }
    }
    if(fence->GetCompletedValue()==UINT64_MAX) {
        check(device->GetDeviceRemovedReason(),"removed device",true);
        throw DeviceLost("DX12 fence signaled device removal");
    }
}
void Dx12::drain() {
    // Present enqueues work on the direct queue after the render fence.
    // Wait for that work too before invalidating swapchain resources.
    if(swap) {
        check(queue->Signal(fence.Get(),submitted+1),"swapchain drain");
        ++submitted;
    }
    wait(submitted);
}
Dx12::~Dx12() {
    if(!device || FAILED(device->GetDeviceRemovedReason())) return;
    try { drain(); } catch(...) { /* Device loss also retires submitted work. */ }
}
void Dx12::begin(Flight& f) {
    wait(f.ticket);
    f.retired={};
    check(f.commands->Reset(),"reset command allocator");
    check(list->Reset(f.commands.Get(),nullptr),"reset command list");
}
UINT64 Dx12::execute() {
    check(list->Close(),"close command list");
    ID3D12CommandList* batch[]={list.Get()};
    queue->ExecuteCommandLists(1,batch);
    check(queue->Signal(fence.Get(),submitted+1),"signal queue fence");
    return ++submitted;
}
void Dx12::barrier(const Resource& resource,D3D12_RESOURCE_STATES before,D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition={resource.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,before,after};
    list->ResourceBarrier(1,&b);
}
Heap Dx12::descriptors(D3D12_DESCRIPTOR_HEAP_TYPE type,UINT count) {
    Heap result;
    const auto flags=type==D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV?
        D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE:D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    D3D12_DESCRIPTOR_HEAP_DESC desc{type,count,flags,0};
    check(device->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&result)),"create descriptor heap");
    return result;
}
D3D12_CPU_DESCRIPTOR_HANDLE Dx12::cpu(const Heap& heap,UINT index) const {
    auto h=heap->GetCPUDescriptorHandleForHeapStart();
    h.ptr+=SIZE_T(index)*device->GetDescriptorHandleIncrementSize(heap->GetDesc().Type);
    return h;
}
void Dx12::bind(UINT slot,UINT index) {
    if(index>=ShadowMap) index+=bank;
    auto h=srv->GetGPUDescriptorHandleForHeapStart();
    h.ptr+=UINT64(index)*device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    list->SetGraphicsRootDescriptorTable(2+slot,h);
}

Resource Dx12::allocate(const D3D12_RESOURCE_DESC& desc,D3D12_RESOURCE_STATES state,
                        D3D12_HEAP_TYPE type,const D3D12_CLEAR_VALUE* clear) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type=type;
    heap.CreationNodeMask=heap.VisibleNodeMask=1;
    Resource result;
    check(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,state,clear,
                                         IID_PPV_ARGS(&result)),"allocate committed resource");
    return result;
}
Resource Dx12::buffer(UINT64 size,D3D12_HEAP_TYPE type) {
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_BUFFER,0,size,1,1,1,DXGI_FORMAT_UNKNOWN,
                             {1,0},D3D12_TEXTURE_LAYOUT_ROW_MAJOR,D3D12_RESOURCE_FLAG_NONE};
    // The direct queue promotes a COMMON default buffer on its first
    // copy or indexed draw. UPLOAD and READBACK require fixed states.
    auto state=D3D12_RESOURCE_STATE_COMMON;
    if(type==D3D12_HEAP_TYPE_UPLOAD) state=D3D12_RESOURCE_STATE_GENERIC_READ;
    if(type==D3D12_HEAP_TYPE_READBACK) state=D3D12_RESOURCE_STATE_COPY_DEST;
    return allocate(desc,state,type);
}
Resource Dx12::surface(UINT w,UINT h,DXGI_FORMAT format,D3D12_RESOURCE_STATES state,UINT count) {
    const bool z=format==depthFormat || format==DXGI_FORMAT_R32_TYPELESS;
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,w,h,1,1,format,{count,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,z?D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL:D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    D3D12_CLEAR_VALUE clear{};
    // Black, and with reversed depth also the far plane.
    clear.Format=z?depthFormat:format;
    return allocate(desc,state,D3D12_HEAP_TYPE_DEFAULT,&clear);
}

void Dx12::init(const DeviceRequest& request,const Atlas& image) {
    window=request.window;
    lite=request.lite;
    shadowDim=lite?1024:3072;
    if(request.warp) throw std::runtime_error("Software rendering uses the DX11 WARP backend.");
    log12("creating factory and selecting adapter {}",request.adapter);
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"create DXGI factory");
    check(factory->EnumAdapters1(UINT(std::max(request.adapter,0)),&adapter),"enumerate adapter");
    DXGI_ADAPTER_DESC1 desc{};
    check(adapter->GetDesc1(&desc),"adapter properties");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE) throw std::runtime_error("DX12: hardware adapter required.");
    char label[512]{};
    WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,label,sizeof(label),nullptr,nullptr);
    name=label;
    log12("creating hardware device on {}, feature level 11_0",name);
    check(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)),"D3D12CreateDevice");
    D3D12_FEATURE_DATA_ARCHITECTURE architecture{};
    if(SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE,&architecture,sizeof(architecture))))
        uma=architecture.UMA!=FALSE;
    log12("device ready, UMA={}, checking formats",uma);
    const UINT blended=D3D12_FORMAT_SUPPORT1_RENDER_TARGET|D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE|D3D12_FORMAT_SUPPORT1_BLENDABLE;
    for(const auto& [format,required]:std::array<std::pair<DXGI_FORMAT,UINT>,6>{{
        {depthFormat,D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL},
        {rgba,blended},{radiance,blended},{coverage,blended},
        {DXGI_FORMAT_R32_FLOAT,D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE_COMPARISON},
        {DXGI_FORMAT_R32G32B32A32_FLOAT,D3D12_FORMAT_SUPPORT1_BUFFER|D3D12_FORMAT_SUPPORT1_SHADER_LOAD}
    }}) {
        D3D12_FEATURE_DATA_FORMAT_SUPPORT support{};
        support.Format=format;
        check(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT,&support,sizeof(support)),"check format");
        if((UINT(support.Support1)&required)!=required)
            throw std::runtime_error(std::format("DX12: missing format capability {}",int(format)));
    }
    log12("formats supported, creating queue, command lists and fence");
    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    check(device->CreateCommandQueue(&queueDesc,IID_PPV_ARGS(&queue)),"direct queue");
    check(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"create fence");
    ready.value=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!ready.value) check(HRESULT_FROM_WIN32(GetLastError()),"create fence event");
    for(auto& f:frames) {
        check(device->CreateCommandAllocator(queueDesc.Type,IID_PPV_ARGS(&f.commands)),"command allocator");
        f.uniforms=buffer((sizeof(Uniforms)+255u)&~255u,D3D12_HEAP_TYPE_UPLOAD);
    }
    check(device->CreateCommandList(0,queueDesc.Type,frames[0].commands.Get(),nullptr,IID_PPV_ARGS(&list)),
          "create command list");
    check(list->Close(),"close initial command list");
    rtv=descriptors(D3D12_DESCRIPTOR_HEAP_TYPE_RTV,ImageView0+post::Display);
    dsv=descriptors(D3D12_DESCRIPTOR_HEAP_TYPE_DSV,2);
    srv=descriptors(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,ShadowMap+bankSize*buffered);
    bool twoSamples=false;
    if(!lite) {
        auto accepts=[&](DXGI_FORMAT format,UINT count) {
            D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS q{format,count,D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE};
            return SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS,&q,sizeof(q))) && q.NumQualityLevels;
        };
        for(UINT n:{4u,2u}) {
            if(!accepts(radiance,n) || !accepts(depthFormat,n)) continue;
            if(n==2) twoSamples=true;
            if(samples==1 && accepts(rgba,n)) samples=n;
        }
    }
    // Linear light, bloom and sky visibility need a multisampled scene.
    // Lite finishes its colors in one pass and relies on the FXAA filter.
    full=samples>1;
#ifdef TC_DXR_SHADERS
    tracing=request.rt && full && supportsQueries();
#else
    if(request.rt) log12("DXC was unavailable at build time, using raster lighting");
#endif
    // Keep the display pass at native size and its original sample count.
    // Only the interactive ray-traced world trades coverage for bandwidth.
    sceneSamples=window && tracing && twoSamples?2:samples;
    log12("queue ready, loading embedded shader bytecode");
    buildPipelines();
    if(!tracing && sceneSamples!=samples) {
        sceneSamples=samples;
        pipelines={};
        root.Reset();
        buildPipelines();
    }
    if(window && tracing) startTiming();
    log12("RT {} (requested={}), scene samples {}, HUD samples {}",tracing?"ON":"OFF",request.rt,sceneSamples,samples);
    log12("pipelines ready, uploading HUD atlas and material texture");
    copyTextures(image);
    log12("textures ready");
}

void Dx12::buildPipelines() {
    // b0 is shared by the frame. Only screen-space passes use b1.
    D3D12_ROOT_PARAMETER params[10]{};
    params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor={0,0};
    params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[1].Constants={1,0,sizeof(post::Params)/4};
    D3D12_DESCRIPTOR_RANGE ranges[4]{};
    for(UINT i=0;i<4;i++) {
        ranges[i]={D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,i,0,0};
        params[2+i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        params[2+i].DescriptorTable={1,&ranges[i]};
        params[2+i].ShaderVisibility=i==2?D3D12_SHADER_VISIBILITY_ALL:D3D12_SHADER_VISIBILITY_PIXEL;
    }
    // Four root SRVs are only consumed by the inline ray query shader.
    for(UINT i=4;i<8;i++) {
        params[2+i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        params[2+i].Descriptor={i,0};
        params[2+i].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
    }
    D3D12_STATIC_SAMPLER_DESC samplers[3]{};
    for(UINT i=0;i<std::size(samplers);++i) {
        auto& s=samplers[i];
        s.Filter=i==1?D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT:
                 i==2?D3D12_FILTER_MIN_MAG_MIP_LINEAR:D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        s.AddressU=s.AddressV=s.AddressW=i==2?D3D12_TEXTURE_ADDRESS_MODE_WRAP:D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        s.ComparisonFunc=i==1?D3D12_COMPARISON_FUNC_GREATER_EQUAL:D3D12_COMPARISON_FUNC_ALWAYS;
        s.MaxAnisotropy=1;
        s.MaxLOD=D3D12_FLOAT32_MAX;
        s.ShaderRegister=i;
        s.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
    }
    D3D12_ROOT_SIGNATURE_DESC signature{UINT(std::size(params)),params,UINT(std::size(samplers)),samplers,
                                         D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    ComPtr<ID3DBlob> blob,error;
    HRESULT hr=D3D12SerializeRootSignature(&signature,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error);
    if(FAILED(hr) && error) gpuLog(static_cast<const char*>(error->GetBufferPointer()));
    check(hr,"serialize root signature");
    check(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)),
          "create root signature");
    constexpr auto model=dx::modelLayout<D3D12_INPUT_ELEMENT_DESC,
        D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA>(false);
    constexpr D3D12_INPUT_ELEMENT_DESC overlay[]{
        {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(OverlayVertex,position),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(OverlayVertex,uv),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"COLOR",0,rgba,0,offsetof(OverlayVertex,color),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}
    };
    constexpr auto effect=dx::particleLayout<D3D12_INPUT_ELEMENT_DESC,D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA>();
    auto make=[&](Pass pass,const char* stage,D3D12_SHADER_BYTECODE vs,D3D12_SHADER_BYTECODE ps,
                  D3D12_INPUT_LAYOUT_DESC layout) {
        const bool world=pass==WorldPass || pass==RayPass || pass==EffectPass;
        const bool z=pass==Shadow || world;
        const bool light=pass==WidenPass, gas=pass==EffectPass;
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
        p.pRootSignature=root.Get();
        p.VS=vs;
        p.PS=ps;
        p.InputLayout=layout;
        p.SampleMask=UINT_MAX;
        p.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        p.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
        p.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
        p.RasterizerState.DepthClipEnable=TRUE;
        if(pass==Shadow) {
            p.RasterizerState.DepthBias=-1;
            p.RasterizerState.SlopeScaledDepthBias=-1.8f;
        }
        auto& b=p.BlendState.RenderTarget[0];
        b.BlendEnable=pass==HudPass || light || gas;
        b.SrcBlend=light || gas?D3D12_BLEND_ONE:D3D12_BLEND_SRC_ALPHA;
        b.DestBlend=light?D3D12_BLEND_ONE:D3D12_BLEND_INV_SRC_ALPHA;
        b.DestBlendAlpha=D3D12_BLEND_INV_SRC_ALPHA;
        b.SrcBlendAlpha=D3D12_BLEND_ONE;
        b.BlendOp=b.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        b.LogicOp=D3D12_LOGIC_OP_NOOP;
        // Alpha of the scene is the height of the opaque surface.
        b.RenderTargetWriteMask=gas?D3D12_COLOR_WRITE_ENABLE_ALL&~D3D12_COLOR_WRITE_ENABLE_ALPHA:D3D12_COLOR_WRITE_ENABLE_ALL;
        p.DepthStencilState.DepthEnable=z;
        p.DepthStencilState.DepthWriteMask=z && !gas?D3D12_DEPTH_WRITE_MASK_ALL:D3D12_DEPTH_WRITE_MASK_ZERO;
        p.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        if(z) p.DSVFormat=depthFormat;
        const bool interface_=pass==FinishPass || pass==HudPass;
        p.SampleDesc={world?sceneSamples:interface_?samples:1,0};
        if(pass!=Shadow) {
            p.NumRenderTargets=1;
            p.RTVFormats[0]=pass==AmbientPass?coverage:interface_ || !full?rgba:radiance;
        }
        log12("creating {} pipeline",stage);
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&pipelines[pass])),stage);
    };
    auto code=[]<size_t N>(const BYTE(&bytes)[N]) {return D3D12_SHADER_BYTECODE{bytes,N};};
    const D3D12_INPUT_LAYOUT_DESC modelInputs{model.data(),UINT(model.size())};
    make(Shadow,"shadow",code(dx::shadowVS),{},{model.data(),UINT(model.size()-1)});
    make(WorldPass,"scene",code(dx::sceneVS),full?code(dx::scenePS):code(dx::sceneLitePS),modelInputs);
    make(EffectPass,"effects",code(dx::spriteVS),full?code(dx::spritePS):code(dx::spriteLitePS),{effect.data(),UINT(effect.size())});
#ifdef TC_DXR_SHADERS
    if(tracing) try {
        make(RayPass,"DXR",code(dx::dxrVS),code(dx::dxrPS),modelInputs);
    } catch(const DeviceLost&) {
        throw;
    } catch(const std::runtime_error& error) {
        log12("DXR shader rejected: {}. Using raster lighting",error.what());
        tracing=false;
    }
#endif
    if(full) {
        make(AmbientPass,"sky visibility",code(dx::postVS),code(dx::ambientPS),{});
        make(BloomPass,"bloom",code(dx::postVS),code(dx::bloomPS),{});
        make(WidenPass,"bloom",code(dx::postVS),code(dx::bloomPS),{});
        make(FinishPass,"finishing",code(dx::postVS),code(dx::finishPS),{});
    } else make(ResamplePass,"FXAA",code(dx::postVS),code(dx::resamplePS),{});
    make(HudPass,"HUD",code(dx::hudVS),code(dx::hudPS),{overlay,3});
}

void write(const Resource& resource,const void* data,size_t bytes) {
    D3D12_RANGE noRead{};
    void* ptr{};
    check(resource->Map(0,&noRead,&ptr),"map upload buffer");
    std::memcpy(ptr,data,bytes);
    resource->Unmap(0,nullptr);
}
#ifdef TC_DXR_SHADERS
#include "dxr12.inl"
#endif
void Dx12::copyTextures(const Atlas& image) {
    constexpr UINT pitch=4*Atlas::width;
    static_assert(pitch%D3D12_TEXTURE_DATA_PITCH_ALIGNMENT==0);
    if(image.pixels.size()!=size_t(Atlas::width)*Atlas::height)
        throw std::runtime_error("DX12: invalid HUD atlas size");
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,Atlas::width,Atlas::height,1,1,
                             rgba,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_NONE};
    atlas=allocate(desc,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_HEAP_TYPE_DEFAULT);
    auto upload=buffer(size_t(pitch)*Atlas::height,D3D12_HEAP_TYPE_UPLOAD);
    write(upload,image.pixels.data(),size_t(pitch)*Atlas::height);
    // Align each mip and its rows to the device's texture-copy layout.
    desc.Width=desc.Height=FinishMap::size;
    desc.MipLevels=dx::finishMips;
    finishMap=allocate(desc,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_HEAP_TYPE_DEFAULT);
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT levels[dx::finishMips]{};
    UINT64 bytes{};
    device->GetCopyableFootprints(&desc,0,dx::finishMips,0,levels,nullptr,nullptr,&bytes);
    auto material=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD);
    const auto pixels=finishLevels();
    D3D12_RANGE noRead{};
    void* ptr{};
    check(material->Map(0,&noRead,&ptr),"map material texture");
    auto row=pixels.data();
    for(const auto& level:levels) {
        const auto& layout=level.Footprint;
        auto out=static_cast<BYTE*>(ptr)+level.Offset;
        for(UINT y=0;y<layout.Height;++y) {
            std::memcpy(out+y*layout.RowPitch,row,layout.Width*4);
            row+=layout.Width*4;
        }
    }
    material->Unmap(0,nullptr);
    D3D12_TEXTURE_COPY_LOCATION src{},dst{};
    src.pResource=upload.Get();
    src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint={rgba,Atlas::width,Atlas::height,1,pitch};
    dst.pResource=atlas.Get();
    dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    begin(frames.front());
    list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    barrier(atlas,D3D12_RESOURCE_STATE_COPY_DEST,sampled);
    src.pResource=material.Get();
    dst.pResource=finishMap.Get();
    for(UINT i=0;i<dx::finishMips;++i) {
        src.PlacedFootprint=levels[i];
        dst.SubresourceIndex=i;
        list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    }
    barrier(finishMap,D3D12_RESOURCE_STATE_COPY_DEST,sampled);
    wait(execute());
    device->CreateShaderResourceView(atlas.Get(),nullptr,cpu(srv,Icons));
    device->CreateShaderResourceView(finishMap.Get(),nullptr,cpu(srv,Finish));
}

void Dx12::upload(const MeshData& mesh) {
    wait(submitted);
    for(auto& f:frames) {
        f.timed=false;
        f.retired={};
    }
#ifdef TC_DXR_SHADERS
    rays={};
#endif
    geometry.Reset();
    batches.upload(mesh);
    vertices={};
    indices={};
    if(mesh.vertices.empty() || mesh.indices.empty()) return;
    if(mesh.vertices.size()>UINT_MAX/sizeof(Vertex) || mesh.indices.size()>UINT_MAX/sizeof(UINT))
        throw std::runtime_error("DX12: geometry exceeds the input assembler's view size");
    const auto vb=UINT(mesh.vertices.size()*sizeof(Vertex)),ib=UINT(mesh.indices.size()*sizeof(UINT));
    const auto total=UINT64(vb)+ib;
    log12("uploading {} vertices and {} triangles, {:.1f} MiB ({})",mesh.vertices.size(),
          mesh.indices.size()/3,total/1048576.,uma?"direct UMA":"local memory");
    if(uma) {
        // Upload heaps are already in shared memory on an integrated GPU.
        geometry=buffer(total,D3D12_HEAP_TYPE_UPLOAD);
        D3D12_RANGE noRead{};
        void* ptr{};
        check(geometry->Map(0,&noRead,&ptr),"map UMA geometry");
        std::memcpy(ptr,mesh.vertices.data(),vb);
        std::memcpy(static_cast<BYTE*>(ptr)+vb,mesh.indices.data(),ib);
        geometry->Unmap(0,nullptr);
    } else {
        // Bound the temporary system-memory allocation even on large maps.
        geometry=buffer(total,D3D12_HEAP_TYPE_DEFAULT);
        const UINT64 capacity=std::min<UINT64>(total,16ull<<20);
        auto staging=buffer(capacity,D3D12_HEAP_TYPE_UPLOAD);
        auto stream=[&](const void* source,UINT64 offset,UINT64 length) {
            for(UINT64 pos=0;pos<length;pos+=capacity) {
                const auto n=std::min(capacity,length-pos);
                write(staging,static_cast<const BYTE*>(source)+pos,n);
                begin(frames.front());
                list->CopyBufferRegion(geometry.Get(),offset+pos,staging.Get(),0,n);
                wait(execute());
            }
        };
        stream(mesh.vertices.data(),0,vb);
        stream(mesh.indices.data(),vb,ib);
    }
    const auto address=geometry->GetGPUVirtualAddress();
    vertices={address,vb,sizeof(Vertex)};
    indices={address+vb,ib,DXGI_FORMAT_R32_UINT};
    log12("geometry uploaded");
}

void Dx12::startTiming() {
    try {
        check(queue->GetTimestampFrequency(&frequency),"timestamp frequency");
        if(!frequency) throw std::runtime_error("invalid timestamp frequency");
        D3D12_QUERY_HEAP_DESC desc{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,2*buffered,0};
        check(device->CreateQueryHeap(&desc,IID_PPV_ARGS(&timestamps)),"timestamp queries");
        for(auto& f:frames) f.timing=buffer(2*sizeof(UINT64),D3D12_HEAP_TYPE_READBACK);
    } catch(const DeviceLost&) {
        throw;
    } catch(const std::runtime_error& error) {
        check(device->GetDeviceRemovedReason(),"device during timer setup",true);
        log12("GPU timing unavailable: {}. Using native resolution",error.what());
        timestamps.Reset();
        for(auto& f:frames) f.timing.Reset();
    }
}

void Dx12::adjust(UINT flight,bool testing,int minimum) {
    if(!adjusting) return;
    if(adaptive.setMinimum(minimum)) {
        for(auto& pending:frames) pending.timed=false;
        const auto size=adaptive.world();
        try {
            sceneTargets(size.width,size.height,adaptive.shadow(),&frames[(flight+buffered-1)%buffered]);
        } catch(const DeviceLost&) {
            throw;
        } catch(const std::runtime_error& error) {
            check(device->GetDeviceRemovedReason(),"device during minimum scale change",true);
            adjusting=false;
            log12("Cannot allocate requested minimum scale: {}",error.what());
        }
        return;
    }
    if(testing) {
        adaptive.clearSamples();
        for(auto& f:frames) f.timed=false;
        return;
    }
    // begin() already retired this flight. Reading its two GPU timestamps
    // needs no extra fence and excludes the frame limiter and Present.
    auto& f=frames[flight];
    if(!f.timed) return;
    f.timed=false;
    try {
        UINT64 ticks[2]{};
        D3D12_RANGE read{0,sizeof(ticks)},noWrite{};
        void* data{};
        check(f.timing->Map(0,&read,&data),"read GPU timestamps");
        std::memcpy(ticks,data,sizeof(ticks));
        f.timing->Unmap(0,&noWrite);
        if(ticks[1]<=ticks[0]) return;
        const double ms=1000.*double(ticks[1]-ticks[0])/double(frequency);
        if(!adaptive.sample(ms)) return;
        const auto size=adaptive.world();
        sceneTargets(size.width,size.height,adaptive.shadow(),&frames[(flight+buffered-1)%buffered]);
        for(auto& pending:frames) pending.timed=false;
        log12("adaptive RT: {}x{} world, {} shadow, {:.2f} ms GPU",sceneW,sceneH,shadowDim,ms);
    } catch(const DeviceLost&) {
        throw;
    } catch(const std::runtime_error& error) {
        check(device->GetDeviceRemovedReason(),"device during adaptive resize",true);
        adjusting=false;
        log12("adaptive RT suspended at {}x{}: {}",sceneW,sceneH,error.what());
    }
}

void Dx12::sceneTargets(UINT w,UINT h,UINT sun,Flight* previous) {
    // Allocate before changing any live descriptors. On memory pressure a
    // failed upscale leaves the previous frame dimensions fully usable.
    SceneTargets next;
    const bool reuse=previous && w==sceneW && h==sceneH;
    if(reuse) next=targets;
    else {
        for(int i=post::Scene;i<(full?post::Display:post::Scene+1);++i) {
            const auto size=post::extent(i,{w,h});
            next.images[i]=surface(size.width,size.height,!full?rgba:i==post::Shade?coverage:radiance,sampled);
        }
        if(full) next.msaa=surface(w,h,radiance,renderTarget,sceneSamples);
        next.depth=surface(w,h,depthFormat,D3D12_RESOURCE_STATE_DEPTH_WRITE,sceneSamples);
    }
    next.shadow=targets.shadow && sun==shadowDim?targets.shadow:surface(sun,sun,DXGI_FORMAT_R32_TYPELESS,sampled);

    // RTV/DSV handles are consumed while recording. The sampled views and
    // backing textures must outlive the last command list that uses them.
    if(previous) {
        previous->retired=std::move(targets);
        bank=(bank+bankSize)%(bankSize*buffered);
    }
    targets=std::move(next);
    sceneW=w;
    sceneH=h;
    shadowDim=sun;
    for(int i=post::Scene;i<(full?post::Display:post::Scene+1);++i) {
        const auto& image=targets.images[i];
        device->CreateRenderTargetView(image.Get(),nullptr,cpu(rtv,ImageView0+i));
        device->CreateShaderResourceView(image.Get(),nullptr,cpu(srv,bank+Image0+i));
    }
    if(full) device->CreateRenderTargetView(targets.msaa.Get(),nullptr,cpu(rtv,SceneView));
    device->CreateDepthStencilView(targets.depth.Get(),nullptr,cpu(dsv,1));
    D3D12_DEPTH_STENCIL_VIEW_DESC z{};
    z.Format=depthFormat;
    z.ViewDimension=D3D12_DSV_DIMENSION_TEXTURE2D;
    device->CreateDepthStencilView(targets.shadow.Get(),&z,cpu(dsv,0));
    D3D12_SHADER_RESOURCE_VIEW_DESC s{};
    s.Format=DXGI_FORMAT_R32_FLOAT;
    s.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    s.Texture2D.MipLevels=1;
    s.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    device->CreateShaderResourceView(targets.shadow.Get(),&s,cpu(srv,bank+ShadowMap));
}

void Dx12::resize(UINT w,UINT h) {
    drain();
    width=w;
    height=h;
    // Match the DX11 Lite pixel budget on standard and ultrawide displays.
    const auto scale=lite?std::min(1.,std::sqrt((1440.*810.)/(double(w)*h))):1.;
    const post::Extent base{std::max(1u,UINT(std::lround(scale*w))),std::max(1u,UINT(std::lround(scale*h)))};
    adjusting=tracing && timestamps;
    if(adjusting) adaptive.reset(w,h);
    for(auto& f:frames) {
        f.timed=false;
        f.retired={};
    }
    targets={};
    display.Reset();
    for(auto& image:output) image.Reset();
    if(window) {
        log12("{} {}x{} flip-discard swapchain",swap?"resizing":"creating",w,h);
        if(swap) {
            check(swap->ResizeBuffers(buffered,w,h,rgba,0),"ResizeBuffers");
        } else {
            DXGI_SWAP_CHAIN_DESC1 info{};
            info.Width=w;
            info.Height=h;
            info.Format=rgba;
            info.SampleDesc={1,0};
            info.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
            info.BufferCount=buffered;
            info.Scaling=DXGI_SCALING_STRETCH;
            info.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
            info.AlphaMode=DXGI_ALPHA_MODE_IGNORE;
            ComPtr<IDXGISwapChain1> chain;
            check(factory->CreateSwapChainForHwnd(queue.Get(),window,&info,nullptr,nullptr,&chain),
                  "CreateSwapChainForHwnd");
            check(chain.As(&swap),"IDXGISwapChain3");
            check(factory->MakeWindowAssociation(window,DXGI_MWA_NO_ALT_ENTER),"disable exclusive fullscreen");
        }
        for(UINT i=0;i<buffered;++i) {
            check(swap->GetBuffer(i,IID_PPV_ARGS(&output[i])),"get swapchain buffer");
            device->CreateRenderTargetView(output[i].Get(),nullptr,cpu(rtv,i));
        }
        log12("swapchain ready");
    } else {
        log12("creating {}x{} offscreen output",w,h);
        output[0]=surface(w,h,rgba,renderTarget);
        device->CreateRenderTargetView(output[0].Get(),nullptr,cpu(rtv,0));
    }
    try {
        if(full) {
            display=surface(w,h,rgba,renderTarget,samples);
            device->CreateRenderTargetView(display.Get(),nullptr,cpu(rtv,InterfaceView));
        }
        const auto size=adjusting?adaptive.world():base;
        sceneTargets(size.width,size.height,adjusting?adaptive.shadow():lite?1024u:shadowSize);
    } catch(const DeviceLost&) {
        throw;
    } catch(const std::runtime_error& error) {
        check(device->GetDeviceRemovedReason(),"device during resize",true);
        if(!full) throw;
        // resize() drained the queue. Rebuild the format-dependent pipelines
        // before retrying with single-sample display colors.
        log12("scene allocation failed: {}. Retrying the reduced pipeline",error.what());
        display.Reset();
        samples=sceneSamples=1;
        full=tracing=adjusting=false;
#ifdef TC_DXR_SHADERS
        rays={};
#endif
        pipelines={};
        root.Reset();
        buildPipelines();
        sceneTargets(base.width,base.height,1024u);
    }
    log12("targets ready, {}x{} world, {} shadow, HUD {}x{}, samples {}, {}",sceneW,sceneH,shadowDim,
          w,h,sceneSamples,adjusting?"adaptive RT":full?"linear light":"FXAA");
}
void Dx12::report() {
    // Committed resources only. Swapchain allocation and the DXGI process
    // counters can include compositor and driver overhead.
    UINT64 total{};
    auto add=[&](const Resource& r) {
        if(!r) return;
        const auto d=r->GetDesc();
        total+=device->GetResourceAllocationInfo(0,1,&d).SizeInBytes;
    };
    add(geometry);
    add(atlas);
    add(finishMap);
    add(targets.depth);
    add(targets.msaa);
    add(display);
    for(const auto& r:targets.images) add(r);
#ifdef TC_DXR_SHADERS
    for(const auto& block:rays.pages) add(block);
    for(const auto& slot:rays.frame) {
        add(slot.tlas);add(slot.scratch);add(slot.instances);add(slot.materials);
    }
#endif
    add(targets.shadow);
    for(const auto& r:output) add(r);
    for(const auto& f:frames) {
        add(f.uniforms);
        add(f.timing);
        add(f.marks);
        add(f.ui);
        add(f.sprites);
        add(f.instances);
    }
    log12("estimated allocation {:.1f} MiB including output",total/1048576.);
    ComPtr<IDXGIAdapter3> info;
    if(SUCCEEDED(adapter.As(&info))) {
        DXGI_QUERY_VIDEO_MEMORY_INFO mem{};
        if(SUCCEEDED(info->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&mem)))
            log12("local usage {:.1f} MiB, budget {:.1f} MiB",mem.CurrentUsage/1048576.,mem.Budget/1048576.);
    }
}
void Dx12::viewport(UINT w,UINT h) {
    D3D12_VIEWPORT screen{0,0,float(w),float(h),0,1};
    D3D12_RECT rect{0,0,LONG(w),LONG(h)};
    list->RSSetViewports(1,&screen);
    list->RSSetScissorRects(1,&rect);
}
void Dx12::populate(const Frame& frame,UINT flight) {
    auto& f=frames[flight];
    auto view=frame.scene;
    view.viewport.z*=float(height)/sceneH;
    // The normal offset grows with the texels of a smaller shadow map.
    view.grid.w*=float(shadowSize)/shadowDim;
    view.limits.y=1.f/shadowDim;
    if(!full) view.limits.x=std::min(view.limits.x,reducedLamps);
    if(shadowDim!=shadowSize) {
        const float halfMap=.5f*shadowDim;
        for(int axis:{0,1}) {
            float& offset=view.light.col[3][axis];
            offset=std::round(offset*halfMap)/halfMap;
        }
    }
    write(f.uniforms,&view,sizeof(view));
    // Reserve a little growth room for new particles and trails. Each
    // in-flight list owns its upload storage and its t2 descriptor.
    auto stream=[&](Resource& dest,const void* source,size_t bytes) {
        const bool changed=!dest || dest->GetDesc().Width<bytes;
        if(changed) dest=buffer(std::max<size_t>(16384,bytes+bytes/2),D3D12_HEAP_TYPE_UPLOAD);
        write(dest,source,bytes);
        return changed;
    };
    constexpr Vec4 zero{0,0,0,0};
    const auto* marks=frame.ground.empty()?&zero:frame.ground.data();
    if(stream(f.marks,marks,std::max<size_t>(1,frame.ground.size())*sizeof(Vec4))) {
        D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
        desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
        desc.ViewDimension=D3D12_SRV_DIMENSION_BUFFER;
        desc.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        desc.Buffer.NumElements=UINT(f.marks->GetDesc().Width/sizeof(Vec4));
        device->CreateShaderResourceView(f.marks.Get(),&desc,cpu(srv,Ground0+flight));
    }
    if(!frame.overlay.empty()) stream(f.ui,frame.overlay.data(),frame.overlay.size()*sizeof(OverlayVertex));
    if(!frame.particles.empty()) stream(f.sprites,frame.particles.data(),frame.particles.size()*sizeof(Particle));
    batches.prepare(frame);
    if(!batches.instances.empty()) stream(f.instances,batches.instances.data(),batches.instances.size()*sizeof(ModelInstance));
}
void Dx12::models(const Flight& flight,Pass pass) {
    if(!geometry || batches.groups.empty()) return;
    list->SetPipelineState(pipelines[pass].Get());
    const D3D12_VERTEX_BUFFER_VIEW streams[]{vertices,{flight.instances->GetGPUVirtualAddress(),
        UINT(batches.instances.size()*sizeof(ModelInstance)),sizeof(ModelInstance)}};
    list->IASetVertexBuffers(0,2,streams);
    list->IASetIndexBuffer(&indices);
    const auto count=pass==Shadow?batches.casters.size():batches.groups.size();
    for(size_t i=0;i<count;++i) {
        const auto& group=batches.groups[pass==Shadow?batches.casters[i]:i];
        const auto n=pass==Shadow?group.count:group.visible;
        if(n) list->DrawIndexedInstanced(group.mesh.indexCount,UINT(n),group.mesh.firstIndex,0,UINT(group.first));
    }
}

// Fullscreen triangle. Its sources go to t0, t1 and t3, as t2 always holds
// the ground marks.
void Dx12::screenPass(Pass pass,UINT view,post::Extent size,const post::Params& params,std::initializer_list<int> sources) {
    const auto target=cpu(rtv,view);
    viewport(size.width,size.height);
    list->OMSetRenderTargets(1,&target,FALSE,nullptr);
    list->SetPipelineState(pipelines[pass].Get());
    constexpr UINT slots[]{0,1,3};
    const UINT* slot=slots;
    for(int source:sources) bind(*slot++,Image0+source);
    list->SetGraphicsRoot32BitConstants(1,sizeof(params)/4,&params,0);
    list->DrawInstanced(3,1,0,0);
}
void Dx12::postprocess(const Frame& frame) {
    constexpr Pass stages[]{AmbientPass,BloomPass,WidenPass,FinishPass};
    auto view=frame.scene;
    view.viewport.z*=float(height)/sceneH;
    for(const auto& pass:post::passes(view,{sceneW,sceneH},{width,height})) {
        const auto stage=stages[int(pass.shader)];
        if(pass.target==post::Display) {
            screenPass(stage,InterfaceView,{width,height},pass.params,{post::Scene,post::Bloom,post::Shade});
            continue;
        }
        const auto& image=targets.images[pass.target];
        barrier(image,sampled,renderTarget);
        screenPass(stage,ImageView0+pass.target,post::extent(pass.target,{sceneW,sceneH}),pass.params,{pass.source});
        barrier(image,renderTarget,sampled);
    }
}

DrawResult Dx12::draw(const Frame& frame,const std::filesystem::path& path) {
    const UINT w=UINT(frame.scene.viewport.x),h=UINT(frame.scene.viewport.y);
    if(!w || !h) return DrawResult::Skipped;
    const bool changed=w!=width || h!=height;
    if(changed) {
        adaptive.setMinimum(frame.minimumScale);
        resize(w,h);
    }
    const UINT index=swap?swap->GetCurrentBackBufferIndex():0;
    const UINT flight=UINT(frameIndex++%buffered);
    auto& f=frames[flight];
    begin(f);
    adjust(flight,frame.testingQuality,frame.minimumScale);
    populate(frame,flight);
    const bool measure=adjusting && !frame.testingQuality && path.empty();
    if(measure) list->EndQuery(timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2*flight);
    list->SetGraphicsRootSignature(root.Get());
    ID3D12DescriptorHeap* heaps[]={srv.Get()};
    list->SetDescriptorHeaps(1,heaps);
    list->SetGraphicsRootConstantBufferView(0,f.uniforms->GetGPUVirtualAddress());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const auto sun=cpu(dsv,0),z=cpu(dsv,1),scene=cpu(rtv,full?UINT(SceneView):ImageView0+post::Scene);

    Pass scenePass=WorldPass;
#ifdef TC_DXR_SHADERS
    if(tracing) try {
        if(buildScene(frame,flight)) scenePass=RayPass;
    } catch(const DeviceLost&) {
        throw;
    } catch(const std::exception& error) {
        log12("RT OFF: {}. Continuing with raster lighting",error.what());
        tracing=adjusting=false;
        // Discard the partial recording and restore the raster pipeline's
        // original coverage and resolution. No simulation step is repeated.
        check(list->Close(),"discard DXR command list");
        wait(submitted);
        rays={};
        if(sceneSamples!=samples) {
            sceneSamples=samples;
            pipelines={};
            root.Reset();
            buildPipelines();
        }
        resize(w,h);
        --frameIndex;
        return draw(frame,path);
    }
#endif
    if(changed) report();
    viewport(shadowDim,shadowDim);
    barrier(targets.shadow,sampled,D3D12_RESOURCE_STATE_DEPTH_WRITE);
    list->OMSetRenderTargets(0,nullptr,FALSE,&sun);
    list->ClearDepthStencilView(sun,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
    if(frame.scene.limits.z<.5f) models(f,Shadow);
    barrier(targets.shadow,D3D12_RESOURCE_STATE_DEPTH_WRITE,sampled);

    const auto& color=targets.images[post::Scene];
    viewport(sceneW,sceneH);
    if(!full) barrier(color,sampled,renderTarget);
    list->OMSetRenderTargets(1,&scene,FALSE,&z);
    list->ClearDepthStencilView(z,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
    constexpr float black[4]{};
    list->ClearRenderTargetView(scene,black,0,nullptr);
    bind(0,ShadowMap);
    bind(2,Ground0+flight);
    bind(3,Finish);
    models(f,scenePass);
    const auto drawVertices=[&](const Resource& data,size_t count,UINT stride) {
        const D3D12_VERTEX_BUFFER_VIEW view{data->GetGPUVirtualAddress(),UINT(count*stride),stride};
        list->IASetVertexBuffers(0,1,&view);
        list->DrawInstanced(UINT(count),1,0,0);
    };
    if(!frame.particles.empty()) {
        // Smoke, fire and light over the opaque scene, against its depth.
        list->SetPipelineState(pipelines[EffectPass].Get());
        const D3D12_VERTEX_BUFFER_VIEW view{f.sprites->GetGPUVirtualAddress(),
            UINT(frame.particles.size()*sizeof(Particle)),sizeof(Particle)};
        list->IASetVertexBuffers(0,1,&view);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        list->DrawInstanced(4,UINT(frame.particles.size()),0,0);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }
    if(full) {
        barrier(targets.msaa,renderTarget,D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
        barrier(color,sampled,D3D12_RESOURCE_STATE_RESOLVE_DEST);
        list->ResolveSubresource(color.Get(),0,targets.msaa.Get(),0,radiance);
        barrier(color,D3D12_RESOURCE_STATE_RESOLVE_DEST,sampled);
        barrier(targets.msaa,D3D12_RESOURCE_STATE_RESOLVE_SOURCE,renderTarget);
    } else barrier(color,renderTarget,sampled);

    // Input, text, cursor and icons remain in output-pixel coordinates on
    // reduced resolutions.
    const auto& back=output[index];
    if(swap) barrier(back,D3D12_RESOURCE_STATE_PRESENT,renderTarget);
    if(full) postprocess(frame);
    else screenPass(ResamplePass,index,{w,h},{{1.f/sceneW,1.f/sceneH,float(sceneW),float(sceneH)},
                                             {0,sceneW<w || sceneH<h?1.f:0.f,0,0}},{post::Scene});
    if(!frame.overlay.empty()) {
        list->SetPipelineState(pipelines[HudPass].Get());
        bind(1,Icons);
        drawVertices(f.ui,frame.overlay.size(),sizeof(OverlayVertex));
    }
    if(full) {
        barrier(display,renderTarget,D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
        barrier(back,renderTarget,D3D12_RESOURCE_STATE_RESOLVE_DEST);
        list->ResolveSubresource(back.Get(),0,display.Get(),0,rgba);
        barrier(back,D3D12_RESOURCE_STATE_RESOLVE_DEST,renderTarget);
        barrier(display,D3D12_RESOURCE_STATE_RESOLVE_SOURCE,renderTarget);
    }

    Resource readback;
    D3D12_TEXTURE_COPY_LOCATION dst{};
    if(!path.empty()) {
        UINT64 bytes{};
        const auto desc=back->GetDesc();
        dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        device->GetCopyableFootprints(&desc,0,1,0,&dst.PlacedFootprint,nullptr,nullptr,&bytes);
        readback=buffer(bytes,D3D12_HEAP_TYPE_READBACK);
        dst.pResource=readback.Get();
        D3D12_TEXTURE_COPY_LOCATION src{};
        src.pResource=back.Get();
        src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        barrier(back,renderTarget,D3D12_RESOURCE_STATE_COPY_SOURCE);
        list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
        barrier(back,D3D12_RESOURCE_STATE_COPY_SOURCE,swap?D3D12_RESOURCE_STATE_PRESENT:renderTarget);
    } else if(swap) barrier(back,renderTarget,D3D12_RESOURCE_STATE_PRESENT);

    if(measure) {
        list->EndQuery(timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2*flight+1);
        list->ResolveQueryData(timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2*flight,2,f.timing.Get(),0);
    }
    if(!presented) log12("submitting first frame, {} scene draws, {} overlay vertices",frame.draws.size(),
                         frame.overlay.size());
    f.ticket=execute();
    if(readback || !presented) wait(f.ticket);
    if(swap) {
        if(!presented) log12("calling first Present");
        auto hr=swap->Present(1,0);
        if(FAILED(hr)) check(device->GetDeviceRemovedReason(),"device during Present",true);
        check(hr,"Present");
        f.timed=measure && hr==S_OK && scenePass==RayPass;
        if(auto* sample=frame.benchmarkSample) {
            if(sample->display) {
                sample->dxgi=true;
                sample->occluded=hr==DXGI_STATUS_OCCLUDED;
                DXGI_FRAME_STATISTICS stats{};
                sample->valid=swap->GetFrameStatistics(&stats)==S_OK && stats.PresentCount!=0;
                sample->image=stats.PresentCount;
                sample->refresh=stats.PresentRefreshCount;
                sample->sync=stats.SyncRefreshCount;
                sample->qpc=stats.SyncQPCTime.QuadPart;
            }
            if(sample->memory) {
                ComPtr<IDXGIAdapter3> info;
                DXGI_QUERY_VIDEO_MEMORY_INFO memory{};
                if(SUCCEEDED(adapter.As(&info)) &&
                   SUCCEEDED(info->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&memory)))
                    sample->localBytes=memory.CurrentUsage;
            }
        }
    }
    if(!presented) {
        log12("first frame {}",swap?"submitted to swapchain":"rendered offscreen");
        presented=true;
    }
    if(readback) {
        std::vector<BYTE> pixels(size_t(w)*h*4);
        void* data{};
        check(readback->Map(0,nullptr,&data),"map screenshot");
        const auto pitch=dst.PlacedFootprint.Footprint.RowPitch;
        for(UINT y=0;y<h;++y) {
            auto* in=static_cast<const BYTE*>(data)+size_t(y)*pitch;
            auto* out=pixels.data()+size_t(y)*w*4;
            for(UINT x=0;x<w;++x,in+=4,out+=4) {
                out[0]=in[2];out[1]=in[1];out[2]=in[0];out[3]=255;
            }
        }
        D3D12_RANGE noWrite{};
        readback->Unmap(0,&noWrite);
        try {
            savePng(path,w,h,pixels.data());
        } catch(const std::runtime_error&) {
            if(!window) throw;
            return DrawResult::CaptureFailed;
        }
    }
    return DrawResult::Presented;
}
} // namespace

std::unique_ptr<Backend> makeD3D12(const DeviceRequest& request,const Atlas& image) {
    auto result=std::make_unique<Dx12>();
    result->init(request,image);
    return result;
}
} // namespace tc
