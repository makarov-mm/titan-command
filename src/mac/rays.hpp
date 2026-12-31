#pragma once
#import <Metal/Metal.h>
#include "backend.hpp"
#include <bit>
#include <cstring>
#include <format>
#include <unordered_map>

namespace tc {
// Mesh ranges are immutable until the next arena upload. Each frame only
// needs new transforms, paint parameters and a top-level hierarchy.
inline constexpr unsigned metalFrames=2;
class MetalRays {
    using Accel=id<MTLAccelerationStructure>;
    using Instance=MTLAccelerationStructureUserIDInstanceDescriptor;
    using Buffer=id<MTLBuffer>;
    struct Part {
        Accel geometry;
        Aabb bounds;
        unsigned frame{},slot{};
    };
    struct Build {
        Accel geometry;
        MTLPrimitiveAccelerationStructureDescriptor* desc;
        NSUInteger offset;
    };
    id<MTLDevice> device;
    std::unordered_map<uint64_t,Part> parts;
    NSMutableArray<Accel>* visible=[NSMutableArray array];
    // The frame fence protects all resources overwritten by the next build.
    // Immutable mesh hierarchies remain shared between in-flight frames.
    struct Dynamic {
        Buffer instances,materials,mask,scratch;
        Accel top;
    } dynamic[metalFrames];
    NSUInteger capacity{};
    unsigned frame{};
    // Empty light-space cells cannot have a sun blocker. The wider mask
    // also includes every caster within the longest sky ray (5.7 metres).
    static constexpr int side=128;
    unsigned slot{};
    void mark(const Aabb& box,const Mat4& basis,float radius) {
        const auto center=transformPoint(basis,box.center());
        const auto e=box.extent();
        const auto span=[&](int axis) {
            const auto v=basis.row(axis);
            return std::abs(v.x)*e.x+std::abs(v.y)*e.y+std::abs(v.z)*e.z;
        };
        const float dx=span(0),dy=span(1);
        auto flags=static_cast<uint32_t*>(dynamic[slot].mask.contents);
        auto cell=[](float v) {return std::clamp(int((v+1)*(side/2)),0,side-1);};
        for(int bit:{1,2}) {
            float pad=(bit==1?.06f:5.8f)*radius;
            const int x0=cell(center.x-dx-pad),x1=cell(center.x+dx+pad);
            const int y0=cell(center.y-dy-pad),y1=cell(center.y+dy+pad);
            for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) flags[y*side+x]|=bit;
        }
    }

    Buffer allocate(NSUInteger bytes,MTLResourceOptions options) {
        auto buffer=[device newBufferWithLength:bytes options:options];
        if(!buffer) throw std::runtime_error("Cannot allocate ray tracing buffer");
        return buffer;
    }
    Accel structure(NSUInteger bytes) {
        auto result=[device newAccelerationStructureWithSize:bytes];
        if(!result) throw std::runtime_error("Cannot allocate acceleration structure");
        return result;
    }
    void reserve(NSUInteger count) {
        if(count<=capacity) return;
        capacity=std::bit_ceil(std::max<NSUInteger>(256,count));
        for(auto& buffers:dynamic) {
            buffers.instances=allocate(capacity*sizeof(Instance),MTLResourceStorageModeShared);
            buffers.materials=allocate(capacity*sizeof(Vec4),MTLResourceStorageModeShared);
        }
    }
public:
    const Aabb* bounds(MeshRange mesh) const {
        auto it=parts.find((uint64_t(mesh.firstIndex)<<32)|mesh.indexCount);
        return it==parts.end()?nullptr:&it->second.bounds;
    }
    explicit MetalRays(id<MTLDevice> gpu):device(gpu) {}

