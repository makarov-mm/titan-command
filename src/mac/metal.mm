#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include "rays.hpp"
#include <format>
#include <cstring>
#include <stdexcept>

namespace tc {
namespace {
using Texture=id<MTLTexture>;
using Buffer=id<MTLBuffer>;
using Pipeline=id<MTLRenderPipelineState>;
using Command=id<MTLCommandBuffer>;
using Encoder=id<MTLRenderCommandEncoder>;
constexpr auto colorFormat=MTLPixelFormatBGRA8Unorm;
constexpr auto depthFormat=MTLPixelFormatDepth32Float;

void require(bool ok,const std::string& stage,NSError* error=nil) {
    if(!ok) throw std::runtime_error("Metal: "+stage+(error?": "+std::string(error.localizedDescription.UTF8String):""));
}

struct Metal final:Backend {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    CAMetalLayer* layer;
    __weak NSView* windowView;
    CALayer* previousLayer;
    bool previouslyLayerBacked{};
    // Alternate CPU-written buffers. GPU-only resources use tracked hazards
    // on one command queue, so submissions may share them.
    struct Submission {
        Command command;
        bool rt{};
        int quality{};
        Buffer grid,overlay,models;
    } frames[metalFrames];
    struct alignas(256) Model { Mat4 transform; Vec4 params; };
    unsigned slot{};
    NSMutableArray<NSNumber*>* presentationTimes;
    Pipeline shadow,reflection,scene,hud,rayPipeline,surfacePipeline;
    Pipeline fadingScene,fadingSurface,upscale;
    Texture worldColor,worldDepth,worldMulti,smallShadow;
    // Pixel budgets for the world and lighting at each quality step.
    struct Budget { int world,light; };
    static constexpr Budget budgets[]={{640000,280000},{900000,400000},{1250000,540000},
                                      {1650000,675000},{2100000,810000},{2800000,900000}};
    int level=4,measured=0,slow=0,fast=0;
    double lastEnd=0;
    id<MTLComputePipelineState> lighting;
    Texture surface,normals,surfaceDepth,visibility,radiance;
    std::unique_ptr<MetalRays> rays;
    bool traced=false,fullRT=false;
    id<MTLDepthStencilState> depth,noDepth;
    id<MTLSamplerState> linear,compare,point;
    Texture atlas,shadowMap,mirror,mirrorDepth,sceneDepth,multi,offscreen;
    Buffer vertices,indices;
    int width{},height{},samples=1;
    std::filesystem::path folder;

    id<MTLFunction> shader(const std::string& name,bool fade=false) {
        const auto path=folder/(name+".metal");
        NSError* error=nil;
        auto code=[NSString stringWithContentsOfFile:[NSString stringWithUTF8String:path.c_str()]
                                           encoding:NSUTF8StringEncoding error:&error];
        require(code!=nil,"reading "+name,error);
        auto library=[device newLibraryWithSource:code options:nil error:&error];
        require(library!=nil,"compiling "+name,error);
        if(name=="surface.frag" || name=="scene.rt.frag") {
            auto values=[MTLFunctionConstantValues new];
            [values setConstantValue:&fade type:MTLDataTypeBool atIndex:0];
            auto fn=[library newFunctionWithName:@"main0" constantValues:values error:&error];
            require(fn!=nil,"specializing "+name,error);
            return fn;
        }
        auto fn=[library newFunctionWithName:@"main0"];
        require(fn!=nil,"entry point for "+name);
        return fn;
    }

