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
#include <stdexcept>
#include "backend.hpp"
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
constexpr auto sampled=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
constexpr auto renderTarget=D3D12_RESOURCE_STATE_RENDER_TARGET;
constexpr float background[]={.09f,.19f,.24f,1.f};

void check(HRESULT hr,const char* op) {
    if(FAILED(hr)) throw std::runtime_error(std::format("DX12: {} failed (HRESULT 0x{:08X})",op,unsigned(hr)));
}
template<class... Args>
void log12(std::format_string<Args...> fmt,Args&&... args) {
    gpuLog("DX12: "+std::format(fmt,std::forward<Args>(args)...));
}
struct Event {
    HANDLE value{};
    ~Event() { if(value) CloseHandle(value); }
};
enum Pass { Shadow, WorldPass, Filter, HudPass, RayPass, PassCount };
struct ObjectData { Mat4 model; Vec4 params; };
static_assert(sizeof(ObjectData)==80 && sizeof(OverlayVertex)==20 && sizeof(Vertex)==32);

struct Flight {
    ComPtr<ID3D12CommandAllocator> commands;
    UINT64 ticket{};
    Resource uniforms,marks,ui;
};
// Only descriptors in the active shader's range are bound. In particular,
// the post-process source must not be sampled while it is a color target.
enum Texture : UINT { ShadowMap, Icons, SceneColor, Ground0 };
struct Dx12 final : Backend {
    HWND window{};
    bool lite{},presented{},uma{},tracing{};
    UINT samples=1;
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
    Resource atlas,shadow,depth,color,msaa,geometry;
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
    void copyAtlas(const Atlas& image);
    void resize(UINT w,UINT h);
    void viewport(UINT w,UINT h);
    void populate(const Frame& frame,UINT flight);
    void models(const Frame& frame,Pass pass);
    void report();
};

