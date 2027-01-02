#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include "rays.hpp"
#include "batches.hpp"
#include "benchmark.hpp"
#include <memory>
#include <mutex>
#include "finish_map.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <stdexcept>

namespace tc {
namespace {
using Texture=id<MTLTexture>;
using Buffer=id<MTLBuffer>;
using Pipeline=id<MTLRenderPipelineState>;
using Command=id<MTLCommandBuffer>;
using Encoder=id<MTLRenderCommandEncoder>;
constexpr auto colorFormat=MTLPixelFormatBGRA8Unorm;
// Linear scene light and world height, then half-resolution sky visibility.
constexpr auto sceneFormat=MTLPixelFormatRGBA16Float, shadeFormat=MTLPixelFormatRG8Unorm;
constexpr auto depthFormat=MTLPixelFormatDepth32Float;

void require(bool ok,const std::string& stage,NSError* error=nil) {
    if(!ok) throw std::runtime_error("Metal: "+stage+(error?": "+std::string(error.localizedDescription.UTF8String):""));
}

// Presentation callbacks can arrive out of order or outlive the renderer.
// Retain a small sorted tail across batches and a fixed-size histogram.
struct MetalCadence {
    std::mutex mutex;
    FrameTimes intervals;
    std::array<double,64> pending{};
    size_t count{};
    unsigned warmup=5,over20{},late{};
    double previous{};

    void flush(size_t keep) {
        std::sort(pending.begin(),pending.begin()+count);
        for(size_t i=0;i<count-keep;++i) {
            const double t=pending[i];
            if(t<=previous) { ++late; continue; }
            if(warmup) --warmup;
            else if(previous) {
                const double ms=1000.*(t-previous);
                intervals.add(ms);
                if(ms>20.) ++over20;
            }
            previous=t;
        }
        std::copy_n(pending.begin()+count-keep,keep,pending.begin());
        count=keep;
    }
    void add(double t) {
        std::lock_guard lock(mutex);
        pending[count++]=t;
        if(count==pending.size()) flush(8);
    }
    void report() {
        std::lock_guard lock(mutex);
        flush(0);
        if(!intervals.count) {
            gpuLog("Metal: insufficient presentation timestamps");
            return;
        }
        gpuLog(std::format("Display: {} intervals, {:.2f} FPS, p95 {:.1f} ms, p99 {:.1f} ms, >20 ms: {}, max {:.2f} ms, late: {}",
            intervals.count,intervals.fps(),intervals.percentile(95),intervals.percentile(99),over20,intervals.maximum,late));
    }
};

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
        Buffer grid,overlay,models,sprites;
    } frames[metalFrames];
    InstanceBatches batches;
    unsigned slot{};
    std::shared_ptr<MetalCadence> presentationTimes;
    Pipeline shadow,reflection,scene,sprite,hud,rayPipeline,surfacePipeline;
    Pipeline fadingScene,fadingSurface;
    Pipeline ambient,bloom,widen,finishing;
    // Images of the screen-space passes. They share the size of the world,
    // which can be smaller than the display.
    Texture images[post::Display],sceneDepth,sceneMulti,smallShadow;
    post::Extent world{};
    bool adaptive=false,testingQuality=false;
    // Pixel budgets for the world and lighting at each quality step.
    struct Budget { int world,light; };
    static constexpr Budget budgets[]={{518400,207360},{640000,280000},{900000,400000},
                                      {1250000,540000},{1650000,675000},{2100000,810000},{2800000,900000}};
    static constexpr int initialLevel=3, captureLevel=5;
    int level=captureLevel,measured=0,slow=0,fast=0,minimumScale=60;
    double lastEnd=0;
    id<MTLComputePipelineState> lighting;
    Texture surface,normals,surfaceDepth,visibility,radiance;
    std::unique_ptr<MetalRays> rays;
    bool traced=false,fullRT=false,submitted=false;
    id<MTLDepthStencilState> depth,tested,noDepth;
    id<MTLSamplerState> linear,compare,point,repeat;
    Texture finishMap;

