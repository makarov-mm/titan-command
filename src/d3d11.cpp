#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <cmath>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include "backend.hpp"
#include "dxshaders.hpp"

namespace tc {
namespace {
using Microsoft::WRL::ComPtr;
using std::to_string;
using Buffer=ComPtr<ID3D11Buffer>;
using Texture=ComPtr<ID3D11Texture2D>;
using Image=ComPtr<ID3D11ShaderResourceView>;
using Target=ComPtr<ID3D11RenderTargetView>;
using Depth=ComPtr<ID3D11DepthStencilView>;
constexpr auto rgba=DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr UINT batchSize=256, alignment=256;
// The SM5 world shader uses object-space coordinates for every material.
// Omit the unreferenced world UV pair. Separate positions and material
// data to keep each allocation below 128 MiB even on Wind Cape.
constexpr UINT streamStride=12;
static_assert(sizeof(Vertex::position)==streamStride && sizeof(Vertex::normal)+sizeof(Vertex::color)==streamStride);
struct ObjectData { Mat4 model; Vec4 params; };
static_assert(sizeof(Uniforms)==720 && sizeof(ObjectData)==80 && sizeof(OverlayVertex)==20);

void log11(const std::string& msg) { gpuLog("DX11: "+msg); }
void check(HRESULT hr,const char* operation) {
    if(SUCCEEDED(hr)) return;
    std::ostringstream error;
    error<<"DX11 "<<operation<<" HRESULT 0x"<<std::hex<<static_cast<unsigned long>(hr);
    gpuLog(error.str());
    throw std::runtime_error(error.str());
}
std::string dimensions(UINT width,UINT height) {return to_string(width)+"x"+to_string(height);}

class D3D11 final:public Backend {
    DeviceRequest request;
    std::string name;
    ComPtr<IDXGIFactory1> factory;
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11DeviceContext1> offsets;
    ComPtr<IDXGISwapChain> swap;
    Texture output,sceneColor,resolvedColor;
    Target canvas,scene;
    Image hdr,shadowMap,atlas,marks;
    Depth depth,shadowDepth;
    ComPtr<ID3D11VertexShader> sceneVS,hudVS,shadowVS,postVS;
    ComPtr<ID3D11PixelShader> scenePS,hudPS,postPS;
    ComPtr<ID3D11InputLayout> worldLayout,hudLayout;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> reversed;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11SamplerState> filter,compare;
    Buffer vertices,attributes,indices,globals,models,ground,hud;
    UINT width{},height{},sw{},sh{},shadow{},groundBytes{},hudBytes{};
    size_t modelBytes{};
    UINT samples=1;
    bool native=false,first=true;
public:
    explicit D3D11(const DeviceRequest& r,const Atlas& a):request(r) {
        open();
        resources(a);
        pipelines();
        log11("renderer initialized");
    }
    ~D3D11() override {
        if(context) {context->ClearState();context->Flush();}
    }
    std::string gpuName() const override {
        return std::string(request.warp?"DX11 WARP":"DX11 "+name)+(sw?" "+dimensions(sw,sh):"");
    }
    void upload(const MeshData& mesh) override {
        log11("uploading compact mesh, "+to_string(mesh.vertices.size())+" vertices, "+
              to_string(mesh.indices.size()/3)+" triangles");
        context->ClearState();
        vertices.Reset();
        attributes.Reset();
        indices.Reset();
        const auto streamBytes=mesh.vertices.size()*streamStride;
        const auto indexBytes=mesh.indices.size()*sizeof(uint32_t);
        // Stream directly into write-combined memory. No temporary packed copy
        // or read-modify-write on mapped memory, including on UMA adapters.
        vertices=buffer(streamBytes,D3D11_BIND_VERTEX_BUFFER);
        attributes=buffer(streamBytes,D3D11_BIND_VERTEX_BUFFER);
        D3D11_MAPPED_SUBRESOURCE map{};
        check(context->Map(vertices.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map),"map positions");
        auto out=static_cast<char*>(map.pData);
        for(const auto& v:mesh.vertices) {
            std::memcpy(out,&v.position,sizeof v.position);
            out+=streamStride;
        }
        context->Unmap(vertices.Get(),0);
        check(context->Map(attributes.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map),"map attributes");
        out=static_cast<char*>(map.pData);
        for(const auto& v:mesh.vertices) {
            std::memcpy(out,&v.normal,sizeof v.normal);
            std::memcpy(out+sizeof v.normal,&v.color,sizeof v.color);
            out+=streamStride;
        }
        context->Unmap(attributes.Get(),0);
        indices=buffer(indexBytes,D3D11_BIND_INDEX_BUFFER,mesh.indices.data());
        modelBytes=2*streamBytes+indexBytes;
        log11("scene upload complete, "+to_string(modelBytes/1024)+" KiB");
    }
    DrawResult draw(const Frame& f,const std::filesystem::path& capture) override;
private:
    void open();
    void pipelines();
    void resources(const Atlas& a);
    void resize(UINT w,UINT h);
    void memory() const;
    void modelPass(const Frame& f,bool cast);
    void readback(const std::filesystem::path& path);
    Buffer buffer(size_t bytes,UINT bind,const void* initial=nullptr);
    void update(ID3D11Buffer* b,const void* src,size_t size);
    Texture texture(UINT w,UINT h,DXGI_FORMAT fmt,UINT bind,const void* pixels=nullptr,UINT count=1);
    void viewport(UINT w,UINT h) {
        const D3D11_VIEWPORT v{0,0,float(w),float(h),0,1};
        context->RSSetViewports(1,&v);
    }
};

void D3D11::open() {
    log11("creating DXGI factory");
    check(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())),"create factory");
    if(!request.warp && request.adapter>=0)
        check(factory->EnumAdapters1(request.adapter,&adapter),"enumerate selected adapter");
    const auto type=request.warp?D3D_DRIVER_TYPE_WARP:adapter?D3D_DRIVER_TYPE_UNKNOWN:D3D_DRIVER_TYPE_HARDWARE;
    constexpr D3D_FEATURE_LEVEL minimum=D3D_FEATURE_LEVEL_11_0;
    log11(request.warp?"creating software WARP device":"creating hardware device");
    check(D3D11CreateDevice(adapter.Get(),type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,&minimum,1,
                            D3D11_SDK_VERSION,&device,nullptr,&context),"create feature level 11_0 device");
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> actual;
    check(device.As(&dxgi),"query DXGI device");
    check(dxgi->GetAdapter(&actual),"query actual adapter");
    check(actual.As(&adapter),"query adapter information");
    DXGI_ADAPTER_DESC1 desc{};
    check(adapter->GetDesc1(&desc),"adapter description");
    if(!request.warp && (desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE))
        throw std::runtime_error("DX11 hardware request resolved to a software adapter");
    char label[512]{};
    WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,label,sizeof label,nullptr,nullptr);
    name=label;
    log11(name+" | device ready FL11_0 SM5, validating color, depth and buffer formats");
    auto verify=[&](DXGI_FORMAT format,UINT needed) {
        UINT flags{};
        check(device->CheckFormatSupport(format,&flags),"check format support");
        if((flags&needed)!=needed) throw std::runtime_error("DX11 unsupported format "+to_string(format));
    };
    verify(rgba,D3D11_FORMAT_SUPPORT_RENDER_TARGET|D3D11_FORMAT_SUPPORT_SHADER_SAMPLE|D3D11_FORMAT_SUPPORT_BLENDABLE);
    verify(DXGI_FORMAT_D32_FLOAT,D3D11_FORMAT_SUPPORT_DEPTH_STENCIL);
    verify(DXGI_FORMAT_R32G32B32A32_FLOAT,D3D11_FORMAT_SUPPORT_BUFFER);
    // UMA and Lite use single-sample hardware targets. The software tier
    // can afford two coverage samples on its much smaller color target.
    UINT support{};
    const auto supported=[&](DXGI_FORMAT format,UINT flags) {
        return SUCCEEDED(device->CheckFormatSupport(format,&support)) && (support&flags)==flags;
    };
    native=!request.lite && !request.warp && desc.DedicatedVideoMemory>=(4ull<<30);
    shadow=request.warp?512:native?3072:1024;
    if(!supported(DXGI_FORMAT_R32_FLOAT,D3D11_FORMAT_SUPPORT_SHADER_SAMPLE_COMPARISON)) shadow=0;
    if((native || request.warp) && supported(rgba,D3D11_FORMAT_SUPPORT_MULTISAMPLE_RESOLVE|D3D11_FORMAT_SUPPORT_MULTISAMPLE_RENDERTARGET)) {
        for(UINT count : {4u,2u}) {
            if(request.warp && count>2) continue;
            UINT color{},depthLevels{};
            if(SUCCEEDED(device->CheckMultisampleQualityLevels(rgba,count,&color)) && color &&
               SUCCEEDED(device->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT,count,&depthLevels)) && depthLevels) {
                samples=count;
                break;
            }
        }
    }
    D3D11_FEATURE_DATA_D3D11_OPTIONS options{};
    if(SUCCEEDED(device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS,&options,sizeof options)) &&
       options.ConstantBufferOffsetting) context.As(&offsets);
    log11(offsets?"formats OK, batched constant uploads":"formats OK, legacy dynamic constants");
}