void Dx12::wait(UINT64 ticket) {
    if(!ticket) return;
    if(fence->GetCompletedValue()<ticket) {
        check(fence->SetEventOnCompletion(ticket,ready.value),"fence event");
        DWORD status=WaitForSingleObject(ready.value,15000);
        if(status!=WAIT_OBJECT_0) {
            check(device->GetDeviceRemovedReason(),"device during fence wait");
            check(status==WAIT_FAILED ? HRESULT_FROM_WIN32(GetLastError()) : DXGI_ERROR_WAIT_TIMEOUT,"fence wait");
        }
    }
    if(fence->GetCompletedValue()==UINT64_MAX) check(device->GetDeviceRemovedReason(),"removed device");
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
    try { drain(); } catch(...) { /* Device loss also retires submitted work. */ }
}
void Dx12::begin(Flight& f) {
    wait(f.ticket);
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
    const bool z=format!=rgba;
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,w,h,1,1,format,{count,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,z?D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL:D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    D3D12_CLEAR_VALUE clear{};
    clear.Format=z?depthFormat:rgba;
    if(!z) std::copy_n(background,4,clear.Color);
    // Reverse depth: the far clear value is zero.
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
    for(const auto [format,required]:std::array<std::pair<DXGI_FORMAT,UINT>,4>{{
        {depthFormat,D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL},
        {rgba,D3D12_FORMAT_SUPPORT1_RENDER_TARGET|D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE|D3D12_FORMAT_SUPPORT1_BLENDABLE},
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
    rtv=descriptors(D3D12_DESCRIPTOR_HEAP_TYPE_RTV,buffered+1);
    dsv=descriptors(D3D12_DESCRIPTOR_HEAP_TYPE_DSV,2);
    srv=descriptors(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,Ground0+buffered);
    if(!lite) {
        auto accepts=[&](DXGI_FORMAT format,UINT count) {
            D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS q{format,count,D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE};
            return SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS,&q,sizeof(q))) && q.NumQualityLevels;
        };
        for(UINT n:{4u,2u}) if(accepts(rgba,n) && accepts(depthFormat,n)) {samples=n;break;}
    }
#ifdef TC_DXR_SHADERS
    tracing=request.rt && !lite && supportsQueries();
#else
    if(request.rt) log12("DXC was unavailable at build time, using raster lighting");
#endif
    log12("queue ready, loading embedded shader bytecode");
    buildPipelines();
    log12("RT {} (requested={}), scene samples {}",tracing?"ON":"OFF",request.rt,samples);
    log12("pipelines ready, allocating {}x{} reverse-depth shadow map",shadowDim,shadowDim);
    shadow=surface(shadowDim,shadowDim,DXGI_FORMAT_R32_TYPELESS,sampled);
    D3D12_DEPTH_STENCIL_VIEW_DESC z{};
    z.Format=depthFormat;
    z.ViewDimension=D3D12_DSV_DIMENSION_TEXTURE2D;
    device->CreateDepthStencilView(shadow.Get(),&z,cpu(dsv,0));
    D3D12_SHADER_RESOURCE_VIEW_DESC s{};
    s.Format=DXGI_FORMAT_R32_FLOAT;
    s.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    s.Texture2D.MipLevels=1;
    s.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    device->CreateShaderResourceView(shadow.Get(),&s,cpu(srv,ShadowMap));
    log12("shadow map ready, uploading HUD atlas");
    copyAtlas(image);
    log12("atlas ready");
}

void Dx12::buildPipelines() {
    // b0 is shared by the frame. b1 is supplied as 20 inline values for
    // every indexed batch, avoiding hundreds of small transient buffers.
    D3D12_ROOT_PARAMETER params[10]{};
    params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor={0,0};
    params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[1].Constants={1,0,sizeof(ObjectData)/4};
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
    D3D12_STATIC_SAMPLER_DESC samplers[2]{};
    for(UINT i=0;i<2;++i) {
        auto& s=samplers[i];
        s.Filter=i?D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT:D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        s.AddressU=s.AddressV=s.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        s.ComparisonFunc=i?D3D12_COMPARISON_FUNC_GREATER_EQUAL:D3D12_COMPARISON_FUNC_ALWAYS;
        s.MaxAnisotropy=1;
        s.MaxLOD=D3D12_FLOAT32_MAX;
        s.ShaderRegister=i;
        s.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
    }
    D3D12_ROOT_SIGNATURE_DESC signature{UINT(std::size(params)),params,2,samplers,
                                         D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    ComPtr<ID3DBlob> blob,error;
    HRESULT hr=D3D12SerializeRootSignature(&signature,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error);
    if(FAILED(hr) && error) gpuLog(static_cast<const char*>(error->GetBufferPointer()));
    check(hr,"serialize root signature");
    check(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)),
          "create root signature");
    constexpr D3D12_INPUT_ELEMENT_DESC model[]{
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,position),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R16G16B16A16_SNORM,0,offsetof(Vertex,normal),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(Vertex,uv),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"COLOR",0,rgba,0,offsetof(Vertex,color),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}
    };
    constexpr D3D12_INPUT_ELEMENT_DESC overlay[]{
        {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(OverlayVertex,position),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(OverlayVertex,uv),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"COLOR",0,rgba,0,offsetof(OverlayVertex,color),D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}
    };
    auto make=[&](Pass pass,const char* stage,D3D12_SHADER_BYTECODE vs,D3D12_SHADER_BYTECODE ps,
                  D3D12_INPUT_LAYOUT_DESC layout) {
        const bool world=pass==WorldPass || pass==RayPass;
        const bool z=pass==Shadow || world;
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
        auto& b=p.BlendState.RenderTarget[0];
        b.BlendEnable=pass==HudPass;
        b.SrcBlend=D3D12_BLEND_SRC_ALPHA;
        b.DestBlend=b.DestBlendAlpha=D3D12_BLEND_INV_SRC_ALPHA;
        b.SrcBlendAlpha=D3D12_BLEND_ONE;
        b.BlendOp=b.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        b.LogicOp=D3D12_LOGIC_OP_NOOP;
        b.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
        p.DepthStencilState.DepthEnable=z;
        p.DepthStencilState.DepthWriteMask=z?D3D12_DEPTH_WRITE_MASK_ALL:D3D12_DEPTH_WRITE_MASK_ZERO;
        p.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        if(z) p.DSVFormat=depthFormat;
        p.SampleDesc={world?samples:1,0};
        if(pass!=Shadow) {
            p.NumRenderTargets=1;
            p.RTVFormats[0]=rgba;
        }
        log12("creating {} pipeline",stage);
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&pipelines[pass])),stage);
    };
    auto code=[]<size_t N>(const BYTE(&bytes)[N]) {return D3D12_SHADER_BYTECODE{bytes,N};};
    make(Shadow,"shadow",code(dx::shadowVS),{},{model,1});
    make(WorldPass,"scene",code(dx::sceneVS),code(dx::scenePS),{model,4});
#ifdef TC_DXR_SHADERS
    if(tracing) try {
        make(RayPass,"DXR",code(dx::dxrVS),code(dx::dxrPS),{model,4});
    } catch(const std::runtime_error& error) {
        log12("DXR shader rejected: {}. Using raster lighting",error.what());
        tracing=false;
    }