    // Tileable pressed metal. RG stores tangent normals, B the grain and
    // A machining marks. Build once, then filter all four together on the GPU.
    void makeFinishMap() {
        const FinishMap finish;
        constexpr auto size=FinishMap::size;
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
            width:size height:size mipmapped:YES];
        desc.usage=MTLTextureUsageShaderRead;
        finishMap=[device newTextureWithDescriptor:desc];
        require(finishMap!=nil,"material normal map");
        [finishMap replaceRegion:MTLRegionMake2D(0,0,size,size) mipmapLevel:0
                       withBytes:finish.pixels.data() bytesPerRow:size*4];
        auto cmd=[queue commandBuffer];
        auto blit=[cmd blitCommandEncoder];
        require(blit!=nil,"material mipmaps");
        [blit generateMipmapsForTexture:finishMap];
        [blit endEncoding];
        [cmd commit];
        [cmd waitUntilCompleted];
        require(cmd.status==MTLCommandBufferStatusCompleted,"material mipmaps",cmd.error);
    }
    Texture atlas,shadowMap,mirror,mirrorDepth,multi,offscreen;
    Buffer vertices,indices;
    int width{},height{},samples=1;
    std::filesystem::path folder;
    // Several pipelines share the same translated stage or specialize it.
    NSMutableDictionary<NSString*,id<MTLLibrary>>* libraries=[NSMutableDictionary dictionary];

    id<MTLFunction> shader(const std::string& name,bool fade=false) {
        const auto path=folder/(name+".metal");
        NSError* error=nil;
        auto key=[NSString stringWithUTF8String:path.c_str()];
        id<MTLLibrary> library=libraries[key];
        if(!library) {
            auto code=[NSString stringWithContentsOfFile:key encoding:NSUTF8StringEncoding error:&error];
            require(code!=nil,"reading "+name,error);
            library=[device newLibraryWithSource:code options:nil error:&error];
            require(library!=nil,"compiling "+name,error);
            libraries[key]=library;
        }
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
        const bool overlay=name=="hud", effect=name=="sprite", light=name=="widen";
        const bool screen=light || name=="ambient" || name=="bloom" || name=="finish";
        auto desc=[MTLRenderPipelineDescriptor new];
        desc.vertexFunction=shader(screen?"post.vert":name=="surface"?"scene.vert":name+".vert");
        if(!screen && !overlay) desc.depthAttachmentPixelFormat=depthFormat;
        desc.rasterSampleCount=count;
        auto layout=[MTLVertexDescriptor vertexDescriptor];
        // Vertex slots 0 and 1 hold ViewData and Model in the translated shaders.
        auto attr=[&](int i,MTLVertexFormat format,size_t offset) {
            layout.attributes[i].format=format;
            layout.attributes[i].offset=offset;
            layout.attributes[i].bufferIndex=2;
        };
        layout.layouts[2].stride=overlay?sizeof(OverlayVertex):sizeof(titan::Vertex);
        if(overlay) {
            attr(0,MTLVertexFormatFloat2,0);
            attr(1,MTLVertexFormatFloat2,8);
            attr(2,MTLVertexFormatUChar4Normalized,16);
        } else if(!effect) {
            attr(0,MTLVertexFormatFloat3,0);
            attr(1,MTLVertexFormatShort4Normalized,12);
            if(name!="shadow") {
                attr(2,MTLVertexFormatFloat2,20);
                attr(3,MTLVertexFormatUChar4Normalized,28);
            }
        }
        if(!screen && !effect) desc.vertexDescriptor=layout;
        if(name!="shadow") {
            desc.fragmentFunction=shader(rt?"scene.rt.frag":light?"bloom.frag":name+".frag",fade);
            auto color=desc.colorAttachments[0];
            color.pixelFormat=overlay || name=="finish"?colorFormat:name=="ambient"?shadeFormat:sceneFormat;
            if(name=="surface") {
                color.pixelFormat=MTLPixelFormatRGBA32Float;
                desc.colorAttachments[1].pixelFormat=MTLPixelFormatRGBA16Float;
            }
            if(overlay || effect || light) {
                color.blendingEnabled=YES;
                color.sourceRGBBlendFactor=overlay?MTLBlendFactorSourceAlpha:MTLBlendFactorOne;
                color.sourceAlphaBlendFactor=MTLBlendFactorOne;
                color.destinationRGBBlendFactor=light?MTLBlendFactorOne:MTLBlendFactorOneMinusSourceAlpha;
                color.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
            }
            // Alpha of the scene is the height of the opaque surface.
            if(effect) color.writeMask=MTLColorWriteMaskRed|MTLColorWriteMaskGreen|MTLColorWriteMaskBlue;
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
        if(!r.lite) {
            // Reserve bandwidth for reflections in the interactive adaptive
            // path. Full RT, raster and stills retain the highest coverage.
            const bool interactiveRT=r.rt && !r.fullRT && r.window && device.supportsRaytracing &&
                                     [device supportsFamily:MTLGPUFamilyApple9];
            if(interactiveRT && [device supportsTextureSampleCount:2]) samples=2;
            else samples=[device supportsTextureSampleCount:4]?4:[device supportsTextureSampleCount:2]?2:1;
        }
        shadow=pipeline("shadow");
        reflection=pipeline("reflection");
        scene=pipeline("scene",samples);
        sprite=pipeline("sprite",samples);
        ambient=pipeline("ambient");
        bloom=pipeline("bloom");
        widen=pipeline("widen");
        finishing=pipeline("finish",samples);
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
                    adaptive=!fullRT && r.window;
                }
                catch(const std::exception& e) { disableRays(e.what()); }
            } else gpuLog("Metal: ray queries unavailable, using raster lighting");
        }
        libraries=nil;
        auto z=[MTLDepthStencilDescriptor new];
        noDepth=[device newDepthStencilStateWithDescriptor:z];
        z.depthCompareFunction=MTLCompareFunctionGreaterEqual;
        tested=[device newDepthStencilStateWithDescriptor:z];
        z.depthWriteEnabled=YES;
        depth=[device newDepthStencilStateWithDescriptor:z];
        auto sampler=[MTLSamplerDescriptor new];
        point=[device newSamplerStateWithDescriptor:sampler];
        sampler.minFilter=sampler.magFilter=MTLSamplerMinMagFilterLinear;
        sampler.compareFunction=MTLCompareFunctionGreaterEqual;
        compare=[device newSamplerStateWithDescriptor:sampler];
        sampler.compareFunction=MTLCompareFunctionNever;
        linear=[device newSamplerStateWithDescriptor:sampler];
        sampler.sAddressMode=sampler.tAddressMode=MTLSamplerAddressModeRepeat;
        sampler.mipFilter=MTLSamplerMipFilterLinear;
        repeat=[device newSamplerStateWithDescriptor:sampler];
        require(depth && tested && noDepth && linear && point && compare && repeat,"sampler or depth state");
        makeFinishMap();
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
            width:Atlas::width height:Atlas::height mipmapped:NO];
        desc.usage=MTLTextureUsageShaderRead;
        atlas=[device newTextureWithDescriptor:desc];
        require(atlas!=nil,"HUD atlas");
        [atlas replaceRegion:MTLRegionMake2D(0,0,Atlas::width,Atlas::height) mipmapLevel:0
                  withBytes:sheet.pixels.data() bytesPerRow:Atlas::width*4];
        shadowMap=target(shadowSize,shadowSize,depthFormat,1,true);
        if(r.measureDisplay) presentationTimes=std::make_shared<MetalCadence>();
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
        if(!f.particles.empty()) {
            const size_t bytes=f.particles.size()*sizeof(Particle);
            reserve(current.sprites,bytes);
            std::memcpy(current.sprites.contents,f.particles.data(),bytes);
        }
        reserve(current.models,std::max(size_t(1),f.draws.size())*sizeof(ModelInstance));
        batches.prepare(f,static_cast<ModelInstance*>(current.models.contents));
    }
    void disableRays(const std::string& reason) {
        gpuLog("Metal: falling back to raster lighting: "+reason);
        // The other submission may still reference the acceleration structures.
        // drain() also processes errors and quality changes, which can re-enter here.
        for(auto& frame:frames) [frame.command waitUntilCompleted];
        rays.reset();
        rayPipeline=nil;
        surfacePipeline=nil;
        fadingSurface=fadingScene=nil;
        smallShadow=nil;
        lighting=nil;
        surface=normals=surfaceDepth=visibility=radiance=nil;
        traced=adaptive=false;
        if(width) worldTargets(width,height);
    }
    void upload(const MeshData& mesh) override {
        drain();
        rays.reset();
        require(!mesh.vertices.empty() && !mesh.indices.empty(),"empty geometry");
        batches.upload(mesh);
        vertices=buffer(mesh.vertices);
        indices=buffer(mesh.indices);
    }
    void worldTargets(int w,int h) {
        world={uint32_t(w),uint32_t(h)};
        for(int i=0;i<post::Display;++i) {
            const auto size=post::extent(i,world);
            images[i]=target(size.width,size.height,i==post::Shade?shadeFormat:sceneFormat,1,true);
        }
        sceneDepth=target(w,h,depthFormat,samples);
        if(samples>1) sceneMulti=target(w,h,sceneFormat,samples);
    }
    void qualityTargets() {
        const auto budget=budgets[level];
        const double pixels=double(width)*height;
        auto dims=[&](int limit,double floorScale=0.) {
            double scale=std::clamp(std::sqrt(limit/pixels),floorScale,1.);
            return std::pair{std::max(1,int(std::round(scale*width))),std::max(1,int(std::round(scale*height)))};
        };
        auto [w,h]=dims(adaptive?budget.world:width*height,adaptive?minimumScale*.01:0.);
        auto [x,y]=dims(fullRT?width*height:budget.light);
        if(adaptive && level<initialLevel && !smallShadow)
            smallShadow=target(shadowSize/2,shadowSize/2,depthFormat,1,true);
        if(!sceneDepth || world.width!=unsigned(w) || world.height!=unsigned(h)) worldTargets(w,h);
        if(surface && surface.width==NSUInteger(x) && surface.height==NSUInteger(y)) return;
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
        mirror=mirrorDepth=nil;
        if(samples>1) multi=target(w,h,colorFormat,samples);
        if(!rayPipeline) return worldTargets(w,h);
        measured=slow=fast=0;
        lastEnd=0;
        // Start with a conservative workload until GPU timing is available.
        level=adaptive?initialLevel:captureLevel;
        try { qualityTargets(); }
        catch(const std::exception& e) { disableRays(e.what()); }
    }
    // With coverage samples the encoder draws into them and resolves to color.
    Encoder pass(Command cmd,Pipeline state,Texture z,Texture color=nil,Texture coverage=nil,
                 MTLLoadAction load=MTLLoadActionClear) {
        auto desc=[MTLRenderPassDescriptor renderPassDescriptor];
        if(z) {
            auto d=desc.depthAttachment;
            d.texture=z;
            d.clearDepth=0;
            d.loadAction=MTLLoadActionClear;
            d.storeAction=state==shadow?MTLStoreActionStore:MTLStoreActionDontCare;
        }
        if(color) {
            auto a=desc.colorAttachments[0];
            a.loadAction=load;
            a.clearColor=MTLClearColorMake(0,0,0,0);
            if(state==surfacePipeline) {
                auto b=desc.colorAttachments[1];
                b.loadAction=MTLLoadActionClear;
                b.storeAction=MTLStoreActionStore;
                b.texture=normals;
            }
            a.texture=coverage?coverage:color;
            if(coverage) a.resolveTexture=color;
            a.storeAction=coverage?MTLStoreActionMultisampleResolve:MTLStoreActionStore;
        }
        auto encoder=[cmd renderCommandEncoderWithDescriptor:desc];
        require(encoder!=nil,"starting render pass");
        [encoder setRenderPipelineState:state];
        [encoder setDepthStencilState:z?depth:noDepth];
        if(state==shadow) [encoder setDepthBias:-1.25f slopeScale:-1.8f clamp:0];
        return encoder;
    }
    void objects(Encoder encoder,const Frame& f,const Uniforms& view,bool casters,bool prepass=false) {
        if(f.draws.empty() || !vertices || !indices || !frames[slot].models) return;
        [encoder setVertexBuffer:vertices offset:0 atIndex:2];
        [encoder setVertexBytes:&view length:sizeof(view) atIndex:0];
        [encoder setVertexBuffer:frames[slot].models offset:0 atIndex:1];
        if(!casters) {
            [encoder setFragmentTexture:finishMap atIndex:8];
            [encoder setFragmentSamplerState:repeat atIndex:8];
        }
        bool fade=false;
        const auto count=casters?batches.casters.size():batches.groups.size();
        for(size_t i=0;i<count;++i) {
            const auto& draw=batches.groups[casters?batches.casters[i]:i];
            const auto instances=casters?draw.count:draw.visible;
            if(!instances) continue;
            const bool debrisDraw=draw.fading;
            if(traced && !casters && fade!=debrisDraw) {
                fade=debrisDraw;
                Pipeline solid=prepass?surfacePipeline:rayPipeline;
                Pipeline debris=prepass?fadingSurface:fadingScene;
                [encoder setRenderPipelineState:fade?debris:solid];
            }
            [encoder setVertexBufferOffset:draw.first*sizeof(ModelInstance) atIndex:1];
            [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:draw.mesh.indexCount
                indexType:MTLIndexTypeUInt32 indexBuffer:indices indexBufferOffset:draw.mesh.firstIndex*4ull
                instanceCount:instances];
        }
    }
    void trace(Command cmd,const Frame& f,Uniforms view,Buffer grid,Texture shadowTexture) {
        // The prepass filters waves at the lighting resolution, even when
        // the scene already renders below the display resolution.
        view.viewport.z*=view.viewport.x/float(surface.width);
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
        // Leave the compositor a margin before the 16.67 ms deadline.
        // Demand sustained headroom before increasing the render targets.
        slow+=ms>15.4;
        fast+=ms<10.8;
        ++measured;
        int next=level;
        const bool overloaded=slow>=3 && slow*6>=measured;
        if(overloaded) next=std::max(0,level-(ms>25.?2:1));
        else if(measured>=90 && fast>=83 && level+1<int(std::size(budgets)) &&
                (world.width<unsigned(width) || surface.width<NSUInteger(width))) ++next;
        if(next!=level) {
            // A second submission may still be using the old targets.
            // Ignore its timing instead of stalling the command queue.
            level=next;
            lastEnd=0;
            try { qualityTargets(); }
            catch(const std::exception& e) { disableRays(e.what()); }
        }
        if(measured>=90 || overloaded) measured=slow=fast=0;
    }
    bool finish(Submission& frame) {
        auto completed=frame.command;
        if(!completed) return true;
        [completed waitUntilCompleted];
        frame.command=nil;
        if(completed.status==MTLCommandBufferStatusCompleted) {
            if(frame.rt && adaptive && !testingQuality && frame.quality==level) adapt(completed);
            return true;
        }
        NSError* error=completed.error;
        // A removed device cannot run even the raster fallback. For timeouts
        // and driver failures, try disabling ray queries before rebuilding.
        if([error.domain isEqualToString:MTLCommandBufferErrorDomain] &&
           (
#if defined(__x86_64__)
            error.code==MTLCommandBufferErrorDeviceRemoved ||
#endif
            error.code==MTLCommandBufferErrorAccessRevoked ||
            (!frame.rt && (error.code==MTLCommandBufferErrorTimeout || error.code==MTLCommandBufferErrorInternal))))
            throw DeviceLost(std::format("Metal GPU execution ({}): {}",error.code,error.localizedDescription.UTF8String));
        if(!frame.rt) require(false,"GPU execution",error);
        disableRays(error?error.localizedDescription.UTF8String:"GPU execution failed");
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
        if(presentationTimes) presentationTimes->report();
    }

    DrawResult draw(const Frame& f,const std::filesystem::path& path) override {
        auto view=f.scene;
        const int w=int(view.viewport.x),h=int(view.viewport.y);
        if(w<=0 || h<=0) return DrawResult::Skipped;
        // Compare presets at the same internal resolution. Ignore in-flight
        // samples from the opposite side of the test boundary as well.
        const bool beginTest=!testingQuality && f.testingQuality;
        if(testingQuality!=f.testingQuality) {
            testingQuality=f.testingQuality;
            measured=slow=fast=0;
            lastEnd=0;
        }
        auto& current=frames[slot];
        finish(current);
        const int floorScale=std::clamp(f.minimumScale,40,100);
        if(width!=w || height!=h) {
            drain();
            minimumScale=floorScale;
            resize(w,h);
        } else if(adaptive && minimumScale!=floorScale) {
            drain();
            minimumScale=floorScale;
            measured=slow=fast=0;
            lastEnd=0;
            try { qualityTargets(); }
            catch(const std::exception& e) { disableRays(e.what()); }
        }
        if(beginTest && adaptive)
            gpuLog(std::format("Graphics test: fixed {}x{} world, {}x{} lighting",
                world.width,world.height,surface.width,surface.height));
        stream(current,f);
        auto drawable=[layer nextDrawable];
        if(layer && !drawable) {
            // A skipped frame doesn't rotate slots. Check pending submissions
            // for a real device error even when no drawable becomes available.
            drain();
            return DrawResult::Skipped;
        }
        Texture output=layer?drawable.texture:offscreen;
        auto cmd=[queue commandBuffer];
        traced=false;
        if(rayPipeline) {
            try {
                if(!rays) rays=std::make_unique<MetalRays>(device);
                auto light=view.light;
                const bool reduced=adaptive && level<initialLevel;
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
        auto shadowTexture=traced && adaptive && level<initialLevel?smallShadow:shadowMap;
        auto e=pass(cmd,shadow,shadowTexture);
        if(view.limits.z<.5f) objects(e,f,view,true);
        [e endEncoding];
        auto grid=current.grid;
        const auto native=view;
        view.viewport.z*=float(w)/world.width;
        view.viewport.x=world.width;
        view.viewport.y=world.height;
        if(traced) trace(cmd,f,view,grid,shadowTexture);
        else {
            // Allocate the planar targets only for raster frames, including
            // a runtime fallback when ray queries fail after a resize.
            if(!mirror) {
                mirror=target((w+1)/2,(h+1)/2,sceneFormat,1,true);
                mirrorDepth=target((w+1)/2,(h+1)/2,depthFormat);
            }
            e=pass(cmd,reflection,mirrorDepth,mirror);
            [e setFragmentBytes:&view length:sizeof(view) atIndex:0];
            [e setFragmentBuffer:grid offset:0 atIndex:3];
            if(view.limits.w<.5f && !f.ground.empty()) objects(e,f,view,true);
            [e endEncoding];
        }
        e=pass(cmd,traced?rayPipeline:scene,sceneDepth,images[post::Scene],sceneMulti);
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
        if(!f.particles.empty()) {
            [e setRenderPipelineState:sprite];
            [e setDepthStencilState:tested];
            [e setVertexBytes:&native length:sizeof(native) atIndex:0];
            [e setVertexBuffer:current.sprites offset:0 atIndex:2];
            [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:f.particles.size()];
        }
        [e endEncoding];
        const Pipeline stages[]={ambient,bloom,widen,finishing};
        for(const auto& step:post::passes(view,world,{uint32_t(w),uint32_t(h)})) {
            const bool last=step.target==post::Display;
            const auto load=step.shader==post::Shader::Widen?MTLLoadActionLoad:MTLLoadActionDontCare;
            e=pass(cmd,stages[int(step.shader)],nil,last?output:images[step.target],last?multi:nil,load);
            const int sources[]={step.source,post::Bloom,post::Shade};
            for(int i=0;i<(last?3:1);++i) {
                [e setFragmentTexture:images[sources[i]] atIndex:i];
                [e setFragmentSamplerState:linear atIndex:i];
            }
            [e setFragmentBytes:&step.params length:sizeof(step.params) atIndex:1];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            if(!last) [e endEncoding];
        }
        // The interface shares the last pass, at the resolution of the display.
        if(!f.overlay.empty()) {
            [e setRenderPipelineState:hud];
            [e setVertexBytes:&native length:sizeof(native) atIndex:0];
            [e setFragmentBytes:&native length:sizeof(native) atIndex:0];
            [e setFragmentBuffer:grid offset:0 atIndex:3];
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
                    if(shown.presentedTime>0.) times->add(shown.presentedTime);
                }];
            }
            if(traced && adaptive && windowView.window.screen.maximumFramesPerSecond>60)
                [cmd presentDrawable:drawable afterMinimumDuration:1./60.];
            else [cmd presentDrawable:drawable];
        }
        [cmd commit];
        current.command=cmd;
        current.rt=traced;
        current.quality=testingQuality?-1:level;
        slot=(slot+1)%metalFrames;
        // Retry a failed first frame or screenshot once with raster lighting.
        if((!submitted || readback) && !finish(current)) return draw(f,path);
        submitted=true;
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