    Pipeline pipeline(const std::string& name,int count=1,bool rt=false,bool fade=false) {
        const bool overlay=name=="hud";
        auto desc=[MTLRenderPipelineDescriptor new];
        desc.vertexFunction=shader(name=="surface"?"scene.vert":name+".vert");
        desc.depthAttachmentPixelFormat=depthFormat;
        desc.rasterSampleCount=count;
        auto layout=[MTLVertexDescriptor vertexDescriptor];
        // Vertex slots 0 and 1 hold ViewData and Model in the translated shaders.
        auto attr=[&](int i,MTLVertexFormat format,int offset) {
            layout.attributes[i].format=format;
            layout.attributes[i].offset=offset;
            layout.attributes[i].bufferIndex=2;
        };
        layout.layouts[2].stride=overlay?sizeof(OverlayVertex):sizeof(titan::Vertex);
        if(overlay) {
            attr(0,MTLVertexFormatFloat2,0);
            attr(1,MTLVertexFormatFloat2,8);
            attr(2,MTLVertexFormatUChar4Normalized,16);
        } else {
            attr(0,MTLVertexFormatFloat3,0);
            if(name!="shadow") {
                attr(1,MTLVertexFormatShort4Normalized,12);
                attr(2,MTLVertexFormatFloat2,20);
                attr(3,MTLVertexFormatUChar4Normalized,28);
            }
        }
        if(name!="scale") desc.vertexDescriptor=layout;
        if(name!="shadow") {
            desc.fragmentFunction=shader(rt?"scene.rt.frag":name+".frag",fade);
            auto color=desc.colorAttachments[0];
            color.pixelFormat=colorFormat;
            if(name=="surface") {
                color.pixelFormat=MTLPixelFormatRGBA32Float;
                desc.colorAttachments[1].pixelFormat=MTLPixelFormatRGBA16Float;
            }
            if(overlay) {
                color.blendingEnabled=YES;
                color.sourceRGBBlendFactor=MTLBlendFactorSourceAlpha;
                color.sourceAlphaBlendFactor=MTLBlendFactorOne;
                color.destinationRGBBlendFactor=color.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
            }
        }
        NSError* error=nil;
        auto state=[device newRenderPipelineStateWithDescriptor:desc error:&error];
        require(state!=nil,"pipeline "+name,error);
        return state;
    }

    Texture target(int w,int h,MTLPixelFormat format,int count=1,bool sampled=false) {
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:w height:h mipmapped:NO];
        const bool transient=(format==depthFormat || count>1) && !sampled;
        desc.storageMode=transient && [device supportsFamily:MTLGPUFamilyApple1]?
                         MTLStorageModeMemoryless:MTLStorageModePrivate;
        desc.usage=sampled?MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead:MTLTextureUsageRenderTarget;
        if(count>1) {
            desc.textureType=MTLTextureType2DMultisample;
            desc.sampleCount=count;
        }
        auto result=[device newTextureWithDescriptor:desc];
        require(result!=nil,"allocating render target");
        return result;
    }