Buffer D3D11::buffer(size_t bytes,UINT bind,const void* initial) {
    if(!bytes || bytes>UINT_MAX) throw std::runtime_error("Invalid DX11 buffer size");
    D3D11_BUFFER_DESC b{};
    b.ByteWidth=UINT(bytes);
    b.BindFlags=bind;
    b.Usage=initial?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DYNAMIC;
    b.CPUAccessFlags=initial?0:D3D11_CPU_ACCESS_WRITE;
    Buffer result;
    D3D11_SUBRESOURCE_DATA data{initial,0,0};
    check(device->CreateBuffer(&b,initial?&data:nullptr,&result),"create buffer");
    return result;
}
void D3D11::update(ID3D11Buffer* b,const void* src,size_t size) {
    D3D11_MAPPED_SUBRESOURCE map{};
    check(context->Map(b,0,D3D11_MAP_WRITE_DISCARD,0,&map),"map dynamic buffer");
    std::memcpy(map.pData,src,size);
    context->Unmap(b,0);
}

Texture D3D11::texture(UINT w,UINT h,DXGI_FORMAT fmt,UINT bind,const void* pixels,UINT count) {
    D3D11_TEXTURE2D_DESC t{};
    t.Width=w;t.Height=h;t.ArraySize=t.MipLevels=1;
    t.Format=fmt;t.SampleDesc.Count=count;t.BindFlags=bind;
    if(pixels) t.Usage=D3D11_USAGE_IMMUTABLE;
    if(!bind) {t.Usage=D3D11_USAGE_STAGING;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;}
    D3D11_SUBRESOURCE_DATA data{pixels,w*4,0};
    Texture result;
    check(device->CreateTexture2D(&t,pixels?&data:nullptr,&result),"create texture");
    return result;
}
void D3D11::resources(const Atlas& a) {
    log11("creating HUD atlas and uniform buffers");
    if(a.pixels.size()!=size_t(Atlas::width)*Atlas::height) throw std::runtime_error("Invalid HUD atlas");
    auto tex=texture(Atlas::width,Atlas::height,rgba,D3D11_BIND_SHADER_RESOURCE,a.pixels.data());
    check(device->CreateShaderResourceView(tex.Get(),nullptr,&atlas),"create atlas SRV");
    globals=buffer(sizeof(Uniforms),D3D11_BIND_CONSTANT_BUFFER);
    models=buffer(offsets?alignment*batchSize:sizeof(ObjectData),D3D11_BIND_CONSTANT_BUFFER);
    log11("atlas uploaded, shadow size "+to_string(shadow));
    if(shadow) {
        auto z=texture(shadow,shadow,DXGI_FORMAT_R32_TYPELESS,D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE);
        D3D11_DEPTH_STENCIL_VIEW_DESC dsv{};
        dsv.Format=DXGI_FORMAT_D32_FLOAT;
        dsv.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        check(device->CreateDepthStencilView(z.Get(),&dsv,&shadowDepth),"create shadow DSV");
        D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format=DXGI_FORMAT_R32_FLOAT;
        srv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;
        srv.Texture2D.MipLevels=1;
        check(device->CreateShaderResourceView(z.Get(),&srv,&shadowMap),"create shadow SRV");
    }
    log11("shadow resources ready");
}

