#include "models.hpp"
#include "arena/arena.hpp"
#include "world/materials.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace tc;

struct Face {
    Vec3 a,b,c,normal;
    unsigned index;
};

struct Pixel {
    float depth=-1e6f;
    const Face* front{};
    const Face* overlap{};
};

// Sample triangle interiors in an orthographic depth buffer. Ignore shared
// edges, crossing surfaces, buried foundations and overlaps hidden by armor.
// Both faces can use the same material but have different UV coordinates.
void checkView(const std::vector<Face>& faces,Vec3 center,float diameter,Vec3 eye,
               bool building,const std::string& label) {
    constexpr int size=192;
    constexpr float depthTolerance=.00009f;
    const Vec3 z=normalize(eye),x=normalize(cross(Vec3{0,1,0},z)),y=cross(z,x);
    const auto project=[&](Vec3 p) {
        p=p-center;
        return Vec3{size*.5f+.271f+dot(x,p)*size/diameter,
                    size*.5f+.467f+dot(y,p)*size/diameter,dot(z,p)};
    };
    std::vector<Pixel> pixels(size*size);
    for(const auto& face:faces) {
        if(dot(face.normal,z)<.006f) continue;
        const Vec3 a=project(face.a),b=project(face.b),c=project(face.c);
        const Vec3 e=b-a,f=c-a;
        const float det=e.x*f.y-e.y*f.x;
        if(det<1e-5f) continue;
        const int left=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
        const int right=std::min(size-1,int(std::max({a.x,b.x,c.x})));
        const int bottom=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
        const int top=std::min(size-1,int(std::max({a.y,b.y,c.y})));
        for(int j=bottom;j<=top;++j) for(int i=left;i<=right;++i) {
            const float u=((i-a.x)*f.y-(j-a.y)*f.x)/det;
            const float v=((j-a.y)*e.x-(i-a.x)*e.y)/det;
            if(u<1e-4f || v<1e-4f || u+v>.9999f) continue;
            if(building && face.a.y+u*(face.b.y-face.a.y)+v*(face.c.y-face.a.y)<-.01f) continue;
            const float depth=a.z+u*e.z+v*f.z;
            auto& hit=pixels[j*size+i];
            if(depth<hit.depth-depthTolerance) continue;
            if(hit.front && depth<=hit.depth+depthTolerance &&
               dot(face.normal,hit.front->normal)>.999999f &&
               std::abs(dot(face.a-hit.front->a,hit.front->normal))<.00004f)
                hit.overlap=&face;
            else if(depth>hit.depth) hit={depth,&face,nullptr};
        }
    }
    // A single sample on a seam may vary with floating-point rounding.
    int count=0;
    for(const auto& hit:pixels) if(hit.overlap && ++count>=2)
        throw std::runtime_error(label+" overlapping faces at mesh indices "+
                                 std::to_string(hit.front->index)+" and "+std::to_string(hit.overlap->index));
}

void inspect(const WorldData& world,const Frame& frame,const std::string& label,bool building=false) {
    std::vector<Face> faces;
    Vec3 lo{1e6f,1e6f,1e6f},hi=-lo;
    const auto& mesh=world.mesh;
    for(const auto& draw:frame.draws) {
        const auto [start,count]=draw.mesh;
        const auto point=[&](unsigned i) {
            Vec3 p=transformPoint(draw.model,mesh.vertices[mesh.indices[i]].position);
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
            return p;
        };
        for(unsigned i=start;i<start+count;i+=3) {
            const Vec3 a=point(i),b=point(i+1),c=point(i+2),n=cross(b-a,c-a);
            if(dot(n,n)>1e-14f) faces.push_back({a,b,c,normalize(n),i});
        }
    }
    if(faces.empty()) throw std::runtime_error(label+" has no geometry");
    const Vec3 eyes[]={{1,1,1},{-1,1,1},{-1,1,-1},{1,1,-1},{.1f,8,1}};
    for(auto eye:eyes) checkView(faces,(lo+hi)*.5f,length(hi-lo),eye,building,label);
}

// These objects are placed by the simulation rather than buildArena.
void dynamicScenery() {
    Models models;
    WorldData world;
    models.build(world);
    Battle battle;
    battle.arena=Arena::Pier;
    Camera camera;
    camera.focus={};
    const Vec3 offscreen{900,0,900};
    for(auto& relay:battle.relays) relay.pos=offscreen;
    const auto examine=[&](const std::string& name) {
        Frame frame;
        models.draw(frame,world,battle,camera);
        inspect(world,frame,name,true);
    };
    for(int i=0;i<int(AnimalKind::Count);++i) {
        auto& animal=battle.wildlife.emplace_back();
        animal.kind=AnimalKind(i);
        animal.hp=animal.stats().hp;
        animal.speed=4;
        animal.stride=.82f;
        examine("animal "+std::to_string(i));
        battle.wildlife.clear();
    }
    for(bool rich:{false,true}) for(int level=0;level<=36;++level) {
        battle.fields={{{},level*10,360,0,rich}};
        examine(std::string(rich?"prismatic":"mineral")+" level "+std::to_string(level));
    }
    battle.fields.clear();
    battle.relays[0].pos={};
    for(int owner:{-1,0,1}) {
        battle.relays[0].owner=owner;
        examine("drill owner "+std::to_string(owner));
    }
    battle.relays[0].pos=offscreen;
    world.cityLots.emplace_back().index=0;
    camera.focus=coverFor(battle.arena)[0].center;
    auto& site=battle.city[0];
    site.hp=site.maxHp=depotHealth;
    for(auto type:{Garage,Hospital,DryDock}) for(int owner:{-1,0}) {
        site.depot=type;
        site.owner=owner;
        battle.time=.77f;
        examine("depot "+std::to_string(int(type))+" owner "+std::to_string(owner));
    }
}

