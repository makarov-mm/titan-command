#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#include <vulkan/vulkan.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "backend.hpp"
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
    if (r != VK_SUCCESS) throw std::runtime_error(std::string(op)+" failed (VkResult "+std::to_string(int(r))+")");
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
struct ObjectParams { Mat4 model; Vec4 params; };
constexpr VkFormat colorFormat=VK_FORMAT_B8G8R8A8_UNORM, depthFormat=VK_FORMAT_D32_SFLOAT;

bool presentationSupport(VkPhysicalDevice gpu,VkSurfaceKHR surface,VkSurfaceCapabilitiesKHR& caps) {
    if(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu,surface,&caps)!=VK_SUCCESS ||
       !(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT) ||
       !(caps.supportedCompositeAlpha&VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) return false;
    uint32_t count=0;
    if(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,nullptr)!=VK_SUCCESS || !count) return false;
    std::vector<VkSurfaceFormatKHR> formats(count);
    if(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,formats.data())!=VK_SUCCESS) return false;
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
    b.subresourceRange={aspect,0,1,0,1};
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
    VkSampleCountFlagBits samples{VK_SAMPLE_COUNT_1_BIT};
    Image color,depth,msaa,shadow,atlas,reflection,reflectionDepth;
    VkExtent2D reflectionExtent{};
    VkSampler point{},linear{};
    VkDescriptorSetLayout descriptors{};
    VkDescriptorPool descriptorPool{};
    VkDescriptorSet set{};
    VkPipelineLayout layout{};
    VkPipeline scenePipeline{},shadowPipeline{},reflectionPipeline{},hudPipeline{};
    Buffer vertices,indices,uniforms,ui,readback,marks;

    void init(const DeviceRequest&,const Atlas&);
    ~Vulkan();
    void resize(uint32_t w, uint32_t h);
    void cleanupTargets();
    void bindResources();
    VkPipeline pipeline(const std::string& name,bool rayVariant=false);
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
                VkSampleCountFlagBits aa=VK_SAMPLE_COUNT_1_BIT) {
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType=VK_IMAGE_TYPE_2D;
        ci.format=format;
        ci.extent={w,h,1};
        ci.mipLevels=ci.arrayLayers=1;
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
        vi.subresourceRange={VkImageAspectFlags(format==depthFormat?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT),0,1,0,1};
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
    require(tex.pixels.size()==size_t(tex.width)*tex.height,"Invalid HUD atlas dimensions.");
    Buffer stage{};
    ScopeExit releaseStage([&]{release(stage);});
    allocate(stage,tex.pixels.size()*4,VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    memcpy(stage.cpu,tex.pixels.data(),size_t(stage.size));
    begin();
    transition(cmd,atlas.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy copy{};
    copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    copy.imageExtent={tex.width,tex.height,1};
    vkCmdCopyBufferToImage(cmd,stage.handle,atlas.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    transition(cmd,atlas.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
               VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    flush();
    bindResources();
    gpuLog("Vulkan: resources ready. Loading SPIR-V and creating pipelines");
    shadowPipeline=pipeline("shadow");
    reflectionPipeline=pipeline("reflection");
    scenePipeline=pipeline("scene");
    hudPipeline=pipeline("hud");
    if(rays) {
        rayPipeline=pipeline("scene",true);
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
    VkDescriptorSetLayoutBinding bindings[]={
        {0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {3,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {4,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {5,VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {6,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount=rays?7:5;
    dl.pBindings=bindings;
    VKCHECK(vkCreateDescriptorSetLayout(device,&dl,nullptr,&descriptors));
    VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(ObjectParams)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount=1;
    pl.pSetLayouts=&descriptors;
    pl.pushConstantRangeCount=1;
    pl.pPushConstantRanges=&range;
    VKCHECK(vkCreatePipelineLayout(device,&pl,nullptr,&layout));
    VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1},{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,3},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,rays?2u:1u},{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets=1;
    dp.poolSizeCount=rays?4:3;
    dp.pPoolSizes=sizes;
    VKCHECK(vkCreateDescriptorPool(device,&dp,nullptr,&descriptorPool));
    VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    alloc.descriptorPool=descriptorPool;
    alloc.descriptorSetCount=1;
    alloc.pSetLayouts=&descriptors;
    VKCHECK(vkAllocateDescriptorSets(device,&alloc,&set));
    VkDescriptorBufferInfo buf{uniforms.handle,0,sizeof(Uniforms)};
    VkDescriptorImageInfo images[]={{point,shadow.view,VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL},
                                    {linear,atlas.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkWriteDescriptorSet writes[3]{};
    for(uint32_t i=0;i<3;++i) {
        auto& wr=writes[i];
        wr.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wr.dstSet=set;
        wr.dstBinding=i;
        wr.descriptorCount=1;
        wr.descriptorType=bindings[i].descriptorType;
        if(i) wr.pImageInfo=&images[i-1];
        else wr.pBufferInfo=&buf;
    }
    vkUpdateDescriptorSets(device,3,writes,0,nullptr);
}

VkPipeline Vulkan::pipeline(const std::string& name,bool rayVariant) {
    const bool light=name=="shadow", overlay=name=="hud";
    VkPipelineShaderStageCreateInfo stages[2]{};
    ScopeExit destroyModules([&]{
        for(const auto& stage:stages) vkDestroyShaderModule(device,stage.module,nullptr);
    });
    for (int i=0;i<(light?1:2);++i) {
        const auto file=shaders/(name+(i?(rayVariant?".rt.frag.spv":".frag.spv"):".vert.spv"));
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
    VkVertexInputBindingDescription binding{0,uint32_t(overlay?sizeof(OverlayVertex):sizeof(Vertex)),VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attributes[]={
        {0,0,VK_FORMAT_R32G32B32_SFLOAT,0},{1,0,VK_FORMAT_R16G16B16A16_SNORM,12},
        {2,0,VK_FORMAT_R32G32_SFLOAT,20},{3,0,VK_FORMAT_R8G8B8A8_UNORM,28}};
    VkVertexInputAttributeDescription hudAttrs[]={
        {0,0,VK_FORMAT_R32G32_SFLOAT,0},{1,0,VK_FORMAT_R32G32_SFLOAT,8},{2,0,VK_FORMAT_R8G8B8A8_UNORM,16}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount=1;
    vi.pVertexBindingDescriptions=&binding;
    vi.vertexAttributeDescriptionCount=overlay?3:light?1:4;
    vi.pVertexAttributeDescriptions=overlay?hudAttrs:attributes;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount=vp.scissorCount=1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.lineWidth=1;
    rs.depthBiasEnable=light;
    rs.depthBiasConstantFactor=-1.25f;
    rs.depthBiasSlopeFactor=-1.8f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples=(light || name=="reflection")?VK_SAMPLE_COUNT_1_BIT:samples;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable=ds.depthWriteEnable=!overlay;
    ds.depthCompareOp=VK_COMPARE_OP_GREATER_OR_EQUAL;
    VkPipelineColorBlendAttachmentState blend{};
    blend.colorWriteMask=15;
    blend.blendEnable=overlay;
    blend.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;
    blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;
    blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount=light?0:1;
    cb.pAttachments=&blend;
    VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dyn.dynamicStateCount=2;
    dyn.pDynamicStates=states;
    VkPipelineRenderingCreateInfo rc{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rc.depthAttachmentFormat=depthFormat;
    rc.colorAttachmentCount=light?0:1;
    rc.pColorAttachmentFormats=&colorFormat;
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
    pc.layout=layout;
    VkPipeline pipe{};
    auto result=vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&pc,nullptr,&pipe);
    check(result,"Create graphics pipeline");
    return pipe;
}

void Vulkan::cleanupTargets() {
    release(color);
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
        VKCHECK(vkCreateSwapchainKHR(device,&ci,nullptr,&swap));
        VKCHECK(vkGetSwapchainImagesKHR(device,swap,&n,nullptr));
        backbuffers.resize(n);
        complete.resize(n);
        VKCHECK(vkGetSwapchainImagesKHR(device,swap,&n,backbuffers.data()));
        VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for(auto& sem:complete) VKCHECK(vkCreateSemaphore(device,&sc,nullptr,&sem));
    }
    gpuLog(std::format("Vulkan: creating {}x{} frame targets and half-resolution reflection",extent.width,extent.height));
    create(color,extent.width,extent.height,colorFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    create(depth,extent.width,extent.height,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,samples);
    if(samples!=VK_SAMPLE_COUNT_1_BIT)
        create(msaa,extent.width,extent.height,colorFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,samples);

    // Reflected silhouettes are filtered and distorted by the surface shader.
    // They need a separate depth buffer but neither MSAA nor full resolution.
    reflectionExtent={(extent.width+1)/2,(extent.height+1)/2};
    create(reflection,reflectionExtent.width,reflectionExtent.height,colorFormat,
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
    gpuLog("Vulkan: swapchain and render targets ready");
}

void Vulkan::uploadGeometry(const MeshData& mesh) {
    VKCHECK(vkDeviceWaitIdle(device));
    useRays=false;
    if(rays) rays->clear();
    release(vertices);
    release(indices);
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
    const VkExtent2D size=light?VkExtent2D{shadowSize,shadowSize}:mirror?reflectionExtent:extent;
    const auto zImage=light?shadow:mirror?reflectionDepth:depth;
    const auto target=mirror?reflection:color;
    const bool resolve=!mirror && msaa.view;
    transition(cmd,zImage.handle,VK_IMAGE_ASPECT_DEPTH_BIT,VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,0,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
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
        if(!mirror) col.clearValue.color={{.09f,.19f,.24f,1}};
        if(resolve) {
            col.resolveMode=VK_RESOLVE_MODE_AVERAGE_BIT;
            col.resolveImageView=color.view;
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
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);
    VkDeviceSize offset=0;
    if(vertices.handle && indices.handle && !frame.draws.empty()) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,light?shadowPipeline:mirror?reflectionPipeline:useRays?rayPipeline:scenePipeline);
        vkCmdBindVertexBuffers(cmd,0,1,&vertices.handle,&offset);
        vkCmdBindIndexBuffer(cmd,indices.handle,0,VK_INDEX_TYPE_UINT32);
        for(const auto& draw:frame.draws) {
            if((light || mirror) && !draw.shadow) continue;
            if(mirror && frame.ground.empty()) continue; // Workshop
            ObjectParams constants{draw.model,draw.params};
            vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(constants),&constants);
            vkCmdDrawIndexed(cmd,draw.mesh.indexCount,1,draw.mesh.firstIndex,0,0);
        }
    }
    if(pass==Pass::Scene && !frame.overlay.empty()) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,hudPipeline);
        vkCmdBindVertexBuffers(cmd,0,1,&ui.handle,&offset);
        vkCmdDraw(cmd,uint32_t(frame.overlay.size()),1,0,0);
    }
    vkCmdEndRendering(cmd);
    if(mirror) {
        transition(cmd,reflection.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
    if(light) {
        transition(cmd,shadow.handle,VK_IMAGE_ASPECT_DEPTH_BIT,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
}

DrawResult Vulkan::render(const Frame& frame,const fs::path& path) {
    const uint32_t w=uint32_t(frame.scene.viewport.x), h=uint32_t(frame.scene.viewport.y);
    if(!w || !h) return DrawResult::Skipped;
    if(w!=extent.width || h!=extent.height) resize(w,h);
    if(w!=extent.width || h!=extent.height) return DrawResult::Skipped;
    VKCHECK(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX));
    uint32_t idx=0;
    if(window) {
        VkResult got=vkAcquireNextImageKHR(device,swap,UINT64_MAX,acquired,VK_NULL_HANDLE,&idx);
        if(got==VK_ERROR_OUT_OF_DATE_KHR) { extent={}; return DrawResult::Skipped; }
        if(got!=VK_SUBOPTIMAL_KHR) check(got,"Acquire swapchain image");
    }
    auto view=frame.scene;
    if(!frame.ground.empty())
        view.reconnaissance={frame.ground.front().z,frame.ground.front().w,0,0};
    memcpy(uniforms.cpu,&view,sizeof(Uniforms));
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
    }
    if(markBytes) memcpy(marks.cpu,frame.ground.data(),markBytes);
    const auto bytes=frame.overlay.size()*sizeof(OverlayVertex);
    if(bytes>ui.size) {
        release(ui);
        allocate(ui,bytes*2,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    }
    if(bytes) memcpy(ui.cpu,frame.overlay.data(),bytes);
    if(rays) {
        try {
            useRays=rays->prepare(frame);
        } catch(const std::exception& e) {
            // No AS commands have been recorded yet. Keep the same device,
            // swapchain, game and raster pipeline if allocation fails.
            gpuLog(std::string("Vulkan RT disabled, reverting to raster: ")+e.what());
            rays.reset();
            useRays=false;
        }
    }
    begin();
    if(useRays) rays->record();
    modelPass(frame,Pass::Shadow);
    if(!useRays) modelPass(frame,Pass::Reflection);
    modelPass(frame,Pass::Scene);
    transition(cmd,color.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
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
        vkCmdCopyImage(cmd,color.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,backbuffers[idx],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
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
        vkCmdCopyImageToBuffer(cmd,color.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.handle,1,&copy);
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
        if(r==VK_ERROR_OUT_OF_DATE_KHR || r==VK_SUBOPTIMAL_KHR) extent={};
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
        release(vertices); release(indices); release(uniforms); release(ui); release(readback); release(marks);
        release(atlas); release(shadow);
        for(auto p:{scenePipeline,hudPipeline,reflectionPipeline,shadowPipeline,rayPipeline}) vkDestroyPipeline(device,p,nullptr);
        for(auto s:{point,linear}) vkDestroySampler(device,s,nullptr);
        vkDestroyPipelineLayout(device,layout,nullptr);
        vkDestroyDescriptorPool(device,descriptorPool,nullptr);
        vkDestroyDescriptorSetLayout(device,descriptors,nullptr);
        vkDestroySemaphore(device,acquired,nullptr);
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