void D3D11::pipelines() {
    log11("loading embedded shaders");
    auto vs=[&](const auto& code,auto& out) {
        check(device->CreateVertexShader(code,sizeof code,nullptr,&out),"create VS");
    };
    auto ps=[&](const auto& code,auto& out) {
        check(device->CreatePixelShader(code,sizeof code,nullptr,&out),"create PS");
    };
    vs(dx::sceneVS,sceneVS); vs(dx::shadowVS,shadowVS); vs(dx::hudVS,hudVS); vs(dx::postVS,postVS);
    ps(dx::scenePS,scenePS); ps(dx::hudPS,hudPS); ps(dx::postPS,postPS);
    log11("embedded shaders ready, creating pipelines");
    constexpr D3D11_INPUT_ELEMENT_DESC model[]{
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R16G16B16A16_SNORM,1,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        // Shared sceneVS signature retains an unused TEXCOORD. Alias XY.
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,rgba,1,8,D3D11_INPUT_PER_VERTEX_DATA,0}};
    constexpr D3D11_INPUT_ELEMENT_DESC overlay[]{
        {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,rgba,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}};
    check(device->CreateInputLayout(model,4,dx::sceneVS,sizeof dx::sceneVS,&worldLayout),"world layout");
    check(device->CreateInputLayout(overlay,3,dx::hudVS,sizeof dx::hudVS,&hudLayout),"HUD layout");
    D3D11_RASTERIZER_DESC rs{};
    rs.FillMode=D3D11_FILL_SOLID;
    rs.CullMode=D3D11_CULL_NONE;
    rs.DepthClipEnable=TRUE;
    rs.MultisampleEnable=samples>1;
    check(device->CreateRasterizerState(&rs,&raster),"create rasterizer");
    D3D11_DEPTH_STENCIL_DESC depthTest{};
    depthTest.DepthEnable=TRUE;
    depthTest.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;
    depthTest.DepthFunc=D3D11_COMPARISON_GREATER_EQUAL;
    check(device->CreateDepthStencilState(&depthTest,&reversed),"reversed depth");
    D3D11_BLEND_DESC bs{};
    bs.RenderTarget[0]={TRUE,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,
                        D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
    check(device->CreateBlendState(&bs,&blend),"HUD alpha blend");
    D3D11_SAMPLER_DESC samp{};
    samp.AddressU=samp.AddressV=samp.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    samp.MaxAnisotropy=1;
    samp.ComparisonFunc=D3D11_COMPARISON_ALWAYS;
    check(device->CreateSamplerState(&samp,&filter),"linear sampler");
    samp.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    samp.ComparisonFunc=D3D11_COMPARISON_GREATER_EQUAL;
    check(device->CreateSamplerState(&samp,&compare),"shadow comparison");
    log11("pipelines ready");
}

