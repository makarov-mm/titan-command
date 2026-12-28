// DXR 1.1 support for Dx12. This file is included inside the backend's
// private namespace, after the common upload helpers.
bool Dx12::supportsQueries() {
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 caps{};
    D3D12_FEATURE_DATA_SHADER_MODEL shaders{D3D_SHADER_MODEL_6_5};
    if(FAILED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5,&caps,sizeof(caps))) ||
       caps.RaytracingTier<D3D12_RAYTRACING_TIER_1_1 ||
       FAILED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&shaders,sizeof(shaders))) ||
       shaders.HighestShaderModel<D3D_SHADER_MODEL_6_5 || FAILED(device.As(&rtDevice)) ||
       FAILED(list.As(&rtList))) {
        log12("DXR unavailable (requires Tier 1.1 and SM 6.5), using raster lighting");
        return false;
    }
    log12("DXR Tier 1.1 inline ray queries supported on {}",name);
    return true;
}

Resource Dx12::accelerationMemory(UINT64 size,bool scratch) {
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_BUFFER,0,size,1,1,1,DXGI_FORMAT_UNKNOWN,
        {1,0},D3D12_TEXTURE_LAYOUT_ROW_MAJOR,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS};
    // Scratch buffers promote to UAV on first use and decay to COMMON
    // between command lists. Acceleration structures keep a fixed state.
    return allocate(desc,scratch?D3D12_RESOURCE_STATE_COMMON:
        D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,D3D12_HEAP_TYPE_DEFAULT);
}

