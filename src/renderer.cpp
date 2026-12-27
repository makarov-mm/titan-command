#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#include <vulkan/vulkan.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "renderer.hpp"
#include <fstream>
#include <functional>
#include <string>
#include <span>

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

void savePng(const fs::path& path, UINT w, UINT h, BYTE* data) {
    using Microsoft::WRL::ComPtr;
    auto ok=[](HRESULT r){ require(SUCCEEDED(r),"Could not write PNG capture."); };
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
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;
    ok(frame->SetPixelFormat(&fmt));
    ok(frame->WritePixels(h,w*4,w*h*4,data));
    ok(frame->Commit());
    ok(encoder->Commit());
}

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
constexpr uint32_t shadowSize=3072;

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

struct Renderer::Impl {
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
    Image color,depth,msaa,shadow,atlas;
    VkSampler point{},linear{};
    VkDescriptorSetLayout descriptors{};
    VkDescriptorPool descriptorPool{};
    VkDescriptorSet set{};
    VkPipelineLayout layout{};
    VkPipeline scenePipeline{},shadowPipeline{},hudPipeline{};
    Buffer vertices,indices,uniforms,ui,readback,marks;

    void init(HWND hwnd, const fs::path& folder, const Atlas& tex);
    ~Impl();
    void resize(uint32_t w, uint32_t h);
    void cleanupTargets();
    void bindResources();
    VkPipeline pipeline(const std::string& name);
    void render(const Frame& frame,const fs::path& path);
    void modelPass(const Frame& frame, bool light);
    void uploadGeometry(const MeshData& mesh);