    bool prepare(id<MTLCommandBuffer> cmd,const Frame& f,const Mat4& light,Buffer vertices,Buffer indices,unsigned index) {
        if(f.draws.empty() || !vertices || !indices) return false;
        reserve(f.draws.size());
        slot=index;
        auto& [instances,materials,mask,scratch,top]=dynamic[slot];
        if(!mask) mask=allocate(side*side*sizeof(uint32_t),MTLResourceStorageModeShared);
        std::memset(mask.contents,0,mask.length);
        const float lightScale=length(light.row(0).xyz());
        ++frame;
        [visible removeAllObjects];
        std::vector<Build> jobs;
        auto transforms=static_cast<Instance*>(instances.contents);
        auto paint=static_cast<Vec4*>(materials.contents);
        NSUInteger count=0,bytes=0;
        for(const auto& d:f.draws) {
            if(!d.shadow || d.mesh.indexCount<3 || d.params.x==4.f) continue;
            const auto& c=d.model.col;
            if(std::abs(dot(c[0].xyz(),cross(c[1].xyz(),c[2].xyz())))<1.e-10f) continue;
            const auto [first,length]=d.mesh;
            if(first%3 || length%3 || (size_t(first)+length)*4>indices.length)
                throw std::runtime_error("Invalid ray tracing mesh range");
            auto& part=parts[(uint64_t(first)<<32)|length];
            if(!part.geometry) {
                auto points=static_cast<const titan::Vertex*>(vertices.contents);
                auto ids=static_cast<const uint32_t*>(indices.contents)+first;
                for(uint32_t i=0;i<length;++i) part.bounds.add(points[ids[i]].position);
                auto tri=[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
                tri.vertexBuffer=vertices;
                tri.vertexStride=sizeof(titan::Vertex);
                tri.indexBuffer=indices;
                tri.indexBufferOffset=first*4ull;
                tri.indexType=MTLIndexTypeUInt32;
                tri.triangleCount=length/3;
                tri.opaque=YES;
                auto desc=[MTLPrimitiveAccelerationStructureDescriptor descriptor];
                desc.geometryDescriptors=@[tri];
                const auto size=[device accelerationStructureSizesWithDescriptor:desc];
                part.geometry=structure(size.accelerationStructureSize);
                jobs.push_back({part.geometry,desc,bytes});
                bytes+=(size.buildScratchBufferSize+255)&~NSUInteger(255);
            }
            mark(part.bounds,light*d.model,lightScale);
            if(part.frame!=frame) {
                part.frame=frame;
                part.slot=unsigned(visible.count);
                [visible addObject:part.geometry];
            }
            Instance instance{};
            for(int j=0;j<4;++j)
                instance.transformationMatrix.columns[j]=MTLPackedFloat3Make(c[j].x,c[j].y,c[j].z);
            instance.options=MTLAccelerationStructureInstanceOptionDisableTriangleCulling;
            instance.mask=0xff;
            instance.accelerationStructureIndex=part.slot;
            instance.userID=first/3;
            transforms[count]=instance;
            paint[count++]=d.params;
        }
        if(!count) return false;
        auto desc=[MTLInstanceAccelerationStructureDescriptor descriptor];
        desc.instanceDescriptorType=MTLAccelerationStructureInstanceDescriptorTypeUserID;
        desc.instanceDescriptorStride=sizeof(Instance);
        desc.instanceDescriptorBuffer=instances;
        desc.instanceCount=count;
        desc.instancedAccelerationStructures=visible;
        // The two encoders serialize the builds. Individual mesh builds may
        // overlap, so their scratch regions must be disjoint.
        const auto size=[device accelerationStructureSizesWithDescriptor:desc];
        if(!top || top.size<size.accelerationStructureSize)
            top=structure(size.accelerationStructureSize);
        bytes=std::max(bytes,size.buildScratchBufferSize);
        if(scratch.length<bytes) scratch=allocate(bytes,MTLResourceStorageModePrivate);
        if(!jobs.empty()) {
            auto build=[cmd accelerationStructureCommandEncoder];
            if(!build) throw std::runtime_error("Cannot build ray tracing meshes");
            for(const auto& job:jobs)
                [build buildAccelerationStructure:job.geometry descriptor:job.desc
                        scratchBuffer:scratch scratchBufferOffset:job.offset];
            [build endEncoding];
        }
        auto build=[cmd accelerationStructureCommandEncoder];
        if(!build) throw std::runtime_error("Cannot build ray tracing instances");
        [build buildAccelerationStructure:top descriptor:desc scratchBuffer:scratch scratchBufferOffset:0];
        [build endEncoding];
        if(frame==1) gpuLog(std::format("Metal RT: {} meshes, {} instances, {} MiB scratch",
                                        parts.size(),count,bytes>>20));
        return true;
    }

    void bind(id<MTLComputeCommandEncoder> encoder,Buffer vertices,Buffer indices) const {
        for(Accel part in visible)
            [encoder useResource:part usage:MTLResourceUsageRead];
        [encoder setBuffer:dynamic[slot].mask offset:0 atIndex:9];
        [encoder setAccelerationStructure:dynamic[slot].top atBufferIndex:5];
        [encoder setBuffer:dynamic[slot].materials offset:0 atIndex:6];
        [encoder setBuffer:vertices offset:0 atIndex:7];
        [encoder setBuffer:indices offset:0 atIndex:8];
    }
};
}