void scenery() {
    size_t checked=0;
    for(int id=0;id<titan::arenaCount;++id) {
        WorldData world;
        const auto arena=Arena(id);
        titan::buildArena(world,arena);
        const auto name=std::string(titan::arenaCodes[id]);
        // Flat-shaded quads gave each ledge a single lighting value. Check
        // for interpolated normals on the rock itself, away from vegetation.
        bool smoothRock=false, movingGrass=false, movingCrown=false;
        for(std::size_t i=0;i<world.mesh.indices.size();i+=3) {
            const auto& a=world.mesh.vertices[world.mesh.indices[i]];
            const auto material=titan::Material(a.color.a);
            const bool rock=material==titan::Material::Rock;
            const bool crown=material==titan::Material::Broadleaf || material==titan::Material::Needles;
            const bool grass=material==titan::Material::Grass;
            if(!rock && !crown && !grass && material!=titan::Material::Bark) continue;
            const auto n=titan::unpackNormal(a);
            for(unsigned j=0;j<3;++j) {
                const auto& v=world.mesh.vertices[world.mesh.indices[i+j]];
                const auto m=titan::unpackNormal(v);
                if(v.color.a!=a.color.a || std::abs(dot(m,m)-1.f)>.001f)
                    throw std::runtime_error(name+" invalid landscape material or normal");
                if(rock && dot(n,m)<.995f) smoothRock=true;
                // The wind weight lives below the signed shoreline range.
                if(v.normal[3]<-16384) {
                    movingGrass|=grass;
                    movingCrown|=crown;
                }
            }
        }
        if(!smoothRock) throw std::runtime_error(name+" missing smooth rock faces");
        if(!movingGrass || (arena!=Arena::Icebreaker && !movingCrown))
            throw std::runtime_error(name+" missing wind-responsive vegetation");
        auto examine=[&](MeshRange range) {
            if(!range.indexCount) return;
            Frame frame;
            frame.draws.push_back({range,{},{}});
            inspect(world,frame,name+" range "+std::to_string(range.firstIndex),true);
            ++checked;
        };
        for(const auto& chunk:world.chunks) examine(chunk.mesh);
        // Mutually exclusive damage stages occupy the same space by design.
        for(const auto& lot:world.cityLots) for(auto stage:lot.stages) examine(stage);
        for(const auto& street:world.streetMeshes) {
            examine(street.intact);
            examine(street.debris);
            examine(street.lens);
            examine(street.cable);
        }
        examine(world.wheel.rim);
        examine(world.wheel.car);
        if(arena==Arena::Wind || arena==Arena::Breadbasket || arena==Arena::Archipelago) {
            if(!world.rotor.indexCount || world.turbines.empty())
                throw std::runtime_error(name+" has no turbines");
            examine(world.rotor);
            // Exercise the real render path without the rest of the map.
            WorldData farm;
            farm.rotor=world.rotor;
            farm.turbines.push_back(world.turbines.back());
            Camera camera;
            camera.focus=farm.turbines.front().axle.col[3].xyz();
            Models models;
            Battle battle;
            battle.arena=arena;
            const auto pose=[&](int tick) {
                Frame frame;
                battle.time=float(tick)/tickRate;
                battle.weather=weatherAt(arena,tick);
                models.draw(frame,farm,battle,camera);
                for(const auto& draw:frame.draws) if(draw.mesh.firstIndex==farm.rotor.firstIndex) {
                    if(length(draw.model.col[3].xyz()-camera.focus)>.001f)
                        throw std::runtime_error("Turbine hub moved");
                    return draw.model.col[1].xyz();
                }
                throw std::runtime_error("Visible turbine was culled");
            };
            const Vec3 first=pose(0),paused=pose(0),moving=pose(tickRate);
            if(first!=paused || length(first-moving)<.1f)
                throw std::runtime_error(name+" rotor did not follow simulation time");
        }
    }
    std::cout<<checked<<" scenery meshes checked across "<<titan::arenaCount<<" arenas.\n";
}
} // namespace

int main(int argc,char** argv) try {
    if(argc==2 && std::string(argv[1])=="--environment") {
        dynamicScenery();
        scenery();
        return 0;
    }
    Models models;
    WorldData world;
    models.build(world);
    for(auto doctrine:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        const auto prefix="Doctrine "+std::to_string(int(doctrine));
        for(int i=0;i<int(Structure::Count);++i) {
            Frame frame;
            models.preview(frame,Structure(i),{},false,0,doctrine);
            inspect(world,frame,prefix+" building "+std::to_string(i),true);
        }
        for(int i=0;i<=int(Role::Custom);++i) {
            Unit u{};
            u.role=Role(i);
            const auto bp=u.role==Role::Custom?spec(signature(doctrine)):spec(u.role);
            u.design=bp.design;
            u.kit=bp.kit;
            u.hp=u.maxHp=bp.hp;
            u.bombs=3;
            u.cargo=cargoCapacity;
            u.elevation=.45f;
            for(bool fine:{true,false}) {
                Frame frame;
                models.drawUnit(frame,world,u,Arena::Pier,0,fine,doctrine);
                inspect(world,frame,prefix+" unit "+std::to_string(i)+(fine?" near":" far"));
            }
        }
    }
    std::cout<<"Visible model surfaces passed for all three doctrines.\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