void D3D11::resize(UINT w,UINT h) {
    if(width==w && height==h) return;
    context->ClearState();
    canvas.Reset();output.Reset();scene.Reset();hdr.Reset();depth.Reset();
    sceneColor.Reset();resolvedColor.Reset();
    width=w;height=h;
    // A pixel budget keeps ultrawide displays from paying twice for their
    // aspect ratio. The simulation camera and HUD still use the full client.
    const double pixels=request.warp?1152.*648:request.lite?1440.*810:1920.*1080;
    const double ratio=native?1.:std::min(1.,std::sqrt(pixels/(double(w)*h)));
    sw=std::max(1u,UINT(std::lround(w*ratio)));
    sh=std::max(1u,UINT(std::lround(h*ratio)));
    if(request.window) {
        if(!swap) {
            log11("creating windowed swapchain");
            DXGI_SWAP_CHAIN_DESC desc{};
            desc.BufferDesc.Width=w;desc.BufferDesc.Height=h;desc.BufferDesc.Format=rgba;
            desc.SampleDesc.Count=1;
            desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount=2;
            desc.OutputWindow=request.window;
            desc.Windowed=TRUE;
            desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            check(factory->CreateSwapChain(device.Get(),&desc,&swap),"create swapchain");
            factory->MakeWindowAssociation(request.window,DXGI_MWA_NO_ALT_ENTER);
        } else {
            log11("resizing swapchain");
            check(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0),"resize swapchain");
        }
        check(swap->GetBuffer(0,IID_PPV_ARGS(output.GetAddressOf())),"acquire backbuffer");
        log11("swapchain ready");
    } else output=texture(w,h,rgba,D3D11_BIND_RENDER_TARGET);
    log11("creating render targets");
    check(device->CreateRenderTargetView(output.Get(),nullptr,&canvas),"create native target");
    // Handles a transient allocation failure after resize without throwing
    // away a working hardware device or changing the native HUD size.
    for(;;) {
        try {
            const UINT usage=samples>1?D3D11_BIND_RENDER_TARGET:D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            sceneColor=texture(sw,sh,rgba,usage,nullptr,samples);
            auto z=texture(sw,sh,DXGI_FORMAT_D32_FLOAT,D3D11_BIND_DEPTH_STENCIL,nullptr,samples);
            if(samples>1) resolvedColor=texture(sw,sh,rgba,D3D11_BIND_SHADER_RESOURCE);
            check(device->CreateRenderTargetView(sceneColor.Get(),nullptr,&scene),"create scene RTV");
            check(device->CreateDepthStencilView(z.Get(),nullptr,&depth),"create depth attachment");
            check(device->CreateShaderResourceView(samples>1?resolvedColor.Get():sceneColor.Get(),nullptr,&hdr),"create scene SRV");
            break;
        } catch(const std::runtime_error&) {
            if(samples==1 || FAILED(device->GetDeviceRemovedReason())) throw;
            log11("MSAA target unavailable, retrying single-sample rendering");
            depth.Reset();scene.Reset();hdr.Reset();sceneColor.Reset();resolvedColor.Reset();
            samples=1;
        }
    }
    log11("window "+dimensions(w,h)+" | scene "+dimensions(sw,sh)+" | samples "+to_string(samples)+" | "+
          (request.warp?"phase-corrected upscale":sw==width?"adaptive FXAA":"edge-aware upscale + FXAA")+" | native HUD");
    log11("render targets ready");
}

