#include "batches.hpp"
#include "finish_map.hpp"
#include "sprites.hpp"
#include <stdexcept>

using namespace tc;

int main() {
    const auto mips=finishLevels();
    const FinishMap finish;
    if(mips.size()!=87380 || !std::equal(finish.pixels.begin(),finish.pixels.end(),mips.begin()))
        throw std::runtime_error("Missing or corrupt pressed metal texture");
    for(size_t offset=0,width=FinishMap::size;width>1;width/=2) {
        size_t next=offset+width*width*4;
        for(size_t c=0;c<4;++c)
            if(mips.at(next+c)!=(mips[offset+c]+mips[offset+c+4]+mips[offset+c+width*4]+mips[offset+c+width*4+4]+2)/4)
                throw std::runtime_error("Wrong finish mip offset or channel");
        offset=next;
    }
    InstanceBatches batches;
    std::vector<Draw> draws;
    for(unsigned i=0;i<600;++i) {
        Draw d{};
        d.mesh={i%6==1?3u:0u,i%6==2?9u:6u};
        d.params={3,i%6==3?-1.f:0.f,float(i),0};
        d.model.col[3][0]=float(i);
        d.shadow=i%6!=4;
        draws.push_back(d);
    }
    std::vector<ModelInstance> models(draws.size());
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
    // The source mesh is temporary. Models at the same index in the next
    // arena can have different bounds. Culling never removes a shadow.
    Frame world;
    world.draws.push_back({{0,3},Mat4::translation({4,0,0}),{1,0,0,0}});
    world.draws.push_back({{0,3},Mat4::translation({0,0,0}),{1,0,1,0}});
    for(float center:{0.f,-4.f}) {
        MeshData triangle,arena;
        triangle.vertices={{{center,0,.5f}},{{center+.1f,0,.5f}},{{center,.1f,.5f}}};
        triangle.indices={0,1,2};
        arena.append(triangle);
        batches.upload(arena);
        arena={};
        batches.prepare(world);
        const auto& group=batches.groups.at(0);
        if(group.visible!=1 || group.count!=2 || batches.instances[0].params.z!=(center==0?1.f:0.f)
            || world.draws[0].params.z!=0)
            throw std::runtime_error("Stale camera bounds or changed ray index");
        std::array<ModelInstance,2> shared{};
        batches.prepare(world,shared.data());
        if(batches.groups.at(0).visible!=1 || shared[0].params.z!=batches.instances[0].params.z ||
           shared[1].params.z!=batches.instances[1].params.z)
            throw std::runtime_error("Shared Metal stream disagrees with host packing");
    }
    batches.upload({});
    batches.prepare(world);
    if(batches.groups.at(0).visible!=2) throw std::runtime_error("Unknown range culled");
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
    // An off-screen emitter with a large trajectory must leave the final
    // slot for a visible effect. A puff that drifts into view still counts.
    gpu.particles.resize(Sprites::budget/6-1);
    const auto off=camera.right()*(camera.span()*.5f+10.f);
    Sprites fx(gpu,camera);
    fx.exhaust(off,{},1,14.5f,.1f,0,{1,1,1},.8f,1,0);
    fx.spark(off,{0,1,0},6,.1f,{1,1,1},1);
    fx.glow({},1,{1,1,1},2);
    if(gpu.particles.size()!=Sprites::budget/6 || gpu.particles.back().shape!=ParticleShape::Billboard ||
       gpu.particles.back().kind!=float(Sprite::Glow))
        throw std::runtime_error("Off-screen smoke or sparks displaced a visible effect");
    gpu.particles.clear();
    fx.exhaust(off,-camera.right()*4.f,1,14.5f,.9f,0,{1,1,1},.8f,1,0);
    if(gpu.particles.size()!=1) throw std::runtime_error("Smoke drifting into view was lost");
    gpu.particles.resize(Sprites::budget/6);
    if(Sprites(gpu,camera).visible({},1)) throw std::runtime_error("Particle budget exceeded");
}