    Metal(const DeviceRequest& r,const Atlas& sheet):folder(r.root/"shaders") {
        device=MTLCreateSystemDefaultDevice();
        require(device!=nil,"no compatible GPU");
        queue=[device newCommandQueue];
        require(queue!=nil,"command queue");
        if(!r.lite) samples=[device supportsTextureSampleCount:4]?4:[device supportsTextureSampleCount:2]?2:1;
        shadow=pipeline("shadow");
        reflection=pipeline("reflection");
        scene=pipeline("scene",samples);
        hud=pipeline("hud",samples);
        if(r.rt) {
            if(device.supportsRaytracing && [device supportsFamily:MTLGPUFamilyApple9]) {
                fullRT=r.fullRT;
                try {
                    NSError* error=nil;
                    lighting=[device newComputePipelineStateWithFunction:shader("lighting.comp") error:&error];
                    require(lighting!=nil,"ray lighting pipeline",error);
                    surfacePipeline=pipeline("surface");
                    rayPipeline=pipeline("scene",samples,true);
                    fadingScene=pipeline("scene",samples,true,true);
                    fadingSurface=pipeline("surface",1,false,true);
                    if(!fullRT && r.window) upscale=pipeline("scale",samples);
                }
                catch(const std::exception& e) { disableRays(e.what()); }
            } else gpuLog("Metal: ray queries unavailable, using raster lighting");
        }
        auto z=[MTLDepthStencilDescriptor new];
        noDepth=[device newDepthStencilStateWithDescriptor:z];
        z.depthCompareFunction=MTLCompareFunctionGreaterEqual;
        z.depthWriteEnabled=YES;
        depth=[device newDepthStencilStateWithDescriptor:z];
        auto sampler=[MTLSamplerDescriptor new];
        point=[device newSamplerStateWithDescriptor:sampler];
        sampler.minFilter=sampler.magFilter=MTLSamplerMinMagFilterLinear;
        sampler.compareFunction=MTLCompareFunctionGreaterEqual;
        compare=[device newSamplerStateWithDescriptor:sampler];
        sampler.compareFunction=MTLCompareFunctionNever;
        linear=[device newSamplerStateWithDescriptor:sampler];
        require(depth && noDepth && linear && point && compare,"sampler or depth state");
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
            width:Atlas::width height:Atlas::height mipmapped:NO];
        desc.usage=MTLTextureUsageShaderRead;
        atlas=[device newTextureWithDescriptor:desc];
        require(atlas!=nil,"HUD atlas");
        [atlas replaceRegion:MTLRegionMake2D(0,0,Atlas::width,Atlas::height) mipmapLevel:0
                  withBytes:sheet.pixels.data() bytesPerRow:Atlas::width*4];
        shadowMap=target(shadowSize,shadowSize,depthFormat,1,true);
        if(r.measureDisplay) presentationTimes=[NSMutableArray array];
        if(r.window) {
            NSView* view=(__bridge NSView*)r.window;
            windowView=view;
            previousLayer=view.layer;
            previouslyLayerBacked=view.wantsLayer;
            layer=[CAMetalLayer layer];
            layer.device=device;
            layer.pixelFormat=colorFormat;
            layer.framebufferOnly=NO; // F12 copies the resolved drawable.
            view.layer=layer;
            view.wantsLayer=YES;
        }
    }

