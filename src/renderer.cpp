#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#include <vulkan/vulkan.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "backend.hpp"
#include "adaptive.hpp"
#include "batches.hpp"
#include "finish_map.hpp"
#include <format>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <functional>
#include <string>
#include <span>
#include <bit>
#include <unordered_map>

namespace tc {
namespace fs = std::filesystem;
namespace {
void require(bool ok, const std::string& reason) {
    if (!ok) throw std::runtime_error(reason);
}
void check(VkResult r, const char* op) {
    if(r==VK_SUCCESS) return;
    const auto error=std::string(op)+" failed (VkResult "+std::to_string(int(r))+")";
    if(r==VK_ERROR_DEVICE_LOST || r==VK_ERROR_SURFACE_LOST_KHR) throw DeviceLost(error);
    throw std::runtime_error(error);
}
#define VKCHECK(expr) check((expr), #expr)

template<class Fn>
struct ScopeExit {
    Fn cleanup;
    explicit ScopeExit(Fn fn):cleanup(fn) {}
    ScopeExit(const ScopeExit&)=delete;
    ~ScopeExit() { cleanup(); }
};



struct Buffer {
    VkBuffer handle{};
    VkDeviceMemory memory{};
    void* cpu{};
    VkDeviceSize size{};
};
struct Image {
    VkImage handle{};
    VkImageView view{};
    VkDeviceMemory memory{};
};
constexpr uint32_t finishMipCount=std::bit_width(unsigned(FinishMap::size));
constexpr VkFormat colorFormat=VK_FORMAT_B8G8R8A8_UNORM, depthFormat=VK_FORMAT_D32_SFLOAT;
// Linear scene light and world height, then half-resolution sky visibility.
// Blending and filtering of both formats is mandatory in Vulkan.
constexpr VkFormat sceneFormat=VK_FORMAT_R16G16B16A16_SFLOAT, shadeFormat=VK_FORMAT_R8G8_UNORM;

bool presentationSupport(VkPhysicalDevice gpu,VkSurfaceKHR surface,VkSurfaceCapabilitiesKHR& caps) {
    const auto available=[](VkResult result) {
        if(result==VK_ERROR_SURFACE_LOST_KHR || result==VK_ERROR_DEVICE_LOST)
            check(result,"Query presentation surface");
        return result==VK_SUCCESS;
    };
    if(!available(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu,surface,&caps)) ||
       !(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT) ||
       !(caps.supportedCompositeAlpha&VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) return false;
    uint32_t count=0;
    if(!available(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,nullptr)) || !count) return false;
    std::vector<VkSurfaceFormatKHR> formats(count);
    if(!available(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,formats.data()))) return false;
    return std::any_of(formats.begin(),formats.begin()+count,[](auto f){
        return f.format==colorFormat && f.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    });
}

bool supportsSwapchain(VkPhysicalDevice gpu,VkSurfaceKHR surface) {
    uint32_t count=0;
    if(vkEnumerateDeviceExtensionProperties(gpu,nullptr,&count,nullptr)!=VK_SUCCESS || !count) return false;
    std::vector<VkExtensionProperties> extensions(count);
    if(vkEnumerateDeviceExtensionProperties(gpu,nullptr,&count,extensions.data())!=VK_SUCCESS) return false;
    VkSurfaceCapabilitiesKHR caps{};
    return std::any_of(extensions.begin(),extensions.begin()+count,[](const auto& ext) {
        return std::strcmp(ext.extensionName,VK_KHR_SWAPCHAIN_EXTENSION_NAME)==0;
    }) && presentationSupport(gpu,surface,caps);
}

int deviceRank(VkPhysicalDeviceType type) {
    switch(type) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 3;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 2;
        case VK_PHYSICAL_DEVICE_TYPE_CPU: return 0;
        default: return 1;
    }
}

void transition(VkCommandBuffer cmd, VkImage image, VkImageAspectFlags aspect,
                VkImageLayout before, VkImageLayout after, VkAccessFlags src, VkAccessFlags dst,
                VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask=src;
    b.dstAccessMask=dst;
    b.oldLayout=before;
    b.newLayout=after;
    b.image=image;
    b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    b.subresourceRange={aspect,0,VK_REMAINING_MIP_LEVELS,0,1};
    vkCmdPipelineBarrier(cmd,srcStage,dstStage,0,0,nullptr,0,nullptr,1,&b);
}
} // namespace