bool Dx12::buildScene(const Frame& frame,UINT flight) {
    if(!geometry || frame.draws.empty()) return false;
    using Inputs=D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS;
    using Geometry=D3D12_RAYTRACING_GEOMETRY_DESC;
    using Address=D3D12_GPU_VIRTUAL_ADDRESS;
    constexpr auto bottom=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    constexpr auto top=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
    constexpr auto trace=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
    constexpr auto build=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD;
    constexpr UINT64 alignment=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT;
    auto align=[](UINT64 value) {return (value+alignment-1)&~(alignment-1);};
    auto sizes=[&](const Inputs& in) {
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info{};
        rtDevice->GetRaytracingAccelerationStructurePrebuildInfo(&in,&info);
        if(!info.ResultDataMaxSizeInBytes) throw std::runtime_error("invalid DXR prebuild size");
        return info;
    };
    struct Surface { UINT first; float kind,owner,flags; };
    static_assert(sizeof(Surface)==16 && offsetof(Vertex,color)==28);
    struct Pending { Geometry geo; Address destination; };
    std::vector<Pending> pending;
    std::vector<Surface> materials;
    std::vector<D3D12_RAYTRACING_INSTANCE_DESC> instances;
    instances.reserve(frame.draws.size());
    materials.reserve(frame.draws.size());
    UINT64 needed=0;
    // The indexed mesh never changes until the next map. Cache one BLAS
    // per range, including reusable limbs, wheels and building fragments.
    // Allocate them in 8 MiB slabs to avoid 64 KiB padding per small part.
    for(const auto& draw:frame.draws) {
        auto [first,count]=draw.mesh;
        if(!draw.shadow || count<3 || draw.params.x==4.f) continue;
        if(first%3 || count%3 || (UINT64(first)+count)*sizeof(UINT)>indices.SizeInBytes)
            throw std::runtime_error("Invalid DXR mesh range");
        const auto& c=draw.model.col;
        if(std::abs(dot(cross(c[0].xyz(),c[1].xyz()),c[2].xyz()))<1.e-12f) continue;
        const UINT64 key=(UINT64(first)<<32)|count;
        auto [cached,fresh]=rays.meshes.try_emplace(key);
        if(fresh) {
            Geometry geo{};
            geo.Type=D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
            geo.Flags=D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
            auto& tri=geo.Triangles;
            tri.IndexFormat=DXGI_FORMAT_R32_UINT;
            tri.VertexFormat=DXGI_FORMAT_R32G32B32_FLOAT;
            tri.IndexCount=count;
            tri.VertexCount=vertices.SizeInBytes/vertices.StrideInBytes;
            tri.IndexBuffer=indices.BufferLocation+UINT64(first)*sizeof(UINT);
            tri.VertexBuffer={vertices.BufferLocation,vertices.StrideInBytes};
            Inputs in{bottom,trace,1,D3D12_ELEMENTS_LAYOUT_ARRAY};
            in.pGeometryDescs=&geo;
            const auto info=sizes(in);
            const auto size=align(info.ResultDataMaxSizeInBytes);
            if(rays.free<size) {
                const auto block=std::max<UINT64>(8ull<<20,size);
                if(rays.bytes+block>(384ull<<20)) throw std::runtime_error("DXR mesh cache reached 384 MiB");
                rays.pages.push_back(accelerationMemory(block,false));
                rays.bytes+=block;
                rays.next=rays.pages.back()->GetGPUVirtualAddress();
                rays.free=block;
            }
            cached->second=rays.next;
            rays.next+=size;
            rays.free-=size;
            needed=std::max(needed,info.ScratchDataSizeInBytes);
            pending.push_back({geo,cached->second});
        }
        // DXR consumes a row-major 3x4 transform. The scene uses column
        // vectors, including nonuniform and mirrored transforms.
        D3D12_RAYTRACING_INSTANCE_DESC instance{};
        for(int row=0;row<3;row++) for(int col=0;col<4;col++)
            instance.Transform[row][col]=c[col][row];
        instance.InstanceMask=255;
        instance.AccelerationStructure=cached->second;
        instances.push_back(instance);
        materials.push_back({first,draw.params.x,draw.params.z,draw.params.w});
    }
    if(instances.empty()) return false;
    auto& slot=rays.frame[flight];
    // Finish every allocation before emitting GPU commands. If allocation
    // fails the caller can fall back without submitting a partial build.
    auto uploadData=[&](Resource& dst,const auto& values) {
        const size_t bytes=values.size()*sizeof(values.front());
        if(!dst || dst->GetDesc().Width<bytes)
            dst=buffer(std::max<size_t>(65536,bytes+bytes/2),D3D12_HEAP_TYPE_UPLOAD);
        write(dst,values.data(),bytes);
    };
    uploadData(slot.instances,instances);
    uploadData(slot.materials,materials);
    Inputs world{top,build,UINT(instances.size()),D3D12_ELEMENTS_LAYOUT_ARRAY};
    world.InstanceDescs=slot.instances->GetGPUVirtualAddress();
    const auto info=sizes(world);
    needed=std::max(needed,info.ScratchDataSizeInBytes);
    auto grow=[&](Resource& dst,UINT64 bytes,bool scratch) {
        if(!dst || dst->GetDesc().Width<bytes)
            dst=accelerationMemory(std::max<UINT64>(1ull<<20,align(bytes+bytes/2)),scratch);
    };
    grow(slot.tlas,info.ResultDataMaxSizeInBytes,false);
    grow(slot.scratch,needed,true);
    if(!presented || pending.size()>64)
        log12("DXR scene: {} instances, {} cached BLAS ({} new), {:.1f} MiB in mesh cache",
              instances.size(),rays.meshes.size(),pending.size(),rays.bytes/1048576.);
    // The slot fence has retired every earlier reader of this TLAS.
    // Synchronize scratch reuse and BLAS writes before building the TLAS.
    D3D12_RESOURCE_BARRIER sync{};
    sync.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC desc{};
    desc.ScratchAccelerationStructureData=slot.scratch->GetGPUVirtualAddress();
    for(const auto& item:pending) {
        desc.Inputs={bottom,trace,1,D3D12_ELEMENTS_LAYOUT_ARRAY};
        desc.Inputs.pGeometryDescs=&item.geo;
        desc.DestAccelerationStructureData=item.destination;
        rtList->BuildRaytracingAccelerationStructure(&desc,0,nullptr);
        list->ResourceBarrier(1,&sync);
    }
    desc.Inputs=world;
    desc.DestAccelerationStructureData=slot.tlas->GetGPUVirtualAddress();
    rtList->BuildRaytracingAccelerationStructure(&desc,0,nullptr);
    sync.UAV.pResource=slot.tlas.Get();
    list->ResourceBarrier(1,&sync);
    list->SetGraphicsRootShaderResourceView(6,desc.DestAccelerationStructureData);
    list->SetGraphicsRootShaderResourceView(7,indices.BufferLocation);
    list->SetGraphicsRootShaderResourceView(8,vertices.BufferLocation);
    list->SetGraphicsRootShaderResourceView(9,slot.materials->GetGPUVirtualAddress());
    return true;
}