    uint32_t memoryType(uint32_t mask,VkMemoryPropertyFlags flags) {
        VkPhysicalDeviceMemoryProperties mem{};
        vkGetPhysicalDeviceMemoryProperties(physical,&mem);
        for (uint32_t i=0;i<mem.memoryTypeCount;++i)
            if ((mask&(1u<<i)) && (mem.memoryTypes[i].propertyFlags&flags)==flags) return i;
        throw std::runtime_error("No compatible GPU memory type.");
    }
    void allocate(Buffer& b,VkDeviceSize bytes,VkBufferUsageFlags usage,bool host=true) {
        b.size=bytes;
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size=bytes;
        info.usage=usage;
        VKCHECK(vkCreateBuffer(device,&info,nullptr,&b.handle));
        VkMemoryRequirements req;
        vkGetBufferMemoryRequirements(device,b.handle,&req);
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        a.allocationSize=req.size;
        a.memoryTypeIndex=memoryType(req.memoryTypeBits,host?
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT:VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        VKCHECK(vkAllocateMemory(device,&a,nullptr,&b.memory));
        VKCHECK(vkBindBufferMemory(device,b.handle,b.memory,0));
        if (host) VKCHECK(vkMapMemory(device,b.memory,0,bytes,0,&b.cpu));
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

void Renderer::Impl::init(HWND hwnd,const fs::path& folder,const Atlas& tex) {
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
    VKCHECK(vkCreateInstance(&ic,nullptr,&instance));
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
        if (p.apiVersion<VK_API_VERSION_1_3) continue;
        VkPhysicalDeviceVulkan13Features v13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        features.pNext=&v13;
        vkGetPhysicalDeviceFeatures2(gpu,&features);
        if (!v13.dynamicRendering) continue;
        vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,nullptr);
        std::vector<VkQueueFamilyProperties> families(n);
        vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,families.data());
        for(uint32_t i=0;i<n;++i) {
            VkBool32 present=VK_TRUE;
            if(window) VKCHECK(vkGetPhysicalDeviceSurfaceSupportKHR(gpu,i,surface,&present));
            if (present && (families[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)) {
                if(!physical || p.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
                    physical=gpu;
                    family=i;
                    props=p;
                }
                break;
            }
        }
    }
    require(physical!=VK_NULL_HANDLE,"A Vulkan 1.3 device with dynamic rendering is required.");
    auto counts=props.limits.framebufferColorSampleCounts & props.limits.framebufferDepthSampleCounts;
    if(counts&VK_SAMPLE_COUNT_4_BIT) samples=VK_SAMPLE_COUNT_4_BIT;
    float priority=1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex=family;
    q.queueCount=1;
    q.pQueuePriorities=&priority;
    const char* swapExtension=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkPhysicalDeviceVulkan13Features enabled{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    enabled.dynamicRendering=VK_TRUE;
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dc.pNext=&enabled;
    dc.queueCreateInfoCount=1;
    dc.pQueueCreateInfos=&q;
    dc.enabledExtensionCount=window?1:0;
    dc.ppEnabledExtensionNames=&swapExtension;
    VKCHECK(vkCreateDevice(physical,&dc,nullptr,&device));
    vkGetDeviceQueue(device,family,0,&queue);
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
    create(shadow,shadowSize,shadowSize,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
    create(atlas,tex.width,tex.height,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
    Buffer stage{};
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
    release(stage);
    bindResources();
    shadowPipeline=pipeline("shadow");
    scenePipeline=pipeline("scene");
    hudPipeline=pipeline("hud");
}

void Renderer::Impl::bindResources() {
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.addressModeU=si.addressModeV=si.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VKCHECK(vkCreateSampler(device,&si,nullptr,&point));
    si.minFilter=si.magFilter=VK_FILTER_LINEAR;
    VKCHECK(vkCreateSampler(device,&si,nullptr,&linear));
    VkDescriptorSetLayoutBinding bindings[]={
        {0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {3,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount=4;
    dl.pBindings=bindings;
    VKCHECK(vkCreateDescriptorSetLayout(device,&dl,nullptr,&descriptors));
    VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(ObjectParams)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount=1;
    pl.pSetLayouts=&descriptors;
    pl.pushConstantRangeCount=1;
    pl.pPushConstantRanges=&range;
    VKCHECK(vkCreatePipelineLayout(device,&pl,nullptr,&layout));
    VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1},{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,2},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets=1;
    dp.poolSizeCount=3;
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

VkPipeline Renderer::Impl::pipeline(const std::string& name) {
    const bool light=name=="shadow", overlay=name=="hud";
    VkPipelineShaderStageCreateInfo stages[2]{};
    for (int i=0;i<(light?1:2);++i) {
        const auto file=shaders/(name+(i?".frag.spv":".vert.spv"));
        std::ifstream input(file,std::ios::binary|std::ios::ate);
        require(input.good(),"Missing shader: "+file.filename().string());
        const size_t bytes=size_t(input.tellg());
        require(bytes>0 && bytes%4==0,"Invalid SPIR-V size.");
        std::vector<uint32_t> code(bytes/4);
        input.seekg(0);
        input.read(reinterpret_cast<char*>(code.data()),bytes);
        VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        sm.codeSize=bytes;
        sm.pCode=code.data();
        stages[i].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage=i?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].pName="main";
        VKCHECK(vkCreateShaderModule(device,&sm,nullptr,&stages[i].module));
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
    ms.rasterizationSamples=light?VK_SAMPLE_COUNT_1_BIT:samples;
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
    for(auto& stage:stages) vkDestroyShaderModule(device,stage.module,nullptr);
    check(result,"Create graphics pipeline");
    return pipe;
}

void Renderer::Impl::cleanupTargets() {
    release(color);
    release(depth);
    release(msaa);
    for (auto sem:complete) vkDestroySemaphore(device,sem,nullptr);
    complete.clear();
    if(swap) vkDestroySwapchainKHR(device,swap,nullptr);
    swap={};
}
void Renderer::Impl::resize(uint32_t w, uint32_t h) {
    VKCHECK(vkDeviceWaitIdle(device));
    cleanupTargets();
    extent={w,h};
    if(window) {
        VkSurfaceCapabilitiesKHR caps;
        VKCHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps));
        if(caps.currentExtent.width!=UINT32_MAX) extent=caps.currentExtent;
        if(!extent.width || !extent.height) return;
        uint32_t n=0;
        VKCHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,nullptr));
        std::vector<VkSurfaceFormatKHR> formats(n);
        VKCHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,formats.data()));
        auto it=std::find_if(formats.begin(),formats.end(),[](auto f){
            return f.format==colorFormat && f.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        });
        require(it!=formats.end() && (caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT),
                "A BGRA8 presentation surface with transfer support is required.");
        VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        ci.surface=surface;
        ci.minImageCount=std::max(caps.minImageCount,3u);
        if(caps.maxImageCount) ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
        ci.imageFormat=colorFormat;
        ci.imageColorSpace=it->colorSpace;
        ci.imageExtent=extent;
        ci.imageArrayLayers=1;
        ci.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        ci.preTransform=caps.currentTransform;
        ci.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;
        ci.clipped=VK_TRUE;
        VKCHECK(vkCreateSwapchainKHR(device,&ci,nullptr,&swap));
        VKCHECK(vkGetSwapchainImagesKHR(device,swap,&n,nullptr));
        backbuffers.resize(n);
        complete.resize(n);
        VKCHECK(vkGetSwapchainImagesKHR(device,swap,&n,backbuffers.data()));
        VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for(auto& sem:complete) VKCHECK(vkCreateSemaphore(device,&sc,nullptr,&sem));
    }
    create(color,extent.width,extent.height,colorFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    create(depth,extent.width,extent.height,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,samples);
    if(samples!=VK_SAMPLE_COUNT_1_BIT)
        create(msaa,extent.width,extent.height,colorFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,samples);
}

void Renderer::Impl::uploadGeometry(const MeshData& mesh) {
    VKCHECK(vkDeviceWaitIdle(device));
    release(vertices);
    release(indices);
    const auto vb=mesh.vertices.size()*sizeof(Vertex), ib=mesh.indices.size()*sizeof(uint32_t);
    allocate(vertices,vb,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,false);
    allocate(indices,ib,VK_BUFFER_USAGE_INDEX_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,false);
    Buffer stage{};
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
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,1,&b,0,nullptr,0,nullptr);
    flush();
    release(stage);
}

void Renderer::Impl::modelPass(const Frame& frame,bool light) {
    const VkExtent2D size=light?VkExtent2D{shadowSize,shadowSize}:extent;
    const auto zImage=light?shadow:depth;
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
        for(auto im: {color,msaa}) if(im.handle)
            transition(cmd,im.handle,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
        col.imageView=msaa.view?msaa.view:color.view;
        col.imageLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        col.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
        col.storeOp=msaa.view?VK_ATTACHMENT_STORE_OP_DONT_CARE:VK_ATTACHMENT_STORE_OP_STORE;
        col.clearValue.color={{.09f,.19f,.24f,1}};
        if(msaa.view) {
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
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,light?shadowPipeline:scenePipeline);
    VkDeviceSize offset=0;
    vkCmdBindVertexBuffers(cmd,0,1,&vertices.handle,&offset);
    vkCmdBindIndexBuffer(cmd,indices.handle,0,VK_INDEX_TYPE_UINT32);
    for(auto& draw:frame.draws) {
        if(light && !draw.shadow) continue;
        ObjectParams constants{draw.model,draw.params};
        vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(constants),&constants);
        vkCmdDrawIndexed(cmd,draw.mesh.indexCount,1,draw.mesh.firstIndex,0,0);
    }
    if(!light && !frame.overlay.empty()) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,hudPipeline);
        vkCmdBindVertexBuffers(cmd,0,1,&ui.handle,&offset);
        vkCmdDraw(cmd,uint32_t(frame.overlay.size()),1,0,0);
    }
    vkCmdEndRendering(cmd);
    if(light) {
        transition(cmd,shadow.handle,VK_IMAGE_ASPECT_DEPTH_BIT,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
}

void Renderer::Impl::render(const Frame& frame,const fs::path& path) {
    const uint32_t w=uint32_t(frame.scene.viewport.x), h=uint32_t(frame.scene.viewport.y);
    if(!w || !h) return;
    if(w!=extent.width || h!=extent.height) resize(w,h);
    if(w!=extent.width || h!=extent.height) return;
    VKCHECK(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX));
    uint32_t idx=0;
    if(window) {
        VkResult got=vkAcquireNextImageKHR(device,swap,UINT64_MAX,acquired,VK_NULL_HANDLE,&idx);
        if(got==VK_ERROR_OUT_OF_DATE_KHR) { extent={}; return; }
        if(got!=VK_SUBOPTIMAL_KHR) check(got,"Acquire swapchain image");
    }
    VKCHECK(vkResetFences(device,1,&fence));
    memcpy(uniforms.cpu,&frame.scene,sizeof(Uniforms));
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
    begin();
    modelPass(frame,true);
    modelPass(frame,false);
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
        savePng(path,w,h,static_cast<BYTE*>(readback.cpu));
    }
}

Renderer::Impl::~Impl() {
    if(device) {
        vkDeviceWaitIdle(device);
        cleanupTargets();
        release(vertices); release(indices); release(uniforms); release(ui); release(readback); release(marks);
        release(atlas); release(shadow);
        for(auto p:{scenePipeline,hudPipeline,shadowPipeline}) vkDestroyPipeline(device,p,nullptr);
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
Renderer::Renderer(HWND window,const fs::path& folder,const Atlas& atlas):vk(std::make_unique<Impl>()) {
    vk->init(window,folder,atlas);
}
Renderer::~Renderer()=default;
void Renderer::upload(const MeshData& mesh) { vk->uploadGeometry(mesh); }
void Renderer::draw(const Frame& f,const fs::path& path) { vk->render(f,path); }
std::string Renderer::gpuName() const { return vk->props.deviceName; }
} // namespace tc