struct RayScene;
struct Vulkan final:Backend {
    std::unique_ptr<RayScene> rays;
    bool useRays=false;
    VkPipeline rayPipeline{};
    bool rayTracing() const override { return useRays; }
    std::string gpuName() const override {
        const auto mode=rays?"Vulkan 1.3 RT":"Vulkan 1.3 raster";
        if(!extent.width) return std::format("{} | {}",mode,props.deviceName);
        return std::format("{} | {} | {}x{}",mode,props.deviceName,extent.width,extent.height);
    }
    void upload(const MeshData& m) override {uploadGeometry(m);}
    DrawResult draw(const Frame& f,const fs::path& path) override {return render(f,path);}
    HWND window{};
    fs::path shaders;
    VkInstance instance{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice physical{};
    VkPhysicalDeviceProperties props{};
    VkDevice device{};
    uint32_t family{};
    VkQueue queue{};
    VkCommandPool pool{};
    VkCommandBuffer cmd{};
    VkFence fence{};
    VkSemaphore acquired{};
    std::vector<VkSemaphore> complete;
    VkSwapchainKHR swap{};
    std::vector<VkImage> backbuffers;
    VkExtent2D extent{};
    post::Extent world{};
    AdaptiveResolution adaptive;
    VkQueryPool timing{};
    uint32_t timestampBits{},shadowDim=shadowSize;
    bool timed=false,adjusting=false;
    VkSampleCountFlagBits samples{VK_SAMPLE_COUNT_1_BIT};
    VkSampleCountFlagBits displaySamples{VK_SAMPLE_COUNT_1_BIT};
    // The interface is drawn into multisampled display colors. Its slanted
    // edges and icons are plain triangles.
    Image images[post::ImageCount],display,depth,msaa,shadow,atlas,finishMap,reflection,reflectionDepth;
    VkExtent2D reflectionExtent{};
    VkSampler point{},linear{},repeat{};
    VkDescriptorSetLayout descriptors{};
    VkDescriptorPool descriptorPool{};
    VkDescriptorSet set{};
    VkPipelineLayout layout{};
    VkPipeline scenePipeline{},shadowPipeline{},reflectionPipeline{},hudPipeline{},spritePipeline{};
    // One set per source image of a screen-space pass.
    VkDescriptorSetLayout postDescriptors{};
    VkDescriptorPool postPool{};
    VkDescriptorSet postSets[post::Display]{};
    VkPipelineLayout postLayout{};
    VkPipeline ambientPipeline{},bloomPipeline{},widenPipeline{},finishPipeline{};
    Buffer vertices,indices,uniforms,ui,sprites,readback,marks,models;
    InstanceBatches batches;

    void init(const DeviceRequest&,const Atlas&);
    ~Vulkan();
    void resize(uint32_t w, uint32_t h);
    void sceneTargets(post::Extent size,uint32_t shadowWidth);
    void adjust(bool testing,int minimum);
    void cleanupTargets();
    void bindResources();
    enum class Blend { Opaque, Alpha, Premultiplied, Add };
    struct Look {
        VkFormat format=sceneFormat;
        Blend blend=Blend::Opaque;
        bool sampled=false; // drawn into a multisampled target
    };
    VkPipeline pipeline(const std::string& vertex,const std::string& fragment,Look look);
    void bindPost();
    void bindTargets();
    void filter(const post::Pass& pass);
    void postprocess(const Frame& frame);
    DrawResult render(const Frame& frame,const fs::path& path);
    enum class Pass { Shadow, Reflection, Scene };
    void modelPass(const Frame& frame,Pass pass);
    void uploadGeometry(const MeshData& mesh);

    uint32_t memoryType(uint32_t mask,VkMemoryPropertyFlags flags,VkMemoryPropertyFlags prefer=0) {
        VkPhysicalDeviceMemoryProperties mem{};
        vkGetPhysicalDeviceMemoryProperties(physical,&mem);
        uint32_t fallback=mem.memoryTypeCount;
        for (uint32_t i=0;i<mem.memoryTypeCount;++i) {
            const auto properties=mem.memoryTypes[i].propertyFlags;
            if (!(mask&(1u<<i)) || (properties&flags)!=flags) continue;
            if ((properties&prefer)==prefer) return i;
            if (fallback==mem.memoryTypeCount) fallback=i;
        }
        if (fallback<mem.memoryTypeCount) return fallback;
        throw std::runtime_error("No compatible GPU memory type.");
    }
    void allocate(Buffer& b,VkDeviceSize bytes,VkBufferUsageFlags usage,bool host=true) {
        b.size=bytes;
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size=bytes;
        info.usage=usage;
        VkBuffer handle{};
        VKCHECK(vkCreateBuffer(device,&info,nullptr,&handle));
        b.handle=handle;
        VkMemoryRequirements req;
        vkGetBufferMemoryRequirements(device,b.handle,&req);
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        VkMemoryAllocateFlagsInfo flags{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO};
        flags.flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
        if(usage&VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) a.pNext=&flags;
        a.allocationSize=req.size;
        a.memoryTypeIndex=memoryType(req.memoryTypeBits,host?
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT:VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            &b==&readback ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0);
        VkDeviceMemory memory{};
        VKCHECK(vkAllocateMemory(device,&a,nullptr,&memory));
        b.memory=memory;
        VKCHECK(vkBindBufferMemory(device,b.handle,b.memory,0));
        if (host) {
            void* mapped{};
            VKCHECK(vkMapMemory(device,b.memory,0,bytes,0,&mapped));
            b.cpu=mapped;
        }
    }
    void release(Buffer& b) {
        if (b.cpu) vkUnmapMemory(device,b.memory);
        vkDestroyBuffer(device,b.handle,nullptr);
        vkFreeMemory(device,b.memory,nullptr);
        b={};
    }
    void create(Image& im,uint32_t w,uint32_t h,VkFormat format,VkImageUsageFlags use,
                VkSampleCountFlagBits aa=VK_SAMPLE_COUNT_1_BIT,uint32_t mips=1) {
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType=VK_IMAGE_TYPE_2D;
        ci.format=format;
        ci.extent={w,h,1};
        ci.mipLevels=mips;
        ci.arrayLayers=1;
        ci.samples=aa;
        ci.usage=use;
        VKCHECK(vkCreateImage(device,&ci,nullptr,&im.handle));
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(device,im.handle,&req);
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        a.allocationSize=req.size;
        a.memoryTypeIndex=memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        VKCHECK(vkAllocateMemory(device,&a,nullptr,&im.memory));
        VKCHECK(vkBindImageMemory(device,im.handle,im.memory,0));
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image=im.handle;
        vi.format=format;
        vi.viewType=VK_IMAGE_VIEW_TYPE_2D;
        vi.subresourceRange={VkImageAspectFlags(format==depthFormat?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT),0,mips,0,1};
        VKCHECK(vkCreateImageView(device,&vi,nullptr,&im.view));
    }
    void release(Image& im) {
        vkDestroyImageView(device,im.view,nullptr);
        vkDestroyImage(device,im.handle,nullptr);
        vkFreeMemory(device,im.memory,nullptr);
        im={};
    }
    void begin() {
        VKCHECK(vkResetCommandPool(device,pool,0));
        VkCommandBufferBeginInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        info.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VKCHECK(vkBeginCommandBuffer(cmd,&info));
    }
    void flush() {
        VKCHECK(vkEndCommandBuffer(cmd));
        VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        s.commandBufferCount=1;
        s.pCommandBuffers=&cmd;
        VKCHECK(vkQueueSubmit(queue,1,&s,VK_NULL_HANDLE));
        VKCHECK(vkQueueWaitIdle(queue));
    }
};

#include "vulkan_rays.inc"

void Vulkan::init(const DeviceRequest& request,const Atlas& tex) {
    const auto hwnd=request.window;
    const auto& folder=request.root;
    window=hwnd;
    shaders=folder/"shaders";
    const char* exts[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion=VK_API_VERSION_1_3;
    app.pApplicationName="Titan Command";
    VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ic.pApplicationInfo=&app;
    ic.enabledExtensionCount=window?2:0;
    ic.ppEnabledExtensionNames=exts;
    gpuLog("Vulkan: creating instance (1.3)");
    VKCHECK(vkCreateInstance(&ic,nullptr,&instance));
    gpuLog("Vulkan: instance ready, probing presentation and formats");
    if (window) {
        VkWin32SurfaceCreateInfoKHR surfaceInfo{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
        surfaceInfo.hwnd=hwnd;
        surfaceInfo.hinstance=GetModuleHandleW(nullptr);
        VKCHECK(vkCreateWin32SurfaceKHR(instance,&surfaceInfo,nullptr,&surface));
    }
    uint32_t n=0;
    VKCHECK(vkEnumeratePhysicalDevices(instance,&n,nullptr));
    std::vector<VkPhysicalDevice> devices(n);
    VKCHECK(vkEnumeratePhysicalDevices(instance,&n,devices.data()));
    for (auto gpu:devices) {
        VkPhysicalDeviceProperties p;
        vkGetPhysicalDeviceProperties(gpu,&p);
        if (p.apiVersion<VK_API_VERSION_1_3 ||
            (physical && deviceRank(p.deviceType)<=deviceRank(props.deviceType))) continue;
        if(request.adapter>=0) {
            VkPhysicalDeviceIDProperties id{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};
            VkPhysicalDeviceProperties2 details{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
            details.pNext=&id;
            vkGetPhysicalDeviceProperties2(gpu,&details);
            const uint32_t luid[]{request.luidLow,request.luidHigh};
            if(!id.deviceLUIDValid || std::memcmp(luid,id.deviceLUID,8)!=0) continue;
        }
        VkPhysicalDeviceVulkan13Features v13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        features.pNext=&v13;
        vkGetPhysicalDeviceFeatures2(gpu,&features);
        if (!v13.dynamicRendering || (window && !supportsSwapchain(gpu,surface))) continue;
        VkFormatProperties surfaceProps{};
        vkGetPhysicalDeviceFormatProperties(gpu,colorFormat,&surfaceProps);
        constexpr auto surfaceBits=VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|
                                   VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        if((surfaceProps.optimalTilingFeatures&surfaceBits)!=surfaceBits) continue;
        VkFormatProperties depthProps{};
        vkGetPhysicalDeviceFormatProperties(gpu,depthFormat,&depthProps);
        constexpr auto depthBits=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
        if((depthProps.optimalTilingFeatures&depthBits)!=depthBits) continue;
        vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,nullptr);
        std::vector<VkQueueFamilyProperties> families(n);
        vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,families.data());
        for(uint32_t i=0;i<n;++i) {
            VkBool32 present=VK_TRUE;
            if(window && vkGetPhysicalDeviceSurfaceSupportKHR(gpu,i,surface,&present)!=VK_SUCCESS) continue;
            if (present && (families[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)) {
                physical=gpu;
                family=i;
                timestampBits=families[i].timestampValidBits;
                props=p;
                break;
            }
        }
    }
    require(physical!=VK_NULL_HANDLE,window?
        "A Vulkan 1.3 device with dynamic rendering and BGRA8 presentation support is required.":
        "A Vulkan 1.3 device with dynamic rendering is required.");
    auto counts=props.limits.framebufferColorSampleCounts & props.limits.framebufferDepthSampleCounts;
    if(!request.lite && (counts&VK_SAMPLE_COUNT_4_BIT)) samples=VK_SAMPLE_COUNT_4_BIT;
    displaySamples=samples;
    float priority=1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex=family;
    q.queueCount=1;
    q.pQueuePriorities=&priority;
    std::vector<const char*> extensions;
    if(window) extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accel{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
    VkPhysicalDeviceRayQueryFeaturesKHR query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
    VkPhysicalDeviceBufferDeviceAddressFeatures addr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
    bool supported=false;
    if(request.rt) {
        gpuLog("Vulkan RT: checking ray query, acceleration structures and buffer addresses");
        VKCHECK(vkEnumerateDeviceExtensionProperties(physical,nullptr,&n,nullptr));
        std::vector<VkExtensionProperties> available(n);
        VKCHECK(vkEnumerateDeviceExtensionProperties(physical,nullptr,&n,available.data()));
        constexpr const char* needed[]={VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
            VK_KHR_RAY_QUERY_EXTENSION_NAME,VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME};
        uint32_t nf{};
        vkGetPhysicalDeviceQueueFamilyProperties(physical,&nf,nullptr);
        std::vector<VkQueueFamilyProperties> families(nf);
        vkGetPhysicalDeviceQueueFamilyProperties(physical,&nf,families.data());
        VkFormatProperties pos{};
        vkGetPhysicalDeviceFormatProperties(physical,VK_FORMAT_R32G32B32_SFLOAT,&pos);
        auto present=[&](const char* name) {
            return std::ranges::any_of(available,[&](auto& e){return std::strcmp(e.extensionName,name)==0;});
        };
        if(std::ranges::all_of(needed,present) && (families[family].queueFlags&VK_QUEUE_COMPUTE_BIT)
           && (pos.bufferFeatures&VK_FORMAT_FEATURE_ACCELERATION_STRUCTURE_VERTEX_BUFFER_BIT_KHR)) {
            VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
            features.pNext=&accel;
            accel.pNext=&query;query.pNext=&addr;
            vkGetPhysicalDeviceFeatures2(physical,&features);
            supported=accel.accelerationStructure && query.rayQuery && addr.bufferDeviceAddress;
            if(supported) {
                extensions.insert(extensions.end(),std::begin(needed),std::end(needed));
                accel={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
                addr={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
                accel.accelerationStructure=addr.bufferDeviceAddress=VK_TRUE;
                accel.pNext=&query;query.pNext=&addr;
            }
        }
        if(!supported) gpuLog("Vulkan RT unavailable: missing driver capabilities, using Vulkan raster");
    } else gpuLog("Vulkan RT disabled by preference");
    if(supported && window && !request.lite && (counts&VK_SAMPLE_COUNT_2_BIT))
        samples=VK_SAMPLE_COUNT_2_BIT;
    VkPhysicalDeviceVulkan13Features enabled{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    enabled.dynamicRendering=VK_TRUE;
    if(supported) enabled.pNext=&accel;
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dc.pNext=&enabled;
    dc.queueCreateInfoCount=1;
    dc.pQueueCreateInfos=&q;
    dc.enabledExtensionCount=uint32_t(extensions.size());
    dc.ppEnabledExtensionNames=extensions.data();
    gpuLog(std::format("Vulkan: {} driver {}. BGRA8 linear, D32 sampled, dynamic rendering, samples {}. Creating device",props.deviceName,props.driverVersion,int(samples)));
    VKCHECK(vkCreateDevice(physical,&dc,nullptr,&device));
    vkGetDeviceQueue(device,family,0,&queue);
    if(supported) rays=std::make_unique<RayScene>(*this);
    if(rays && window && !request.lite && timestampBits && props.limits.timestampPeriod>0) {
        VkQueryPoolCreateInfo info{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        info.queryType=VK_QUERY_TYPE_TIMESTAMP;
        info.queryCount=2;
        const auto created=vkCreateQueryPool(device,&info,nullptr,&timing);
        if(created==VK_ERROR_DEVICE_LOST) check(created,"Create timing queries");
        if(created!=VK_SUCCESS) {
            timing={};
            gpuLog("Vulkan: no GPU timer, retaining native resolution");
        }
    }
    VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pc.queueFamilyIndex=family;
    VKCHECK(vkCreateCommandPool(device,&pc,nullptr,&pool));
    VkCommandBufferAllocateInfo cb{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cb.commandPool=pool;
    cb.commandBufferCount=1;
    VKCHECK(vkAllocateCommandBuffers(device,&cb,&cmd));
    VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fc.flags=VK_FENCE_CREATE_SIGNALED_BIT;
    VKCHECK(vkCreateFence(device,&fc,nullptr,&fence));
    VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VKCHECK(vkCreateSemaphore(device,&sc,nullptr,&acquired));

    allocate(uniforms,sizeof(Uniforms),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    allocate(ui,4*1024*1024,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    gpuLog("Vulkan: device ready. Creating 3072x3072 shadow and HUD atlas");
    create(shadow,shadowSize,shadowSize,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
    create(atlas,tex.width,tex.height,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
    create(finishMap,FinishMap::size,FinishMap::size,VK_FORMAT_R8G8B8A8_UNORM,
           VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_SAMPLE_COUNT_1_BIT,finishMipCount);
    require(tex.pixels.size()==size_t(tex.width)*tex.height,"Invalid HUD atlas dimensions.");
    // Upload both textures in one submission. The shared mip chain also
    // works on drivers without filtered image blits.
    const auto finish=finishLevels();
    const size_t atlasBytes=tex.pixels.size()*4;
    Buffer stage{};
    ScopeExit releaseStage([&]{release(stage);});
    allocate(stage,atlasBytes+finish.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    memcpy(stage.cpu,tex.pixels.data(),atlasBytes);
    memcpy(static_cast<char*>(stage.cpu)+atlasBytes,finish.data(),finish.size());
    begin();
    transition(cmd,atlas.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy copy{};
    copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    copy.imageExtent={tex.width,tex.height,1};
    vkCmdCopyBufferToImage(cmd,stage.handle,atlas.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    transition(cmd,atlas.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
               VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    VkBufferImageCopy levels[finishMipCount]{};
    VkDeviceSize tail=atlasBytes;
    for(uint32_t level=0;level<finishMipCount;++level) {
        const uint32_t side=FinishMap::size>>level;
        levels[level].bufferOffset=tail;
        levels[level].imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,level,0,1};
        levels[level].imageExtent={side,side,1};
        tail+=side*side*4;
    }
    require(tail==stage.size,"Invalid material mip chain.");
    transition(cmd,finishMap.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
    vkCmdCopyBufferToImage(cmd,stage.handle,finishMap.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,finishMipCount,levels);
    transition(cmd,finishMap.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
               VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    flush();
    bindResources();
    gpuLog("Vulkan: resources ready. Loading SPIR-V and creating pipelines");
    shadowPipeline=pipeline("shadow","",{});
    reflectionPipeline=pipeline("reflection","reflection",{});
    scenePipeline=pipeline("scene","scene",{sceneFormat,Blend::Opaque,true});
    spritePipeline=pipeline("sprite","sprite",{sceneFormat,Blend::Premultiplied,true});
    ambientPipeline=pipeline("post","ambient",{shadeFormat});
    bloomPipeline=pipeline("post","bloom",{});
    widenPipeline=pipeline("post","bloom",{sceneFormat,Blend::Add});
    finishPipeline=pipeline("post","finish",{colorFormat,Blend::Opaque,true});
    hudPipeline=pipeline("hud","hud",{colorFormat,Blend::Alpha,true});
    if(rays) {
        rayPipeline=pipeline("scene","scene.rt",{sceneFormat,Blend::Opaque,true});
        gpuLog("Vulkan RT: inline ray query pipeline ready");
    }
    gpuLog("Vulkan: pipelines ready");
}

void Vulkan::bindResources() {
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.addressModeU=si.addressModeV=si.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VKCHECK(vkCreateSampler(device,&si,nullptr,&point));
    si.minFilter=si.magFilter=VK_FILTER_LINEAR;
    VKCHECK(vkCreateSampler(device,&si,nullptr,&linear));
    si.addressModeU=si.addressModeV=si.addressModeW=VK_SAMPLER_ADDRESS_MODE_REPEAT;
    si.mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR;
    si.maxLod=float(finishMipCount-1);
    VKCHECK(vkCreateSampler(device,&si,nullptr,&repeat));
    // Static bindings first, followed by ground, reflection and the RT pair.
    VkDescriptorSetLayoutBinding bindings[]={
        {0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {7,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {3,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {4,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {5,VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {6,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount=rays?8:6;
    dl.pBindings=bindings;
    VKCHECK(vkCreateDescriptorSetLayout(device,&dl,nullptr,&descriptors));
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount=1;
    pl.pSetLayouts=&descriptors;
    VKCHECK(vkCreatePipelineLayout(device,&pl,nullptr,&layout));
    // Keep raster draws independent of the lifetime of the TLAS.
    const uint32_t sets=rays?2u:1u;
    VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,sets},{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,4*sets},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,rays?4u:1u},{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,sets}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.flags=VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    dp.maxSets=sets;
    dp.poolSizeCount=rays?4:3;
    dp.pPoolSizes=sizes;
    VKCHECK(vkCreateDescriptorPool(device,&dp,nullptr,&descriptorPool));
    VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    alloc.descriptorPool=descriptorPool;
    alloc.descriptorSetCount=1;
    alloc.pSetLayouts=&descriptors;
    VKCHECK(vkAllocateDescriptorSets(device,&alloc,&set));
    VkDescriptorBufferInfo buf{uniforms.handle,0,sizeof(Uniforms)};
    VkDescriptorImageInfo samplers[]={{point,shadow.view,VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL},
                                      {linear,atlas.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                      {repeat,finishMap.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkWriteDescriptorSet writes[4]{};
    for(uint32_t i=0;i<4;++i) {
        auto& wr=writes[i];
        wr.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wr.dstSet=set;
        wr.dstBinding=bindings[i].binding;
        wr.descriptorCount=1;
        wr.descriptorType=bindings[i].descriptorType;
        if(i) wr.pImageInfo=&samplers[i-1];
        else wr.pBufferInfo=&buf;
    }
    vkUpdateDescriptorSets(device,4,writes,0,nullptr);
    bindPost();
}

void Vulkan::bindPost() {
    VkDescriptorSetLayoutBinding bindings[3]{};
    for(uint32_t i=0;i<3;++i)
        bindings[i]={i,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount=3;
    dl.pBindings=bindings;
    VKCHECK(vkCreateDescriptorSetLayout(device,&dl,nullptr,&postDescriptors));
    VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(post::Params)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount=1;
    pl.pSetLayouts=&postDescriptors;
    pl.pushConstantRangeCount=1;
    pl.pPushConstantRanges=&range;
    VKCHECK(vkCreatePipelineLayout(device,&pl,nullptr,&postLayout));
    const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,3*post::Display};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets=post::Display;
    dp.poolSizeCount=1;
    dp.pPoolSizes=&size;
    VKCHECK(vkCreateDescriptorPool(device,&dp,nullptr,&postPool));
    VkDescriptorSetLayout postLayouts[post::Display];
    std::fill(std::begin(postLayouts),std::end(postLayouts),postDescriptors);
    VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    alloc.descriptorPool=postPool;
    alloc.descriptorSetCount=post::Display;
    alloc.pSetLayouts=postLayouts;
    VKCHECK(vkAllocateDescriptorSets(device,&alloc,postSets));
}
void Vulkan::bindTargets() {
    // Only the finishing pass declares the second and third binding.
    for(int i=0;i<post::Display;++i) {
        VkDescriptorImageInfo sources[]{{linear,images[i].view,{}},{linear,images[post::Bloom].view,{}},
                                        {linear,images[post::Shade].view,{}}};
        for(auto& source:sources) source.imageLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet=postSets[i];
        w.descriptorCount=3;
        w.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w.pImageInfo=sources;
        vkUpdateDescriptorSets(device,1,&w,0,nullptr);
    }
}

VkPipeline Vulkan::pipeline(const std::string& vertex,const std::string& fragment,Look look) {
    const bool light=vertex=="shadow", overlay=vertex=="hud", effect=vertex=="sprite", post=vertex=="post";
    VkPipelineShaderStageCreateInfo stages[2]{};
    ScopeExit destroyModules([&]{
        for(const auto& stage:stages) vkDestroyShaderModule(device,stage.module,nullptr);
    });
    for (int i=0;i<(light?1:2);++i) {
        const auto file=shaders/(i?fragment+".frag.spv":vertex+".vert.spv");
        std::ifstream input(file,std::ios::binary|std::ios::ate);
        require(input.good(),"Missing shader: "+file.filename().string());
        const size_t bytes=size_t(input.tellg());
        require(bytes>0 && bytes%4==0,"Invalid SPIR-V size.");
        std::vector<uint32_t> code(bytes/4);
        input.seekg(0);
        input.read(reinterpret_cast<char*>(code.data()),bytes);
        require(input.good(),"Could not read shader: "+file.filename().string());
        VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        sm.codeSize=bytes;
        sm.pCode=code.data();
        stages[i].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage=i?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].pName="main";
        VkShaderModule module{};
        VKCHECK(vkCreateShaderModule(device,&sm,nullptr,&module));
        stages[i].module=module;
    }
    VkVertexInputBindingDescription bindings[]={
        {0,uint32_t(overlay?sizeof(OverlayVertex):effect?sizeof(Particle):sizeof(Vertex)),
         effect?VK_VERTEX_INPUT_RATE_INSTANCE:VK_VERTEX_INPUT_RATE_VERTEX},
        {1,sizeof(ModelInstance),VK_VERTEX_INPUT_RATE_INSTANCE}};
    // Shadows need only position, normal (wind) and the four model columns.
    VkVertexInputAttributeDescription attributes[]={
        {0,0,VK_FORMAT_R32G32B32_SFLOAT,0},{1,0,VK_FORMAT_R16G16B16A16_SNORM,12},
        {4,1,VK_FORMAT_R32G32B32A32_SFLOAT,0},{5,1,VK_FORMAT_R32G32B32A32_SFLOAT,16},
        {6,1,VK_FORMAT_R32G32B32A32_SFLOAT,32},{7,1,VK_FORMAT_R32G32B32A32_SFLOAT,48},
        {2,0,VK_FORMAT_R32G32_SFLOAT,20},{3,0,VK_FORMAT_R8G8B8A8_UNORM,28},
        {8,1,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(ModelInstance,params)}};
    VkVertexInputAttributeDescription hudAttrs[]={
        {0,0,VK_FORMAT_R32G32_SFLOAT,0},{1,0,VK_FORMAT_R32G32_SFLOAT,8},{2,0,VK_FORMAT_R8G8B8A8_UNORM,16}};
    VkVertexInputAttributeDescription spriteAttrs[]={
        {0,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Particle,start)},
        {1,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Particle,end)},
        {2,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Particle,extra)},
        {3,0,VK_FORMAT_R8G8B8A8_UNORM,offsetof(Particle,color)},
        {4,0,VK_FORMAT_R32G32_SFLOAT,offsetof(Particle,gain)},
        {5,0,VK_FORMAT_R32_UINT,offsetof(Particle,shape)}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount=post?0:(overlay || effect)?1:2;
    vi.pVertexBindingDescriptions=bindings;
    vi.vertexAttributeDescriptionCount=post?0:overlay?3:(light || effect)?6:9;
    vi.pVertexAttributeDescriptions=overlay?hudAttrs:effect?spriteAttrs:attributes;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology=effect?VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP:VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount=vp.scissorCount=1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.lineWidth=1;
    rs.depthBiasEnable=light;
    rs.depthBiasConstantFactor=-1.25f;
    rs.depthBiasSlopeFactor=-1.8f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples=look.sampled?(look.format==colorFormat?displaySamples:samples):VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable=!overlay && !post;
    ds.depthWriteEnable=ds.depthTestEnable && !effect;
    ds.depthCompareOp=VK_COMPARE_OP_GREATER_OR_EQUAL;
    VkPipelineColorBlendAttachmentState blend{};
    // Alpha of the scene target is the world height of the opaque surface.
    blend.colorWriteMask=effect?7:15;
    blend.blendEnable=look.blend!=Blend::Opaque;
    blend.srcColorBlendFactor=look.blend==Blend::Alpha?VK_BLEND_FACTOR_SRC_ALPHA:VK_BLEND_FACTOR_ONE;
    blend.dstColorBlendFactor=look.blend==Blend::Add?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;
    blend.dstAlphaBlendFactor=blend.dstColorBlendFactor;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount=light?0:1;
    cb.pAttachments=&blend;
    VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dyn.dynamicStateCount=2;
    dyn.pDynamicStates=states;
    VkPipelineRenderingCreateInfo rc{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rc.depthAttachmentFormat=overlay || post?VK_FORMAT_UNDEFINED:depthFormat;
    rc.colorAttachmentCount=light?0:1;
    rc.pColorAttachmentFormats=&look.format;
    VkGraphicsPipelineCreateInfo pc{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pc.pNext=&rc;
    pc.stageCount=light?1:2;
    pc.pStages=stages;
    pc.pVertexInputState=&vi;
    pc.pInputAssemblyState=&ia;
    pc.pViewportState=&vp;
    pc.pRasterizationState=&rs;
    pc.pMultisampleState=&ms;
    pc.pDepthStencilState=&ds;
    pc.pColorBlendState=&cb;
    pc.pDynamicState=&dyn;
    pc.layout=post?postLayout:layout;
    VkPipeline pipe{};
    auto result=vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&pc,nullptr,&pipe);
    check(result,"Create graphics pipeline");
    return pipe;
}

void Vulkan::cleanupTargets() {
    world={};
    timed=false;
    for(auto& image:images) release(image);
    release(display);
    release(depth);
    release(msaa);
    release(reflection);
    release(reflectionDepth);
    for (auto sem:complete) vkDestroySemaphore(device,sem,nullptr);
    complete.clear();
    if(swap) vkDestroySwapchainKHR(device,swap,nullptr);
    swap={};
}
void Vulkan::resize(uint32_t w, uint32_t h) {
    VKCHECK(vkDeviceWaitIdle(device));
    cleanupTargets();
    extent={w,h};
    if(window) {
        VkSurfaceCapabilitiesKHR caps;
        require(presentationSupport(physical,surface,caps),
                "A BGRA8 presentation surface with transfer support is required.");
        if(caps.currentExtent.width!=UINT32_MAX) extent=caps.currentExtent;
        if(!extent.width || !extent.height) return;
        uint32_t n=0;
        VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        ci.surface=surface;
        ci.minImageCount=std::max(caps.minImageCount,3u);
        if(caps.maxImageCount) ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
        ci.imageFormat=colorFormat;
        ci.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        ci.imageExtent=extent;
        ci.imageArrayLayers=1;
        ci.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        ci.preTransform=caps.currentTransform;
        ci.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;
        ci.clipped=VK_TRUE;
        gpuLog("Vulkan: creating swapchain");
        VkSwapchainKHR replacement{};
        const auto created=vkCreateSwapchainKHR(device,&ci,nullptr,&replacement);
        if(created==VK_ERROR_OUT_OF_DATE_KHR) {extent={};return;}
        check(created,"Create swapchain");
        swap=replacement;
        VKCHECK(vkGetSwapchainImagesKHR(device,swap,&n,nullptr));
        backbuffers.resize(n);
        complete.resize(n);
        VKCHECK(vkGetSwapchainImagesKHR(device,swap,&n,backbuffers.data()));
        VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for(auto& sem:complete) VKCHECK(vkCreateSemaphore(device,&sc,nullptr,&sem));
    }
    gpuLog(std::format("Vulkan: creating {}x{} frame targets and half-resolution reflection",extent.width,extent.height));
    create(images[post::Display],extent.width,extent.height,colorFormat,
           VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    if(displaySamples!=VK_SAMPLE_COUNT_1_BIT)
        create(display,extent.width,extent.height,colorFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,displaySamples);

    // Reflected silhouettes are filtered and distorted by the surface shader.
    // They need a separate depth buffer but neither MSAA nor full resolution.
    reflectionExtent={(extent.width+1)/2,(extent.height+1)/2};
    create(reflection,reflectionExtent.width,reflectionExtent.height,sceneFormat,
           VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
    create(reflectionDepth,reflectionExtent.width,reflectionExtent.height,depthFormat,
           VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
    VkDescriptorImageInfo reflected{linear,reflection.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet update{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    update.dstSet=set;
    update.dstBinding=4;
    update.descriptorCount=1;
    update.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    update.pImageInfo=&reflected;
    vkUpdateDescriptorSets(device,1,&update,0,nullptr);
    if(rays) rays->bindingsDirty=true;
    adjusting=timing && rays;
    adaptive.reset(extent.width,extent.height);
    sceneTargets(adjusting?adaptive.world():post::Extent{extent.width,extent.height},shadowSize);
    gpuLog("Vulkan: swapchain and render targets ready");
}

// Called only after the previous submission fence. Keep the swapchain,
// full-size HUD and reflection fallback alive across quality changes.
void Vulkan::sceneTargets(post::Extent size,uint32_t shadowWidth) {
    Image next[post::Display]{},nextDepth{},nextMsaa{},nextShadow{};
    ScopeExit releaseOld([&]{
        for(auto& image:next) release(image);
        release(nextDepth);
        release(nextMsaa);
        release(nextShadow);
    });
    const bool changed=size.width!=world.width || size.height!=world.height;
    if(changed) {
        for(int i=0;i<post::Display;++i) {
            const auto part=post::extent(i,size);
            create(next[i],part.width,part.height,i==post::Shade?shadeFormat:sceneFormat,
                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
        }
        create(nextDepth,size.width,size.height,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,samples);
        if(samples!=VK_SAMPLE_COUNT_1_BIT)
            create(nextMsaa,size.width,size.height,sceneFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,samples);
    }
    // Allocate before swapping. A failed upshift must leave the previous
    // images and their descriptors usable, including after a memory error.
    if(shadowWidth!=shadowDim) {
        create(nextShadow,shadowWidth,shadowWidth,depthFormat,
               VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
        std::swap(nextShadow,shadow);
        shadowDim=shadowWidth;
        VkDescriptorImageInfo info{point,shadow.view,VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet update{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        update.dstSet=set;
        update.dstBinding=1;
        update.descriptorCount=1;
        update.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        update.pImageInfo=&info;
        vkUpdateDescriptorSets(device,1,&update,0,nullptr);
        if(rays) rays->bindingsDirty=true;
    }
    if(changed) {
        world=size;
        for(int i=0;i<post::Display;++i) std::swap(next[i],images[i]);
        std::swap(nextDepth,depth);
        std::swap(nextMsaa,msaa);
        bindTargets();
    }
    gpuLog(std::format("Vulkan: {} world {}x{}, shadow {}, HUD {}x{}",
        adjusting?"adaptive RT":"native",world.width,world.height,shadowDim,extent.width,extent.height));
}

void Vulkan::adjust(bool testing,int minimum) {
    if(!adjusting) return;
    if(adaptive.setMinimum(minimum)) {
        try {sceneTargets(adaptive.world(),adaptive.shadow());}
        catch(const DeviceLost&) {throw;}
        catch(const std::runtime_error& e) {
            adjusting=false;
            gpuLog(std::string("Vulkan: cannot allocate requested minimum scale: ")+e.what());
        }
        return;
    }
    if(testing) {
        adaptive.clearSamples();
        return;
    }
    if(!timed) return;
    uint64_t ticks[2]{};
    const auto result=vkGetQueryPoolResults(device,timing,0,2,sizeof(ticks),ticks,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT);
    if(result==VK_NOT_READY) return;
    check(result,"GPU timestamps");
    const uint64_t mask=UINT64_MAX>>(64-timestampBits);
    const double ms=double((ticks[1]-ticks[0])&mask)*props.limits.timestampPeriod*1.e-6;
    if(!adaptive.sample(ms)) return;
    try {sceneTargets(adaptive.world(),adaptive.shadow());}
    catch(const DeviceLost&) {throw;}
    catch(const std::runtime_error& e) {
        adjusting=false;
        gpuLog(std::string("Vulkan: retaining current world size after allocation failure: ")+e.what());
    }
}

void Vulkan::uploadGeometry(const MeshData& mesh) {
    VKCHECK(vkDeviceWaitIdle(device));
    useRays=false;
    if(rays) rays->clear();
    release(vertices);
    release(indices);
    batches.upload(mesh);
    if(mesh.vertices.empty() || mesh.indices.empty()) return;
    const auto vb=mesh.vertices.size()*sizeof(Vertex), ib=mesh.indices.size()*sizeof(uint32_t);
    const auto flags=VK_BUFFER_USAGE_TRANSFER_DST_BIT|(rays?RayScene::inputFlags:0u);
    allocate(vertices,vb,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|flags,false);
    allocate(indices,ib,VK_BUFFER_USAGE_INDEX_BUFFER_BIT|flags,false);
    Buffer stage{};
    ScopeExit releaseStage([&]{release(stage);});
    allocate(stage,vb+ib,VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    memcpy(stage.cpu,mesh.vertices.data(),vb);
    memcpy(static_cast<char*>(stage.cpu)+vb,mesh.indices.data(),ib);
    begin();
    VkBufferCopy v{0,0,vb}, i{vb,0,ib};
    vkCmdCopyBuffer(cmd,stage.handle,vertices.handle,1,&v);
    vkCmdCopyBuffer(cmd,stage.handle,indices.handle,1,&i);
    VkMemoryBarrier b{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    b.dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT|VK_ACCESS_INDEX_READ_BIT;
    VkPipelineStageFlags stages=VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
    if(rays) {
        stages|=VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        b.dstAccessMask|=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
    }
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,stages,0,1,&b,0,nullptr,0,nullptr);
    flush();
}

void Vulkan::modelPass(const Frame& frame,Pass pass) {
    const bool light=pass==Pass::Shadow, mirror=pass==Pass::Reflection;
    const VkExtent2D size=light?VkExtent2D{shadowDim,shadowDim}:mirror?reflectionExtent:VkExtent2D{world.width,world.height};
    const auto zImage=light?shadow:mirror?reflectionDepth:depth;
    const auto target=mirror?reflection:images[post::Scene];
    const bool resolve=!mirror && msaa.view;
    transition(cmd,zImage.handle,VK_IMAGE_ASPECT_DEPTH_BIT,VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,0,
        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT);
    VkRenderingAttachmentInfo z{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    z.imageView=zImage.view;
    z.imageLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    z.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
    z.storeOp=light?VK_ATTACHMENT_STORE_OP_STORE:VK_ATTACHMENT_STORE_OP_DONT_CARE;
    VkRenderingAttachmentInfo col{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    if (!light) {
        for(auto im: {target,resolve?msaa:Image{}}) if(im.handle)
            transition(cmd,im.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
        col.imageView=resolve?msaa.view:target.view;
        col.imageLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        col.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
        col.storeOp=resolve?VK_ATTACHMENT_STORE_OP_DONT_CARE:VK_ATTACHMENT_STORE_OP_STORE;
        if(resolve) {
            col.resolveMode=VK_RESOLVE_MODE_AVERAGE_BIT;
            col.resolveImageView=target.view;
            col.resolveImageLayout=col.imageLayout;
        }
    }
    VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
    info.renderArea={{0,0},size};
    info.layerCount=1;
    info.colorAttachmentCount=light?0:1;
    info.pColorAttachments=&col;
    info.pDepthAttachment=&z;
    vkCmdBeginRendering(cmd,&info);
    VkViewport vp{0,0,float(size.width),float(size.height),0,1};
    vkCmdSetViewport(cmd,0,1,&vp);
    vkCmdSetScissor(cmd,0,1,&info.renderArea);
    const auto activeSet=useRays && !light && !mirror?rays->set:set;
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&activeSet,0,nullptr);
    VkDeviceSize offset=0;
    // Even a disabled pass clears and transitions its sampled target. The
    // scene keeps the same descriptors after toggling or resizing.
    const bool render=light?frame.scene.limits.z<.5f:
        mirror?frame.scene.limits.w<.5f && !frame.ground.empty():true;
    if(render && vertices.handle && indices.handle && !frame.draws.empty()) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,light?shadowPipeline:mirror?reflectionPipeline:useRays?rayPipeline:scenePipeline);
        const VkBuffer streams[]={vertices.handle,models.handle};
        constexpr VkDeviceSize offsets[]={0,0};
        vkCmdBindVertexBuffers(cmd,0,2,streams,offsets);
        vkCmdBindIndexBuffer(cmd,indices.handle,0,VK_INDEX_TYPE_UINT32);
        // Off-screen casters can still contribute both shadows and reflections.
        const bool casters=light || mirror;
        const auto count=casters?batches.casters.size():batches.groups.size();
        for(size_t i=0;i<count;++i) {
            const auto& group=batches.groups[casters?batches.casters[i]:i];
            const auto n=casters?group.count:group.visible;
            if(n) vkCmdDrawIndexed(cmd,group.mesh.indexCount,uint32_t(n),group.mesh.firstIndex,0,uint32_t(group.first));
        }
    }
    if(pass==Pass::Scene && !frame.particles.empty()) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,spritePipeline);
        vkCmdBindVertexBuffers(cmd,0,1,&sprites.handle,&offset);
        vkCmdDraw(cmd,4,uint32_t(frame.particles.size()),0,0);
    }
    vkCmdEndRendering(cmd);
    if(!light) {
        transition(cmd,target.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
    if(light) {
        transition(cmd,shadow.handle,VK_IMAGE_ASPECT_DEPTH_BIT,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
}

// Draws a fullscreen triangle and leaves the render pass open. The interface
// follows the last one directly.
void Vulkan::filter(const post::Pass& pass) {
    const bool keep=pass.shader==post::Shader::Widen, last=pass.target==post::Display;
    const auto& target=images[pass.target];
    const bool resolved=last && display.view;
    for(const auto& image:{target,resolved?display:Image{}}) if(image.handle)
        transition(cmd,image.handle,VK_IMAGE_ASPECT_COLOR_BIT,
            keep?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            keep?VK_ACCESS_SHADER_READ_BIT:0,VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
    VkRenderingAttachmentInfo col{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    col.imageView=resolved?display.view:target.view;
    col.imageLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    col.loadOp=keep?VK_ATTACHMENT_LOAD_OP_LOAD:VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    col.storeOp=resolved?VK_ATTACHMENT_STORE_OP_DONT_CARE:VK_ATTACHMENT_STORE_OP_STORE;
    if(resolved) {
        col.resolveMode=VK_RESOLVE_MODE_AVERAGE_BIT;
        col.resolveImageView=target.view;
        col.resolveImageLayout=col.imageLayout;
    }
    const auto size=last?post::Extent{extent.width,extent.height}:post::extent(pass.target,world);
    VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
    info.renderArea={{0,0},{size.width,size.height}};
    info.layerCount=info.colorAttachmentCount=1;
    info.pColorAttachments=&col;
    vkCmdBeginRendering(cmd,&info);
    const VkViewport vp{0,0,float(size.width),float(size.height),0,1};
    vkCmdSetViewport(cmd,0,1,&vp);
    vkCmdSetScissor(cmd,0,1,&info.renderArea);
    const VkPipeline pipelines[]{ambientPipeline,bloomPipeline,widenPipeline,finishPipeline};
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelines[int(pass.shader)]);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,postLayout,0,1,&postSets[pass.source],0,nullptr);
    vkCmdPushConstants(cmd,postLayout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(pass.params),&pass.params);
    vkCmdDraw(cmd,3,1,0,0);
}

void Vulkan::postprocess(const Frame& frame) {
    const post::Extent full{extent.width,extent.height};
    auto view=frame.scene;
    view.viewport.z*=float(full.height)/world.height;
    for(const auto& pass:post::passes(view,world,full)) {
        filter(pass);
        if(pass.target==post::Display) break;
        vkCmdEndRendering(cmd);
        transition(cmd,images[pass.target].handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
    // The interface belongs to the display, after exposure and grading.
    if(!frame.overlay.empty()) {
        const VkDeviceSize offset=0;
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,hudPipeline);
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);
        vkCmdBindVertexBuffers(cmd,0,1,&ui.handle,&offset);
        vkCmdDraw(cmd,uint32_t(frame.overlay.size()),1,0,0);
    }
    vkCmdEndRendering(cmd);
}

DrawResult Vulkan::render(const Frame& frame,const fs::path& path) {
    const uint32_t w=uint32_t(frame.scene.viewport.x), h=uint32_t(frame.scene.viewport.y);
    if(!w || !h) return DrawResult::Skipped;
    if(w!=extent.width || h!=extent.height) {
        adaptive.setMinimum(frame.minimumScale);
        resize(w,h);
    }
    if(w!=extent.width || h!=extent.height) return DrawResult::Skipped;
    // Pack the next frame on the CPU while the GPU can still be reading
    // the previous upload. Leave the ray scene's draw order unchanged.
    batches.prepare(frame);
    VKCHECK(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX));
    adjust(frame.testingQuality,frame.minimumScale);
    timed=false;
    uint32_t idx=0;
    if(window) {
        VkResult got=vkAcquireNextImageKHR(device,swap,UINT64_MAX,acquired,VK_NULL_HANDLE,&idx);
        if(got==VK_ERROR_OUT_OF_DATE_KHR) { extent={}; return DrawResult::Skipped; }
        if(got!=VK_SUBOPTIMAL_KHR) check(got,"Acquire swapchain image");
    }
    // The fence above covers every previous reader of this growable storage buffer.
    const size_t markBytes=frame.ground.size()*sizeof(Vec4);
    if(!marks.handle || markBytes>marks.size) {
        release(marks);
        allocate(marks,std::max<size_t>(16384,markBytes*2),VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
        VkDescriptorBufferInfo buffer{marks.handle,0,VK_WHOLE_SIZE};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet=set;
        write.dstBinding=3;
        write.descriptorCount=1;
        write.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo=&buffer;
        vkUpdateDescriptorSets(device,1,&write,0,nullptr);
        if(rays) rays->bindingsDirty=true;
    }
    if(markBytes) memcpy(marks.cpu,frame.ground.data(),markBytes);
    const auto stream=[&](Buffer& buffer,const auto& data) {
        const size_t bytes=data.size()*sizeof(data[0]);
        if(bytes>buffer.size) {
            release(buffer);
            allocate(buffer,std::max<size_t>(16384,bytes*2),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        }
        if(bytes) memcpy(buffer.cpu,data.data(),bytes);
    };
    stream(ui,frame.overlay);
    stream(sprites,frame.particles);
    stream(models,batches.instances);
    if(rays) {
        try {
            useRays=rays->prepare(frame);
        } catch(const DeviceLost&) {
            throw;
        } catch(const std::exception& e) {
            // No AS commands have been recorded yet. Keep the same device,
            // swapchain, game and raster pipeline if allocation fails.
            gpuLog(std::string("Vulkan RT disabled, reverting to raster: ")+e.what());
            rays.reset();
            useRays=false;
            adjusting=false;
            try {sceneTargets({w,h},shadowSize);}
            catch(const DeviceLost&) {throw;}
            catch(const std::runtime_error& failure) {
                gpuLog(std::string("Vulkan: keeping smaller raster targets: ")+failure.what());
            }
        }
    }
    // HUD vertices use the display dimensions. Only world-space derivatives
    // and texel offsets depend on the adaptive render size.
    auto view=frame.scene;
    view.viewport.z*=float(h)/world.height;
    if(!useRays && (world.width!=w || world.height!=h)) {
        // Planar reflections use pixel coordinates. If the driver could
        // not restore native targets, compensate in the HUD upload only.
        view.viewport.x=float(world.width);
        view.viewport.y=float(world.height);
        const float sx=float(world.width)/w,sy=float(world.height)/h;
        auto* verticesOut=static_cast<OverlayVertex*>(ui.cpu);
        for(size_t i=0;i<frame.overlay.size();++i) {
            const auto p=frame.overlay[i].position;
            verticesOut[i].position={p.x*sx,p.y*sy};
        }
    }
    if(shadowDim!=shadowSize) {
        const float halfMap=.5f*shadowDim;
        for(int axis:{0,1}) {
            float& offset=view.light.col[3][axis];
            offset=std::round(offset*halfMap)/halfMap;
        }
        view.grid.w*=float(shadowSize)/shadowDim;
    }
    memcpy(uniforms.cpu,&view,sizeof(Uniforms));
    begin();
    timed=adjusting && useRays && !frame.testingQuality && path.empty();
    if(timed) {
        vkCmdResetQueryPool(cmd,timing,0,2);
        vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,timing,0);
    }
    if(useRays) rays->record();
    modelPass(frame,Pass::Shadow);
    if(!useRays) modelPass(frame,Pass::Reflection);
    modelPass(frame,Pass::Scene);
    postprocess(frame);
    if(timed) vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,timing,1);
    const auto& picture=images[post::Display];
    transition(cmd,picture.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
    if(window) {
        // The acquired-image semaphore waits at TRANSFER. Chain the layout transition
        // through that stage before writing into the image returned by presentation.
        transition(cmd,backbuffers[idx],VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkImageCopy copy{};
        copy.srcSubresource=copy.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        copy.extent={w,h,1};
        vkCmdCopyImage(cmd,picture.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,backbuffers[idx],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        transition(cmd,backbuffers[idx],VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            VK_ACCESS_TRANSFER_WRITE_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
    }
    if(!path.empty()) {
        if(readback.size < size_t(w)*h*4) {
            release(readback);
            allocate(readback,size_t(w)*h*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        }
        VkBufferImageCopy copy{};
        copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        copy.imageExtent={w,h,1};
        vkCmdCopyImageToBuffer(cmd,picture.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.handle,1,&copy);
        VkMemoryBarrier hostRead{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        hostRead.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        hostRead.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                             0,1,&hostRead,0,nullptr,0,nullptr);
    }
    VKCHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount=1;
    submit.pCommandBuffers=&cmd;
    auto waitStage=VkPipelineStageFlags(VK_PIPELINE_STAGE_TRANSFER_BIT);
    if(window) {
        submit.waitSemaphoreCount=submit.signalSemaphoreCount=1;
        submit.pWaitSemaphores=&acquired;
        submit.pWaitDstStageMask=&waitStage;
        submit.pSignalSemaphores=&complete[idx];
    }
    VKCHECK(vkResetFences(device,1,&fence));
    VKCHECK(vkQueueSubmit(queue,1,&submit,fence));
    if(window) {
        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount=1;
        present.pWaitSemaphores=&complete[idx];
        present.swapchainCount=1;
        present.pSwapchains=&swap;
        present.pImageIndices=&idx;
        auto r=vkQueuePresentKHR(queue,&present);
        if(r==VK_ERROR_OUT_OF_DATE_KHR) {extent={};return DrawResult::Skipped;}
        if(r==VK_SUBOPTIMAL_KHR) extent={};
        else check(r,"Present");
    }
    if(!path.empty()) {
        VKCHECK(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX));
        try {
            savePng(path,w,h,static_cast<BYTE*>(readback.cpu));
        } catch(const std::runtime_error&) {
            if(!window) throw;
            return DrawResult::CaptureFailed;
        }
    }
    return DrawResult::Presented;
}

Vulkan::~Vulkan() {
    if(device) {
        vkDeviceWaitIdle(device);
        cleanupTargets();
        rays.reset();
        for(auto* b:{&vertices,&indices,&uniforms,&ui,&sprites,&readback,&marks,&models}) release(*b);
        release(atlas); release(shadow); release(finishMap);
        for(auto p:{scenePipeline,hudPipeline,reflectionPipeline,shadowPipeline,rayPipeline,spritePipeline,
                    ambientPipeline,bloomPipeline,widenPipeline,finishPipeline}) vkDestroyPipeline(device,p,nullptr);
        for(auto s:{point,linear,repeat}) vkDestroySampler(device,s,nullptr);
        vkDestroyPipelineLayout(device,layout,nullptr);
        vkDestroyDescriptorPool(device,descriptorPool,nullptr);
        vkDestroyDescriptorSetLayout(device,descriptors,nullptr);
        vkDestroyPipelineLayout(device,postLayout,nullptr);
        vkDestroyDescriptorPool(device,postPool,nullptr);
        vkDestroyDescriptorSetLayout(device,postDescriptors,nullptr);
        vkDestroySemaphore(device,acquired,nullptr);
        vkDestroyQueryPool(device,timing,nullptr);
        vkDestroyFence(device,fence,nullptr);
        vkDestroyCommandPool(device,pool,nullptr);
        vkDestroyDevice(device,nullptr);
    }
    if(surface) vkDestroySurfaceKHR(instance,surface,nullptr);
    if(instance) vkDestroyInstance(instance,nullptr);
}
std::unique_ptr<Backend> makeVulkan(const DeviceRequest& r,const Atlas& atlas) {
    auto vk=std::make_unique<Vulkan>();
    try { vk->init(r,atlas); }
    catch(const DeviceLost&) {throw;}
    catch(const std::exception& e) {
        if(!r.rt) throw;
        gpuLog(std::string("Vulkan initialization with RT requested failed: ")+e.what()+". Retrying without RT");
        vk.reset();
        auto raster=r;
        raster.rt=false;
        return makeVulkan(raster,atlas);
    }
    return vk;
}
} // namespace tc