    template<class T> Buffer buffer(const std::vector<T>& data) {
        const T empty{};
        auto result=[device newBufferWithBytes:data.empty()?&empty:data.data()
                         length:std::max<size_t>(1,data.size())*sizeof(T) options:MTLResourceStorageModeShared];
        require(result!=nil,"allocating GPU buffer");
        return result;
    }
    // Retire a slot before writing any shared data in it. A larger battle
    // grows the buffers, then all three passes reuse the uploaded transforms.
    void reserve(Buffer __strong& dst,size_t bytes) {
        if(dst.length>=bytes) return;
        dst=[device newBufferWithLength:std::bit_ceil(bytes) options:MTLResourceStorageModeShared];
        require(dst!=nil,"allocating frame buffer");
    }
    void stream(Submission& current,const Frame& f) {
        const size_t gridBytes=f.ground.size()*sizeof(Vec4);
        reserve(current.grid,std::max(gridBytes,sizeof(Vec4)));
        if(gridBytes) std::memcpy(current.grid.contents,f.ground.data(),gridBytes);
        else std::memset(current.grid.contents,0,sizeof(Vec4));
        if(!f.overlay.empty()) {
            const size_t bytes=f.overlay.size()*sizeof(OverlayVertex);
            reserve(current.overlay,bytes);
            std::memcpy(current.overlay.contents,f.overlay.data(),bytes);
        }
        reserve(current.models,std::max(size_t(1),f.draws.size())*sizeof(Model));
        auto models=static_cast<Model*>(current.models.contents);
        for(size_t i=0;i<f.draws.size();++i) {
            models[i].transform=f.draws[i].model;
            models[i].params=f.draws[i].params;
        }
    }
    void disableRays(const std::string& reason) {
        gpuLog("Metal: falling back to raster lighting: "+reason);
        rays.reset();
        rayPipeline=nil;
        surfacePipeline=nil;
        fadingSurface=fadingScene=upscale=nil;
        worldColor=worldDepth=worldMulti=smallShadow=nil;
        lighting=nil;
        surface=normals=surfaceDepth=visibility=radiance=nil;
        traced=false;
    }
    void upload(const MeshData& mesh) override {
        drain();
        rays.reset();
        require(!mesh.vertices.empty() && !mesh.indices.empty(),"empty geometry");
        vertices=buffer(mesh.vertices);
        indices=buffer(mesh.indices);
    }
    void qualityTargets() {
        const auto budget=budgets[level];
        const double pixels=double(width)*height;
        auto dims=[&](int limit) {
            double scale=std::min(1.,std::sqrt(limit/pixels));
            return std::pair{std::max(1,int(std::round(scale*width))),std::max(1,int(std::round(scale*height)))};
        };
        auto [w,h]=dims(upscale?budget.world:width*height);
        auto [x,y]=dims(fullRT?width*height:budget.light);
        if(upscale && level<2 && !smallShadow)
            smallShadow=target(shadowSize/2,shadowSize/2,depthFormat,1,true);
        if(w<width || h<height) {
            worldColor=target(w,h,colorFormat,1,true);
            worldDepth=target(w,h,depthFormat,samples);
            if(samples>1) worldMulti=target(w,h,colorFormat,samples);
        } else worldColor=worldDepth=worldMulti=nil;
        gpuLog(std::format("Metal RT: {}x{} world, {}x{} lighting",w,h,x,y));
        surface=target(x,y,MTLPixelFormatRGBA32Float,1,true);
        normals=target(x,y,MTLPixelFormatRGBA16Float,1,true);
        surfaceDepth=target(x,y,depthFormat);
        auto writable=[&](MTLPixelFormat format) {
            auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:x height:y mipmapped:NO];
            desc.storageMode=MTLStorageModePrivate;
            desc.usage=MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;
            auto texture=[device newTextureWithDescriptor:desc];
            require(texture!=nil,"allocating lighting target");
            return texture;
        };
        visibility=writable(MTLPixelFormatRG8Unorm);
        radiance=writable(MTLPixelFormatRGBA16Float);
    }
    void resize(int w,int h) {
        width=w;
        height=h;
        if(layer) layer.drawableSize=CGSizeMake(w,h);
        else offscreen=target(w,h,colorFormat);
        mirror=target((w+1)/2,(h+1)/2,colorFormat,1,true);
        mirrorDepth=target((w+1)/2,(h+1)/2,depthFormat);
        sceneDepth=target(w,h,depthFormat,samples);
        if(samples>1) multi=target(w,h,colorFormat,samples);
        if(rayPipeline) {
            measured=slow=fast=0;
            lastEnd=0;
            // Start with a conservative workload until GPU timing is available.
            level=upscale?2:4;
            try { qualityTargets(); }
            catch(const std::exception& e) { disableRays(e.what()); }
        }
    }
    Encoder pass(Command cmd,Pipeline state,Texture z,Texture color=nil) {
        auto desc=[MTLRenderPassDescriptor renderPassDescriptor];
        auto d=desc.depthAttachment;
        d.texture=z;
        d.clearDepth=0;
        d.loadAction=MTLLoadActionClear;
        d.storeAction=state==shadow?MTLStoreActionStore:MTLStoreActionDontCare;
        if(color) {
            auto a=desc.colorAttachments[0];
            a.loadAction=MTLLoadActionClear;
            const bool finalPass=state==scene || state==rayPipeline || state==upscale;
            if(state==surfacePipeline) {
                auto b=desc.colorAttachments[1];
                b.loadAction=MTLLoadActionClear;
                b.storeAction=MTLStoreActionStore;
                b.texture=normals;
            }
            a.clearColor=finalPass?MTLClearColorMake(.09,.19,.24,1):MTLClearColorMake(0,0,0,0);
            if(finalPass && multi) {
                a.texture=color==worldColor?worldMulti:multi;
                a.resolveTexture=color;
                a.storeAction=MTLStoreActionMultisampleResolve;
            } else {
                a.texture=color;
                a.storeAction=MTLStoreActionStore;
            }
        }
        auto encoder=[cmd renderCommandEncoderWithDescriptor:desc];
        require(encoder!=nil,"starting render pass");
        [encoder setRenderPipelineState:state];
        [encoder setDepthStencilState:depth];
        if(state==shadow) [encoder setDepthBias:-1.25f slopeScale:-1.8f clamp:0];
        return encoder;
    }
    void objects(Encoder encoder,const Frame& f,const Uniforms& view,bool casters,bool prepass=false) {
        [encoder setVertexBuffer:vertices offset:0 atIndex:2];
        [encoder setVertexBytes:&view length:sizeof(view) atIndex:0];
        [encoder setVertexBuffer:frames[slot].models offset:0 atIndex:1];
        bool fade=false;
        for(size_t i=0;i<f.draws.size();++i) {
            const auto& draw=f.draws[i];
            const bool debrisDraw=draw.params.y<0;
            if(traced && !casters && fade!=debrisDraw) {
                fade=debrisDraw;
                Pipeline solid=prepass?surfacePipeline:rayPipeline;
                Pipeline debris=prepass?fadingSurface:fadingScene;
                [encoder setRenderPipelineState:fade?debris:solid];
            }
            if(casters && !draw.shadow) continue;
            [encoder setVertexBufferOffset:i*sizeof(Model) atIndex:1];
            [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:draw.mesh.indexCount
                indexType:MTLIndexTypeUInt32 indexBuffer:indices indexBufferOffset:draw.mesh.firstIndex*4ull];
        }
    }
    void trace(Command cmd,const Frame& f,Uniforms view,Buffer grid,Texture shadowTexture) {
        view.viewport.x=surface.width;
        view.viewport.y=surface.height;
        auto pre=pass(cmd,surfacePipeline,surfaceDepth,surface);
        [pre setFragmentBytes:&view length:sizeof(view) atIndex:0];
        [pre setFragmentBuffer:grid offset:0 atIndex:3];
        objects(pre,f,view,false,true);
        [pre endEncoding];
        auto compute=[cmd computeCommandEncoder];
        require(compute!=nil,"creating ray encoder");
        [compute setComputePipelineState:lighting];
        [compute setTexture:surface atIndex:0];
        [compute setTexture:normals atIndex:1];
        [compute setTexture:visibility atIndex:2];
        [compute setTexture:radiance atIndex:3];
        [compute setTexture:shadowTexture atIndex:4];
        [compute setSamplerState:compare atIndex:4];
        [compute setBytes:&view length:sizeof(view) atIndex:0];
        [compute setBuffer:grid offset:0 atIndex:3];
        rays->bind(compute,vertices,indices);
        [compute dispatchThreads:MTLSizeMake(surface.width,surface.height,1)
            threadsPerThreadgroup:MTLSizeMake(8,8,1)];
        [compute endEncoding];
    }
    void adapt(Command completed) {
        // Consecutive command buffers overlap. Measure completion intervals
        // and exclude idle time when the CPU or display is the bottleneck.
        const double end=completed.GPUEndTime;
        const double ms=1000.*(end-std::max(lastEnd,completed.GPUStartTime));
        if(end<=lastEnd) return;
        const bool warmup=lastEnd==0.;
        lastEnd=end;
        if(warmup || ms<=0.) return;
        // A synchronized display can produce 16.67 ms intervals even when
        // there is headroom. Ignore isolated stalls and refresh jitter.
        slow+=ms>17.8;
        fast+=ms<11.5;
        ++measured;
        int next=level;
        if(slow>=3) next=std::max(0,level-1);
        else if(measured>=45 && fast>=40 && level+1<int(std::size(budgets)) &&
                (worldColor || (level<4 && surface.width<NSUInteger(width)))) ++next;
        if(next!=level) {
            // A second submission may still be using the old targets.
            // Ignore its timing instead of stalling the command queue.
            level=next;
            lastEnd=0;
            try { qualityTargets(); }
            catch(const std::exception& e) { disableRays(e.what()); }
        }
        if(measured>=45 || slow>=3) measured=slow=fast=0;
    }
    bool finish(Submission& frame) {
        auto completed=frame.command;
        if(!completed) return true;
        [completed waitUntilCompleted];
        frame.command=nil;
        if(completed.status==MTLCommandBufferStatusCompleted) {
            if(frame.rt && upscale && frame.quality==level) adapt(completed);
            return true;
        }
        if(!frame.rt) require(false,"GPU execution",completed.error);
        disableRays(completed.error?completed.error.localizedDescription.UTF8String:"GPU execution failed");
        return false;
    }
    void drain() { for(auto& frame:frames) finish(frame); }
    ~Metal() override {
        for(auto& frame:frames) [frame.command waitUntilCompleted];
        NSView* view=windowView;
        if(view && layer && view.layer==layer) {
            view.layer=previousLayer;
            view.wantsLayer=previouslyLayerBacked;
        }
        if(!presentationTimes) return;
        // A hidden or discarded drawable reports zero. The display callback
        // can outlive the renderer, so it only holds the array, never this.
        NSArray<NSNumber*>* snapshot;
        @synchronized(presentationTimes) { snapshot=[presentationTimes copy]; }
        std::vector<double> times;
        for(NSNumber* t in snapshot) times.push_back(t.doubleValue);
        std::sort(times.begin(),times.end());
        if(times.size()<7) {
            gpuLog("Metal: insufficient presentation timestamps");
            return;
        }
        std::vector<double> dt;
        for(size_t i=6;i<times.size();++i) dt.push_back(1000.*(times[i]-times[i-1]));
        std::sort(dt.begin(),dt.end());
        const size_t n=dt.size();
        gpuLog(std::format("Display: {} intervals, {:.2f} FPS, p95 {:.2f} ms, p99 {:.2f} ms, >20 ms: {}",
            n,n/(times.back()-times[5]),dt[(95*n-1)/100],dt[(99*n-1)/100],
            dt.end()-std::upper_bound(dt.begin(),dt.end(),20.)));
    }

    DrawResult draw(const Frame& f,const std::filesystem::path& path) override {
        auto view=f.scene;
        const int w=int(view.viewport.x),h=int(view.viewport.y);
        if(w<=0 || h<=0) return DrawResult::Skipped;
        const bool first=!width;
        auto& current=frames[slot];
        finish(current);
        if(width!=w || height!=h) {
            drain();
            resize(w,h);
        }
        stream(current,f);
        auto drawable=[layer nextDrawable];
        if(layer && !drawable) return DrawResult::Skipped;
        Texture output=layer?drawable.texture:offscreen;
        if(!f.ground.empty()) view.reconnaissance={f.ground.front().z,f.ground.front().w,0,0};
        auto cmd=[queue commandBuffer];
        traced=false;
        if(rayPipeline) {
            try {
                if(!rays) rays=std::make_unique<MetalRays>(device);
                auto light=view.light;
                const bool reduced=upscale && level<2;
                if(reduced) {
                    constexpr float halfMap=shadowSize*.25f;
                    for(int axis:{0,1}) {
                        float& offset=light.col[3][axis];
                        offset=std::round(offset*halfMap)/halfMap;
                    }
                }
                traced=rays->prepare(cmd,f,light,vertices,indices,slot);
                if(traced && reduced) {
                    view.light=light;
                    view.grid.w*=2;
                }
            } catch(const std::exception& e) {
                cmd=[queue commandBuffer];
                disableRays(e.what());
            }
        }
        // Contact rays still resolve near-field detail at the lower shadow budget.
        auto shadowTexture=traced && upscale && level<2?smallShadow:shadowMap;
        auto e=pass(cmd,shadow,shadowTexture);
        objects(e,f,view,true);
        [e endEncoding];
        auto grid=current.grid;
        const bool scaled=traced && worldColor;
        const auto native=view;
        if(scaled) {
            view.viewport.z*=float(w)/worldColor.width;
            view.viewport.x=worldColor.width;
            view.viewport.y=worldColor.height;
        }
        if(traced) trace(cmd,f,view,grid,shadowTexture);
        else {
            e=pass(cmd,reflection,mirrorDepth,mirror);
            if(!f.ground.empty()) objects(e,f,view,true);
            [e endEncoding];
        }
        e=pass(cmd,traced?rayPipeline:scene,scaled?worldDepth:sceneDepth,scaled?worldColor:output);
        [e setFragmentBytes:&view length:sizeof(view) atIndex:0];
        [e setFragmentBuffer:grid offset:0 atIndex:3];
        [e setFragmentTexture:shadowTexture atIndex:1];
        [e setFragmentSamplerState:compare atIndex:1];
        if(traced) {
            [e setFragmentTexture:surface atIndex:5];
            [e setFragmentSamplerState:point atIndex:5];
            [e setFragmentTexture:visibility atIndex:6];
            [e setFragmentSamplerState:linear atIndex:6];
            [e setFragmentTexture:radiance atIndex:7];
            [e setFragmentSamplerState:point atIndex:7];
        }
        else {
            [e setFragmentTexture:mirror atIndex:4];
            [e setFragmentSamplerState:linear atIndex:4];
        }
        objects(e,f,view,false);
        if(scaled) {
            [e endEncoding];
            e=pass(cmd,upscale,sceneDepth,output);
            [e setDepthStencilState:noDepth];
            [e setFragmentTexture:worldColor atIndex:0];
            [e setFragmentSamplerState:linear atIndex:0];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [e setVertexBytes:&native length:sizeof(native) atIndex:0];
            [e setFragmentBytes:&native length:sizeof(native) atIndex:0];
            [e setFragmentBuffer:grid offset:0 atIndex:3];
        }
        if(!f.overlay.empty()) {
            [e setRenderPipelineState:hud];
            [e setDepthStencilState:noDepth];
            [e setVertexBuffer:current.overlay offset:0 atIndex:2];
            [e setFragmentTexture:atlas atIndex:2];
            [e setFragmentSamplerState:linear atIndex:2];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:f.overlay.size()];
        }
        [e endEncoding];
        Buffer readback=nil;
        const size_t stride=(w*4+255)&~255;
        if(!path.empty()) {
            readback=[device newBufferWithLength:stride*h options:MTLResourceStorageModeShared];
            require(readback!=nil,"allocating screenshot buffer");
            auto blit=[cmd blitCommandEncoder];
            [blit copyFromTexture:output sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                sourceSize:MTLSizeMake(w,h,1) toBuffer:readback destinationOffset:0
                destinationBytesPerRow:stride destinationBytesPerImage:stride*h];
            [blit endEncoding];
        }
        if(drawable) {
            if(auto times=presentationTimes) {
                [drawable addPresentedHandler:^(id<MTLDrawable> shown) {
                    if(shown.presentedTime>0.) {
                        @synchronized(times) { [times addObject:@(shown.presentedTime)]; }
                    }
                }];
            }
            if(traced && upscale && windowView.window.screen.maximumFramesPerSecond>60)
                [cmd presentDrawable:drawable afterMinimumDuration:1./60.];
            else [cmd presentDrawable:drawable];
        }
        [cmd commit];
        current.command=cmd;
        current.rt=traced;
        current.quality=level;
        slot=(slot+1)%metalFrames;
        // Retry a failed first frame or screenshot once with raster lighting.
        if((first || readback) && !finish(current)) return draw(f,path);
        if(readback) {
            auto bytes=static_cast<unsigned char*>(readback.contents);
            if(stride!=size_t(w)*4) for(int y=1;y<h;++y) std::memmove(bytes+y*w*4,bytes+y*stride,w*4);
            try { savePng(path,w,h,bytes); }
            catch(...) { if(!layer) throw; return DrawResult::CaptureFailed; }
        }
        return DrawResult::Presented;
    }
    bool rayTracing() const override {return traced;}
    std::string gpuName() const override {
        const bool rt=width?traced:rayPipeline!=nil;
        std::string name=rt?(fullRT?"Metal RT Full | ":"Metal RT | "):"Metal | ";
        name+=device.name.UTF8String;
        if(width) name+=std::format(" | {}x{}",width,height);
        if(samples>1) name+=std::format(" | {}x MSAA",samples);
        return name;
    }
};
}
std::unique_ptr<Backend> makeMetal(const DeviceRequest& r,const Atlas& atlas) {
    return std::make_unique<Metal>(r,atlas);
}
}
