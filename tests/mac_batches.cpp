#include "mac/batches.hpp"
#include "sprites.hpp"
#include <stdexcept>

using namespace tc;

int main() {
    MetalBatches batches;
    std::vector<Draw> draws;
    for(unsigned i=0;i<600;++i) {
        Draw d{};
        d.mesh={i%6==1?3u:0u,i%6==2?9u:6u};
        d.params={3,i%6==3?-1.f:0.f,float(i),0};
        d.model.col[3][0]=float(i);
        d.shadow=i%6!=4;
        draws.push_back(d);
    }
    std::vector<MetalModel> models(draws.size());
    for(int pass=0;pass<2;++pass) {
        batches.pack(draws,models.data());
        if(batches.groups.size()!=5 || batches.casters!=std::vector<size_t>{0,1,2,3} ||
           batches.groups[0].count!=200 || !batches.groups[3].fading)
            throw std::runtime_error("Incorrect mesh, shadow or fade grouping");
        size_t next=0;
        std::vector<int> seen(draws.size());
        for(const auto& group:batches.groups) {
            if(group.first!=next) throw std::runtime_error("Gap in instance stream");
            int previous=-1;
            for(size_t i=0;i<group.count;++i) {
                const auto& model=models.at(next++);
                int id=int(model.params.z);
                const auto& d=draws.at(id);
                if(id<=previous || model.transform.col[3][0]!=float(id) || d.shadow!=group.shadow ||
                   d.mesh.firstIndex!=group.mesh.firstIndex || d.mesh.indexCount!=group.mesh.indexCount ||
                   (d.params.y<0)!=group.fading || seen[id]++)
                    throw std::runtime_error("Instance order, transform or attributes changed");
                previous=id;
            }
        }
        if(next!=draws.size()) throw std::runtime_error("Missing instances");
        Uniforms view{};
        const Aabb box{{-.1f,-.1f,0},{.1f,.1f,1}};
        models[3].transform=Mat4::translation({.5f,0,0});
        batches.cull(models.data(),view,[&](MeshRange) {return &box;});
        if(batches.groups[0].visible!=2 || batches.groups[0].count!=200 ||
           models[1].params.z!=11.f || batches.groups[4].visible!=100)
            throw std::runtime_error("Camera culling lost casters or changed visible order");
        batches.pack({},nullptr);
        if(!batches.groups.empty() || !batches.casters.empty()) throw std::runtime_error("Stale batch");
    }
    Camera camera;
    Frame cpu,gpu;
    gpu.gpuParticles=true;
    for(auto frame:{&cpu,&gpu}) {
        Sprites fx(*frame,camera);
        Vec3 tint{1,.5f,.2f};
        fx.glow({},1,tint,2);
        fx.ribbon({},{1,0,0},.2f,tint,2);
        fx.ring({},1,tint,1,2,0);
        fx.spark({},{1,1,0},1,.2f,tint,2);
        fx.exhaust({},{1,0,0},1,2,.1f,0,tint,.8f,2,0);
    }
    if(cpu.sprites.size()!=30 || gpu.particles.size()!=5 || !gpu.sprites.empty() || !cpu.particles.empty())
        throw std::runtime_error("Incorrect particle path");
    for(size_t i=0;i<5;++i) {
        const auto& p=gpu.particles[i];
        if(size_t(p.shape)!=i || p.color!=cpu.sprites[6*i].color)
            throw std::runtime_error("Particle order or color changed");
    }
    gpu.particles.resize(Sprites::budget/6);
    if(Sprites(gpu,camera).visible({},1)) throw std::runtime_error("Particle budget exceeded");
}