#endif
    make(Filter,"FXAA",code(dx::postVS),code(dx::postPS),{});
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
void Dx12::copyAtlas(const Atlas& image) {
    constexpr UINT pitch=4*Atlas::width;
    static_assert(pitch%D3D12_TEXTURE_DATA_PITCH_ALIGNMENT==0);
    if(image.pixels.size()!=size_t(Atlas::width)*Atlas::height)
        throw std::runtime_error("DX12: invalid HUD atlas size");
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,Atlas::width,Atlas::height,1,1,
                             rgba,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_NONE};
    atlas=allocate(desc,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_HEAP_TYPE_DEFAULT);
    auto upload=buffer(size_t(pitch)*Atlas::height,D3D12_HEAP_TYPE_UPLOAD);
    write(upload,image.pixels.data(),size_t(pitch)*Atlas::height);
    D3D12_TEXTURE_COPY_LOCATION src{},dst{};
    src.pResource=upload.Get();
    src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint={rgba,Atlas::width,Atlas::height,1,pitch};
    dst.pResource=atlas.Get();
    dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    begin(frames.front());
    list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    barrier(atlas,D3D12_RESOURCE_STATE_COPY_DEST,sampled);
    wait(execute());
    device->CreateShaderResourceView(atlas.Get(),nullptr,cpu(srv,Icons));
}

