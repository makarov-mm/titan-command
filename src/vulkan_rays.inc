// Included inside namespace tc after Vulkan. One frame is in flight. Its
// fence protects instance uploads, scratch storage and descriptor rewrites.
struct RayScene {
    Vulkan& vk;
    VkDevice device;
    PFN_vkCreateAccelerationStructureKHR createAS{};
    PFN_vkDestroyAccelerationStructureKHR destroyAS{};
    PFN_vkGetAccelerationStructureDeviceAddressKHR asAddress{};
    PFN_vkGetAccelerationStructureBuildSizesKHR buildSizes{};
    PFN_vkCmdBuildAccelerationStructuresKHR buildAS{};
    VkPhysicalDeviceAccelerationStructurePropertiesKHR limits{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};

    struct Bottom {
        VkAccelerationStructureKHR handle{};
        VkDeviceAddress address{};
    };
    struct Page { Buffer memory{}; VkDeviceSize tail{}; };
    struct Job {
        VkAccelerationStructureGeometryKHR geometry{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
        VkAccelerationStructureBuildRangeInfoKHR range{};
        VkAccelerationStructureKHR handle{};
        VkDeviceSize scratchOffset{};
    };
    std::unordered_map<uint64_t,Bottom> parts;
    std::vector<Page> pages;
    std::vector<Job> batch;
    Buffer instances,records,topStore,scratch;
    VkAccelerationStructureKHR top{};
    VkDescriptorSet set{};
    bool bindingsDirty=true;
    uint32_t capacity{}, count{};
    VkDeviceSize topScratch{},scratchBytes{};
    VkDeviceAddress positions{},indices{};
    static constexpr VkBufferUsageFlags addressFlag=VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    static constexpr VkBufferUsageFlags inputFlags=VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR|addressFlag;
    static constexpr VkBufferUsageFlags storageFlags=VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR|addressFlag;
    static constexpr auto bottomKind=VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    static constexpr auto topKind=VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;