void D3D11::memory() const {
    // Committed payload sizes, excluding resource padding and driver-private allocations.
    size_t bytes=modelBytes+hudBytes+groundBytes+sizeof(Uniforms)+(offsets?alignment*batchSize:sizeof(ObjectData));
    bytes+=size_t(width)*height*(swap?8:4)+size_t(sw)*sh*(8*samples+(samples>1?4:0))+shadow*shadow*4+Atlas::width*Atlas::height*4;
    log11("estimated resources "+to_string(bytes/1048576.)+" MiB");
    ComPtr<IDXGIAdapter3> budget;
    if(SUCCEEDED(adapter.As(&budget))) {
        for(auto segment:{DXGI_MEMORY_SEGMENT_GROUP_LOCAL,DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL}) {
            DXGI_QUERY_VIDEO_MEMORY_INFO info{};
            if(SUCCEEDED(budget->QueryVideoMemoryInfo(0,segment,&info)))
                log11(std::string(segment==DXGI_MEMORY_SEGMENT_GROUP_LOCAL?"local":"nonlocal")+
                      " DXGI usage/budget MiB "+to_string(info.CurrentUsage/1048576)+"/"+to_string(info.Budget/1048576));
        }
    }
}

void D3D11::modelPass(const Frame& f,bool cast) {
    if(cast) {
        viewport(shadow,shadow);
        context->OMSetRenderTargets(0,nullptr,shadowDepth.Get());
        context->ClearDepthStencilView(shadowDepth.Get(),D3D11_CLEAR_DEPTH,0,0);
    } else {
        viewport(sw,sh);
        context->OMSetRenderTargets(1,scene.GetAddressOf(),depth.Get());
        context->PSSetShaderResources(0,1,shadowMap.GetAddressOf());
        context->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,0,0);
        constexpr float background[]{.09f,.19f,.24f,1};
        context->ClearRenderTargetView(scene.Get(),background);
    }
    context->VSSetShader(cast?shadowVS.Get():sceneVS.Get(),nullptr,0);
    context->PSSetShader(cast?nullptr:scenePS.Get(),nullptr,0);
    // 11.1 supports offsets in blocks of sixteen float4 constants. A full
    // batch fits in 64 KiB. Older 11.0 runtimes use a single dynamic record.
    if(!offsets) context->VSSetConstantBuffers(1,1,models.GetAddressOf());
    for(size_t start=0;start<f.draws.size();start+=batchSize) {
        const UINT n=UINT(std::min<size_t>(batchSize,f.draws.size()-start));
        if(offsets) {
            D3D11_MAPPED_SUBRESOURCE map{};
            check(context->Map(models.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map),"map object transforms");
            for(UINT i=0;i<n;++i) {
                const auto& d=f.draws[start+i];
                const ObjectData record{d.model,d.params};
                std::memcpy(static_cast<char*>(map.pData)+alignment*i,&record,sizeof record);
            }
            context->Unmap(models.Get(),0);
        }
        for(UINT i=0;i<n;++i) {
            const auto& d=f.draws[start+i];
            if(cast && !d.shadow) continue;
            if(offsets) {
                constexpr UINT count=alignment/16;
                const UINT firstConstant=i*count;
                offsets->VSSetConstantBuffers1(1,1,models.GetAddressOf(),&firstConstant,&count);
            } else {
                const ObjectData record{d.model,d.params};
                update(models.Get(),&record,sizeof record);
            }
            context->DrawIndexed(d.mesh.indexCount, d.mesh.firstIndex,0);
        }
    }
}