void Dx12::upload(const MeshData& mesh) {
    wait(submitted);
#ifdef TC_DXR_SHADERS
    rays={};
#endif
    geometry.Reset();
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

void Dx12::resize(UINT w,UINT h) {
    drain();
    width=w;
    height=h;
    // Match the DX11 Lite pixel budget on standard and ultrawide displays.
    const auto scale=lite?std::min(1.,std::sqrt((1440.*810.)/(double(w)*h))):1.;
    sceneW=std::max(1u,UINT(std::lround(scale*w)));
    sceneH=std::max(1u,UINT(std::lround(scale*h)));
    msaa.Reset();
    depth.Reset();
    color.Reset();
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
    log12("allocating {}x{} scene color and depth",sceneW,sceneH);
    color=surface(sceneW,sceneH,rgba,sampled);
    try {
        if(samples>1) msaa=surface(sceneW,sceneH,rgba,renderTarget,samples);
        depth=surface(sceneW,sceneH,depthFormat,D3D12_RESOURCE_STATE_DEPTH_WRITE,samples);
    } catch(const std::runtime_error& error) {
        if(samples==1 || FAILED(device->GetDeviceRemovedReason())) throw;
        // resize() drained the queue. Rebuild sample-dependent pipelines
        // before retrying with a single-sample depth buffer.
        log12("MSAA allocation failed: {}. Retrying at one sample",error.what());
        msaa.Reset();
        samples=1;
        pipelines={};
        root.Reset();
        buildPipelines();
        depth=surface(sceneW,sceneH,depthFormat,D3D12_RESOURCE_STATE_DEPTH_WRITE);
    }
    device->CreateRenderTargetView(msaa?msaa.Get():color.Get(),nullptr,cpu(rtv,buffered));
    device->CreateShaderResourceView(color.Get(),nullptr,cpu(srv,SceneColor));
    device->CreateDepthStencilView(depth.Get(),nullptr,cpu(dsv,1));
    log12("targets ready, HUD {}x{}, samples {}, FXAA, lite={}",w,h,samples,lite);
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
    add(depth);
    add(color);
    add(msaa);
#ifdef TC_DXR_SHADERS
    for(const auto& block:rays.pages) add(block);
    for(const auto& slot:rays.frame) {
        add(slot.tlas);add(slot.scratch);add(slot.instances);add(slot.materials);
    }
#endif
    add(shadow);
    for(const auto& r:output) add(r);
    for(const auto& f:frames) {
        add(f.uniforms);
        add(f.marks);
        add(f.ui);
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
    view.grid.w=1.f/shadowDim;
    if(shadowDim!=shadowSize) {
        const float halfMap=.5f*shadowDim;
        for(int axis:{0,1}) {
            float& offset=view.light.col[3][axis];
            offset=std::round(offset*halfMap)/halfMap;
        }
    }
    if(!frame.ground.empty())
        view.reconnaissance={frame.ground.front().z,frame.ground.front().w,0,0};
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
}
void Dx12::models(const Frame& frame,Pass pass) {
    if(!geometry || frame.draws.empty()) return;
    list->SetPipelineState(pipelines[pass].Get());
    list->IASetVertexBuffers(0,1,&vertices);
    list->IASetIndexBuffer(&indices);
    for(const auto& d:frame.draws) {
        if(pass==Shadow && !d.shadow) continue;
        const ObjectData object{d.model,d.params};
        list->SetGraphicsRoot32BitConstants(1,sizeof(object)/4,&object,0);
        list->DrawIndexedInstanced(d.mesh.indexCount,1,d.mesh.firstIndex,0,0);
    }
}

DrawResult Dx12::draw(const Frame& frame,const std::filesystem::path& path) {
    const UINT w=UINT(frame.scene.viewport.x),h=UINT(frame.scene.viewport.y);
    if(!w || !h) return DrawResult::Skipped;
    const bool changed=w!=width || h!=height;
    if(changed) resize(w,h);
    const UINT index=swap?swap->GetCurrentBackBufferIndex():0;
    const UINT flight=UINT(frameIndex++%buffered);
    auto& f=frames[flight];
    begin(f);
    populate(frame,flight);
    list->SetGraphicsRootSignature(root.Get());
    ID3D12DescriptorHeap* heaps[]={srv.Get()};
    list->SetDescriptorHeaps(1,heaps);
    list->SetGraphicsRootConstantBufferView(0,f.uniforms->GetGPUVirtualAddress());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const auto sun=cpu(dsv,0),z=cpu(dsv,1),scene=cpu(rtv,buffered),target=cpu(rtv,index);

    Pass scenePass=WorldPass;
#ifdef TC_DXR_SHADERS
    if(tracing) try {
        if(buildScene(frame,flight)) scenePass=RayPass;
    } catch(const std::exception& error) {
        log12("RT OFF: {}. Continuing with raster lighting",error.what());
        tracing=false;
        wait(submitted);
        rays={};
    }
#endif
    if(changed) report();
    viewport(shadowDim,shadowDim);
    barrier(shadow,sampled,D3D12_RESOURCE_STATE_DEPTH_WRITE);
    list->OMSetRenderTargets(0,nullptr,FALSE,&sun);
    list->ClearDepthStencilView(sun,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
    models(frame,Shadow);
    barrier(shadow,D3D12_RESOURCE_STATE_DEPTH_WRITE,sampled);

    viewport(sceneW,sceneH);
    if(!msaa) barrier(color,sampled,renderTarget);
    list->OMSetRenderTargets(1,&scene,FALSE,&z);
    list->ClearDepthStencilView(z,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
    list->ClearRenderTargetView(scene,background,0,nullptr);
    bind(0,ShadowMap);
    bind(2,Ground0+flight);
    models(frame,scenePass);
    if(msaa) {
        barrier(msaa,renderTarget,D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
        barrier(color,sampled,D3D12_RESOURCE_STATE_RESOLVE_DEST);
        list->ResolveSubresource(color.Get(),0,msaa.Get(),0,rgba);
        barrier(color,D3D12_RESOURCE_STATE_RESOLVE_DEST,sampled);
        barrier(msaa,D3D12_RESOURCE_STATE_RESOLVE_SOURCE,renderTarget);
    } else barrier(color,renderTarget,sampled);

    // FXAA operates before overlay compositing. Input, text, cursor and
    // icons all remain in output-pixel coordinates on reduced resolutions.
    viewport(w,h);
    const auto& back=output[index];
    if(swap) barrier(back,D3D12_RESOURCE_STATE_PRESENT,renderTarget);
    list->OMSetRenderTargets(1,&target,FALSE,nullptr);
    list->SetPipelineState(pipelines[Filter].Get());
    bind(3,SceneColor);
    list->DrawInstanced(3,1,0,0);
    if(!frame.overlay.empty()) {
        list->SetPipelineState(pipelines[HudPass].Get());
        bind(1,Icons);
        D3D12_VERTEX_BUFFER_VIEW ui{f.ui->GetGPUVirtualAddress(),UINT(frame.overlay.size()*sizeof(OverlayVertex)),
                                    sizeof(OverlayVertex)};
        list->IASetVertexBuffers(0,1,&ui);
        list->DrawInstanced(UINT(frame.overlay.size()),1,0,0);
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

    if(!presented) log12("submitting first frame, {} scene draws, {} overlay vertices",frame.draws.size(),
                         frame.overlay.size());
    f.ticket=execute();
    if(readback || !presented) wait(f.ticket);
    if(swap) {
        if(!presented) log12("calling first Present");
        auto hr=swap->Present(1,0);
        if(FAILED(hr)) check(device->GetDeviceRemovedReason(),"device during Present");
        check(hr,"Present");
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
