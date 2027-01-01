#pragma once
#include "renderer.hpp"
#include <bit>
#include <cstddef>
#include <span>
#include <unordered_map>

namespace tc {
// Match the std430 array in common.glsl. A single upload feeds all geometry
// passes. Keep Frame::draws intact for ray instance and material indices.
struct alignas(16) ModelInstance {
    Mat4 transform;
    Vec4 params;
};
static_assert(sizeof(ModelInstance)==80 && offsetof(ModelInstance,params)==64);

struct InstanceBatches {
    struct Batch {
        MeshRange mesh;
        bool shadow, fading;
        size_t first{}, count{}, visible{};
    };
    std::vector<Batch> groups;
    std::vector<size_t> casters;

    std::vector<ModelInstance> instances;

    // The client releases its CPU geometry after upload. Retain one local
    // box per appended part, never a copy of the complete vertex stream.
    void upload(const MeshData& mesh) {
        boxes.clear();
        boxes.reserve(mesh.parts.size());
        for(const auto& part:mesh.parts) {
            Aabb box;
            for(const auto& vertex:std::span(mesh.vertices).subspan(part.firstVertex,part.vertexCount))
                box.add(vertex.position);
            boxes.emplace(keyOf({part.firstIndex,part.indexCount}),box);
        }
    }

    void prepare(const Frame& frame) {
        instances.resize(frame.draws.size());
        prepare(frame,instances.data());
    }

    // Metal packs directly into its current shared submission buffer.
    void prepare(const Frame& frame,ModelInstance* dst) {
        pack(frame.draws,dst);
        cull(dst,frame.scene,[&](MeshRange mesh) -> const Aabb* {
            auto it=boxes.find(keyOf(mesh));
            // An unregistered range (such as a piece of a broken building)
            // must still render, even when its parent is outside the camera.
            return it==boxes.end()?nullptr:&it->second;
        });
    }

    void pack(std::span<const Draw> draws,ModelInstance* dst) {
        groups.clear();
        casters.clear();
        membership.resize(draws.size());
        // Reuse a low-load table and preserve first appearance of each mesh.
        // Model transforms, tint and damage vary independently per instance.
        const auto mask=std::bit_ceil(2*draws.size()+1)-1;
        slots.assign(mask+1,0);
        for(size_t i=0;i<draws.size();++i) {
            const auto& d=draws[i];
            const bool fading=d.params.y<0;
            size_t key=(d.mesh.firstIndex*2654435761u+d.mesh.indexCount*97u+2*d.shadow+fading)&mask;
            while(slots[key]) {
                const auto& g=groups[slots[key]-1];
                if(g.mesh.firstIndex==d.mesh.firstIndex && g.mesh.indexCount==d.mesh.indexCount &&
                   g.shadow==d.shadow && g.fading==fading) break;
                key=(key+1)&mask;
            }
            if(!slots[key]) {
                if(d.shadow) casters.push_back(groups.size());
                groups.push_back({d.mesh,d.shadow,fading});
                slots[key]=groups.size();
            }
            membership[i]=slots[key]-1;
            ++groups[membership[i]].count;
        }
        size_t end=0;
        for(auto& g:groups) {
            g.first=end;
            end+=g.count;
            g.count=0;
        }
        for(size_t i=0;i<draws.size();++i) {
            auto& g=groups[membership[i]];
            dst[g.first+g.count++]={draws[i].model,draws[i].params};
        }
        for(auto& g:groups) g.visible=g.count;
    }

    // The simulation includes a large off-screen margin for shadow casters.
    // Keep them in the light pass, but skip their vertices in both camera
    // passes. Preserve visible instance order and the original ray indices.
    template<class Bounds>
    void cull(ModelInstance* models,const Uniforms& view,Bounds bounds) {
        const auto camera=Frustum::fromMatrix(view.view);
        const float pad=.05f+.32f*(std::abs(view.reconnaissance.z)+std::abs(view.reconnaissance.w));
        for(auto key:casters) {
            auto& g=groups[key];
            const auto* box=bounds(g.mesh);
            if(!box || !box->valid()) continue;
            const auto e=box->extent();
            g.visible=0;
            for(size_t j=0;j<g.count;++j) {
                auto& instance=models[g.first+j];
                const auto& m=instance.transform;
                const Vec3 center=transformPoint(m,box->center());
                const auto span=[&](int axis) {
                    auto row=m.row(axis);
                    return pad+std::abs(row.x)*e.x+std::abs(row.y)*e.y+std::abs(row.z)*e.z;
                };
                const Vec3 r{span(0),span(1),span(2)};
                if(!camera.intersects({center-r,center+r})) continue;
                if(j!=g.visible) std::swap(instance,models[g.first+g.visible]);
                ++g.visible;
            }
        }
    }
private:
    static uint64_t keyOf(MeshRange mesh) { return uint64_t(mesh.firstIndex)<<32 | mesh.indexCount; }
    std::unordered_map<uint64_t,Aabb> boxes;
    std::vector<size_t> slots,membership;
};
} // namespace tc