void D3D11::readback(const std::filesystem::path& path) {
    auto staging=texture(width,height,rgba,0);
    context->CopyResource(staging.Get(),output.Get());
    std::vector<unsigned char> bgra(size_t(width)*height*4);
    D3D11_MAPPED_SUBRESOURCE map{};
    check(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map),"read screenshot");
    for(UINT y=0;y<height;++y) {
        auto row=static_cast<unsigned char*>(map.pData)+size_t(y)*map.RowPitch;
        auto out=bgra.data()+size_t(y)*width*4;
        std::memcpy(out,row,size_t(width)*4);
        for(UINT x=0;x<width;++x) std::swap(out[4*x],out[4*x+2]);
    }
    context->Unmap(staging.Get(),0);
    savePng(path,width,height,bgra.data());
}

DrawResult D3D11::draw(const Frame& f,const std::filesystem::path& capture) {
    const auto w=UINT(f.scene.viewport.x),h=UINT(f.scene.viewport.y);
    if(!w || !h) return DrawResult::Skipped;
    resize(w,h);
    if(first) log11("creating frame buffers for "+to_string(f.draws.size())+" draws");
    Uniforms sceneData=f.scene;
    sceneData.grid.w=shadow?1.f/shadow:0;
    if(!f.ground.empty()) sceneData.reconnaissance={f.ground.front().z,f.ground.front().w,0,0};
    // The camera snaps its light matrix to the default shadow size.
    // Re-align to this device's coarser texels to keep shadows stable.
    if(shadow && shadow!=shadowSize) {
        const float halfMap=.5f*shadow;
        for(int axis : {0,1}) {
            float& offset=sceneData.light.col[3][axis];
            offset=std::round(offset*halfMap)/halfMap;
        }
    }
    sceneData.viewport.z*=float(height)/sh;
    update(globals.Get(),&sceneData,sizeof sceneData);

    const size_t records=f.ground.size()*sizeof(Vec4),ui=f.overlay.size()*sizeof(OverlayVertex);
    if(records>groundBytes) {
        marks.Reset();
        const size_t bytes=records+sizeof(Vec4)*(f.ground.size()/4);
        ground=buffer(bytes,D3D11_BIND_SHADER_RESOURCE);
        groundBytes=UINT(bytes);
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
        view.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        view.Buffer.NumElements=groundBytes/sizeof(Vec4);
        check(device->CreateShaderResourceView(ground.Get(),&view,&marks),"create marks view");
    }
    if(ui>hudBytes) {
        hud=buffer(ui+ui/4,D3D11_BIND_VERTEX_BUFFER);
        hudBytes=UINT(ui+ui/4);
    }
    if(ui) update(hud.Get(),f.overlay.data(),ui);
    if(records) update(ground.Get(),f.ground.data(),records);
    if(first) log11("frame buffers ready, submitting passes");
    ID3D11ShaderResourceView* inputs[]{nullptr,atlas.Get(),records?marks.Get():nullptr,nullptr};
    context->PSSetShaderResources(0,4,inputs);
    ID3D11SamplerState* samplers[]{filter.Get(),compare.Get()};
    context->PSSetSamplers(0,2,samplers);
    context->RSSetState(raster.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetConstantBuffers(0,1,globals.GetAddressOf());
    context->PSSetConstantBuffers(0,1,globals.GetAddressOf());
    context->OMSetDepthStencilState(reversed.Get(),0);
    context->OMSetBlendState(nullptr,nullptr,UINT_MAX);
    context->IASetInputLayout(worldLayout.Get());
    context->IASetIndexBuffer(indices.Get(),DXGI_FORMAT_R32_UINT,0);
    constexpr UINT strides[]{streamStride,streamStride},starts[]{0,0},hudSize=sizeof(OverlayVertex),zero=0;
    ID3D11Buffer* streams[]{vertices.Get(),attributes.Get()};
    context->IASetVertexBuffers(0,2,streams,strides,starts);
    if(shadow && !f.draws.empty()) modelPass(f,true);
    modelPass(f,false);
    viewport(w,h);
    context->OMSetRenderTargets(1,canvas.GetAddressOf(),nullptr);
    if(samples>1) context->ResolveSubresource(resolvedColor.Get(),0,sceneColor.Get(),0,rgba);
    context->OMSetDepthStencilState(nullptr,0);
    context->IASetInputLayout(nullptr);
    context->VSSetShader(postVS.Get(),nullptr,0);
    context->PSSetShader(postPS.Get(),nullptr,0);
    context->PSSetShaderResources(3,1,hdr.GetAddressOf());
    context->Draw(3,0);
    if(ui) {
        context->OMSetBlendState(blend.Get(),nullptr,UINT_MAX);
        context->IASetInputLayout(hudLayout.Get());
        context->IASetVertexBuffers(0,1,hud.GetAddressOf(),&hudSize,&zero);
        context->VSSetShader(hudVS.Get(),nullptr,0);
        context->PSSetShader(hudPS.Get(),nullptr,0);
        context->Draw(UINT(f.overlay.size()),0);
    }
    auto result=DrawResult::Presented;
    if(!capture.empty()) {
        try {readback(capture);}
        catch(const std::exception& e) {
            if(!swap) throw;
            log11(std::string("capture failed: ")+e.what());
            result=DrawResult::CaptureFailed;
        }
    }
    if(swap) {
        if(first) log11("presenting first frame");
        const auto hr=swap->Present(1,0);
        if(FAILED(hr)) {
            check(device->GetDeviceRemovedReason(),"device removal");
            check(hr,"present");
        }
    }
    if(first) {memory();first=false;}
    return result;
}
} // namespace

std::unique_ptr<Backend> makeD3D11(const DeviceRequest& r,const Atlas& atlas) {
    return std::make_unique<D3D11>(r,atlas);
}
} // namespace tc