    explicit RayScene(Vulkan& v):vk(v),device(v.device) {
        auto load=[&](auto& fn,const char* name) {
            fn=reinterpret_cast<std::remove_reference_t<decltype(fn)>>(vkGetDeviceProcAddr(device,name));
            require(fn!=nullptr,std::string("Missing RT function ")+name);
        };
        load(createAS,"vkCreateAccelerationStructureKHR");
        load(destroyAS,"vkDestroyAccelerationStructureKHR");
        load(asAddress,"vkGetAccelerationStructureDeviceAddressKHR");
        load(buildSizes,"vkGetAccelerationStructureBuildSizesKHR");
        load(buildAS,"vkCmdBuildAccelerationStructuresKHR");
        VkPhysicalDeviceProperties2 p{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        p.pNext=&limits;
        vkGetPhysicalDeviceProperties2(v.physical,&p);
        require(limits.maxPerStageDescriptorAccelerationStructures>=1 && limits.maxGeometryCount>=1 &&
                limits.minAccelerationStructureScratchOffsetAlignment>0,"RT descriptor or scratch limits");
    }
    void releaseSet() {
        if(set) vkFreeDescriptorSets(device,vk.descriptorPool,1,&set);
        set={};
        bindingsDirty=true;
    }
    void clear() {
        releaseSet();
        for(auto& it:parts) if(it.second.handle) destroyAS(device,it.second.handle,nullptr);
        for(auto& page:pages) vk.release(page.memory);
        parts.clear();pages.clear();batch.clear();
        if(top) destroyAS(device,top,nullptr);
        top={};capacity=0;
        for(auto b:{&instances,&records,&topStore,&scratch}) vk.release(*b);
    }
    ~RayScene(){clear();}

    VkDeviceAddress address(const Buffer& b) const {
        VkBufferDeviceAddressInfo i{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};
        i.buffer=b.handle;
        return vkGetBufferDeviceAddress(device,&i);
    }
    static VkDeviceSize aligned(VkDeviceSize n,VkDeviceSize a) {
        return (n+a-1)&~(a-1);
    }
    VkAccelerationStructureKHR make(const Buffer& b,VkDeviceSize offset,VkDeviceSize bytes,VkAccelerationStructureTypeKHR kind) {
        VkAccelerationStructureCreateInfoKHR ci{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
        ci.buffer=b.handle;ci.size=bytes;ci.offset=offset;ci.type=kind;
        VkAccelerationStructureKHR result{};
        VKCHECK(createAS(device,&ci,nullptr,&result));
        return result;
    }
    static VkAccelerationStructureBuildGeometryInfoKHR description(const VkAccelerationStructureGeometryKHR& g) {
        VkAccelerationStructureBuildGeometryInfoKHR info{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
        const bool t=g.geometryType==VK_GEOMETRY_TYPE_INSTANCES_KHR;
        info.type=t?topKind:bottomKind;
        info.mode=VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
        info.flags=t?VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR:
                     VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
        info.geometryCount=1;
        info.pGeometries=&g;
        return info;
    }
    VkAccelerationStructureBuildSizesInfoKHR sizes(const VkAccelerationStructureGeometryKHR& g,uint32_t n) {
        VkAccelerationStructureBuildSizesInfoKHR size{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        const auto info=description(g);
        buildSizes(device,VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,&info,&n,&size);
        return size;
    }
    VkAccelerationStructureGeometryKHR hierarchy() const {
        VkAccelerationStructureGeometryKHR g{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
        g.geometryType=VK_GEOMETRY_TYPE_INSTANCES_KHR;
        auto& inst=g.geometry.instances;
        inst={VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR};
        inst.data.deviceAddress=address(instances);
        return g;
    }
    void reserve(uint32_t n) {
        if(n<=capacity) return;
        require(n<=limits.maxInstanceCount,"Too many ray instances");
        releaseSet();
        if(top) destroyAS(device,top,nullptr);
        top={};
        vk.release(topStore);vk.release(instances);vk.release(records);
        capacity=uint32_t(std::min<uint64_t>(limits.maxInstanceCount,std::bit_ceil(std::max(256u,n))));
        vk.allocate(instances,sizeof(VkAccelerationStructureInstanceKHR)*capacity,inputFlags);
        vk.allocate(records,16+sizeof(Vec4)*capacity,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
        const auto size=sizes(hierarchy(),capacity);
        topScratch=size.buildScratchSize;
        vk.allocate(topStore,size.accelerationStructureSize,storageFlags,false);
        top=make(topStore,0,topStore.size,topKind);

        VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        alloc.descriptorPool=vk.descriptorPool;
        alloc.descriptorSetCount=1;
        alloc.pSetLayouts=&vk.descriptors;
        VkDescriptorSet fresh{};
        VKCHECK(vkAllocateDescriptorSets(device,&alloc,&fresh));
        set=fresh;
        VkWriteDescriptorSetAccelerationStructureKHR as{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR};
        as.accelerationStructureCount=1;
        as.pAccelerationStructures=&top;
        VkDescriptorBufferInfo meta{records.handle,0,VK_WHOLE_SIZE};
        VkWriteDescriptorSet writes[2]{};
        for(unsigned j=0;j<2;++j) {
            writes[j].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[j].dstSet=set;
            writes[j].dstBinding=5+j;
            writes[j].descriptorCount=1;
            writes[j].descriptorType=j?VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
        }
        writes[0].pNext=&as;
        writes[1].pBufferInfo=&meta;
        vkUpdateDescriptorSets(device,2,writes,0,nullptr);
        gpuLog(std::format("Vulkan RT: TLAS capacity {} animated parts",capacity));
    }
    VkDeviceAddress bottom(const MeshRange& mesh) {
        const uint64_t key=uint64_t(mesh.firstIndex)<<32|mesh.indexCount;
        const auto [it,inserted]=parts.try_emplace(key);
        auto& part=it->second;
        if(!inserted) return part.address;
        require(mesh.indexCount/3<=limits.maxPrimitiveCount && mesh.firstIndex%3==0 &&
                mesh.firstIndex/3<0x1000000 && (uint64_t(mesh.firstIndex)+mesh.indexCount)*4<=vk.indices.size,"RT triangle range");
        auto& job=batch.emplace_back();
        auto& g=job.geometry;
        g.geometryType=VK_GEOMETRY_TYPE_TRIANGLES_KHR;
        g.flags=VK_GEOMETRY_OPAQUE_BIT_KHR;
        auto& tri=g.geometry.triangles;
        tri={VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR};
        tri.vertexFormat=VK_FORMAT_R32G32B32_SFLOAT;
        tri.vertexData.deviceAddress=positions;
        tri.vertexStride=sizeof(Vertex);
        tri.maxVertex=uint32_t(vk.vertices.size/sizeof(Vertex))-1;
        tri.indexType=VK_INDEX_TYPE_UINT32;
        tri.indexData.deviceAddress=indices+4ull*mesh.firstIndex;
        job.range.primitiveCount=mesh.indexCount/3;
        const auto size=sizes(g,job.range.primitiveCount);
        const auto bytes=aligned(size.accelerationStructureSize,256);
        // Share large blocks across small articulated pieces. There can be
        // thousands of distinct ranges across the lifetime of a skirmish.
        if(pages.empty() || pages.back().tail+bytes>pages.back().memory.size) {
            auto& page=pages.emplace_back();
            vk.allocate(page.memory,std::max<VkDeviceSize>(bytes,8ull<<20),storageFlags,false);
        }
        auto& page=pages.back();
        part.handle=job.handle=make(page.memory,page.tail,bytes,bottomKind);
        page.tail+=bytes;
        VkAccelerationStructureDeviceAddressInfoKHR query{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR};
        query.accelerationStructure=part.handle;
        part.address=asAddress(device,&query);
        job.scratchOffset=scratchBytes;
        scratchBytes+=aligned(size.buildScratchSize,limits.minAccelerationStructureScratchOffsetAlignment);
        return part.address;
    }
    bool prepare(const Frame& f) {
        batch.clear(); count=0;scratchBytes=0;
        if(!vk.vertices.handle || !vk.indices.handle || f.draws.empty()) return false;
        positions=address(vk.vertices);
        indices=address(vk.indices);
        reserve(uint32_t(f.draws.size()));
        const VkDeviceAddress addresses[]{positions,indices};
        std::memcpy(records.cpu,addresses,sizeof(addresses));
        auto* materials=static_cast<Vec4*>(records.cpu)+1;
        auto* visible=static_cast<VkAccelerationStructureInstanceKHR*>(instances.cpu);
        for(auto& d:f.draws) {
            if(!d.shadow || d.mesh.indexCount<3 || d.params.x==4.f) continue;
            const auto& c=d.model.col;
            if(std::abs(dot(c[0].xyz(),cross(c[1].xyz(),c[2].xyz())))<1.e-10f) continue;
            auto& inst=visible[count];
            inst={};
            for(int r=0;r<3;r++) for(int j=0;j<4;j++) inst.transform.matrix[r][j]=c[j][r];
            inst.instanceCustomIndex=d.mesh.firstIndex/3;
            inst.mask=0xff;
            inst.flags=VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
            inst.accelerationStructureReference=bottom(d.mesh);
            materials[count++]=d.params;
        }
        if(!count) return false;
        // The frame fence has retired the previous uses of both sets.
        if(bindingsDirty) {
            // The acceleration structure and material records at 5 and 6
            // belong to this set. Copy only bindings shared with raster.
            constexpr uint32_t shared[]{0,1,2,3,4,7};
            VkCopyDescriptorSet copies[std::size(shared)]{};
            for(uint32_t i=0;i<std::size(shared);++i) {
                auto& copy=copies[i];
                copy.sType=VK_STRUCTURE_TYPE_COPY_DESCRIPTOR_SET;
                copy.srcSet=vk.set;
                copy.dstSet=set;
                copy.srcBinding=copy.dstBinding=shared[i];
                copy.descriptorCount=1;
            }
            vkUpdateDescriptorSets(device,0,nullptr,uint32_t(std::size(copies)),copies);
            bindingsDirty=false;
        }
        const auto bytes=std::max(topScratch,scratchBytes)+limits.minAccelerationStructureScratchOffsetAlignment;
        if(scratch.size<bytes) {
            vk.release(scratch);
            vk.allocate(scratch,aligned(bytes,1048576),VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|addressFlag,false);
        }
        if(!batch.empty() && parts.size()==batch.size())
            gpuLog(std::format("Vulkan RT: {} BLAS, {} instances, {} MiB scratch",batch.size(),count,scratch.size>>20));
        return true;
    }
    void record() {
        auto scratchBase=aligned(address(scratch),limits.minAccelerationStructureScratchOffsetAlignment);
        auto submit=[&](const Job& job) {
            auto info=description(job.geometry);
            info.dstAccelerationStructure=job.handle;
            info.scratchData.deviceAddress=scratchBase+job.scratchOffset;
            const auto* range=&job.range;
            buildAS(vk.cmd,1,&info,&range);
        };
        constexpr auto stage=VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
        VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        barrier.srcAccessMask=VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR|VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
        barrier.dstAccessMask=VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR|VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
        for(const auto& job:batch) submit(job);
        if(!batch.empty()) vkCmdPipelineBarrier(vk.cmd,stage,stage,0,1,&barrier,0,nullptr,0,nullptr);
        Job job;
        job.geometry=hierarchy();
        job.range.primitiveCount=count;
        job.handle=top;
        submit(job);
        barrier.dstAccessMask=VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
        vkCmdPipelineBarrier(vk.cmd,stage,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,1,&barrier,0,nullptr,0,nullptr);
    }
};
