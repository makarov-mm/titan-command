#include "models.hpp"

#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using namespace tc;

void check(bool valid,const char* message) {
    if (!valid) throw std::runtime_error(message);
}

using Parts=std::vector<uint32_t>;
struct Fixture {
    Models models;
    WorldData world;
    size_t firstIndex{}, endIndex{};

    Fixture() {
        // A nonzero starting offset catches any accidental use of local indices.
        MeshBuilder seed;
        seed.box({},{1,1,1});
        world.mesh.append(seed.mesh);
        firstIndex=world.mesh.indices.size();
        const auto firstVertex=world.mesh.vertices.size();
        models.build(world);
        endIndex=world.mesh.indices.size();
        check(endIndex>firstIndex,"No geometry generated");
        for (size_t i=firstIndex;i<endIndex;i++) {
            const auto v=world.mesh.indices[i];
            check(v>=firstVertex && v<world.mesh.vertices.size(),"Invalid absolute vertex index");
        }
        for (const auto& v:world.mesh.vertices)
            check(isFinite(v.position) && std::isfinite(v.uv.x) && std::isfinite(v.uv.y),
                  "Non-finite model vertex");
    }

    Parts validate(const Frame& frame) const {
        Parts ids;
        for (const Draw& draw:frame.draws) {
            const auto [start,count]=draw.mesh;
            check(count && count%3==0 && start%3==0 && start>=firstIndex && size_t(start)+count<=endIndex,
                  "Draw outside shared index buffer");
            for (auto col:draw.model.col)
                check(isFinite(col.xyz()) && std::isfinite(col.w),"Invalid model transform");
            ids.push_back(start);
        }
        check(!ids.empty(),"Empty model");
        return ids;
    }
};

Unit sample(Role role,int team,Design design={}) {
    Unit u{};
    const auto bp=role==Role::Custom?spec(design):spec(role);
    u.role=role;
    u.team=team;
    u.design=bp.design;
    u.kit=bp.kit;
    u.velocity={4,0,-6};
    u.baseYaw=.74f;
    u.yaw=1.1f;
    u.pitch=.16f;
    u.phase=2.43f;
    u.elevation=.74f;
    u.cargo=cargoCapacity;
    u.recoil=.61f;
    u.pos=onGround(Arena::Jungle,{9,0,39});
    if (role==Role::Helicopter) u.pos.y=24;
    return u;
}

Design combination(int n) { return {n&3,n>>2&1,n>>3&1,n>>4&1,n>>5&1}; }

void units(const Fixture& f) {
    for (int team:{0,1}) for (bool fine:{false,true}) {
        std::set<Parts> variants;
        for (int n=0;n<64;++n) {
            Frame frame;
            const auto u=sample(Role::Custom,team,combination(n));
            f.models.drawUnit(frame,f.world,u,Arena::Jungle,1.3f,fine);
            variants.insert(f.validate(frame));
        }
        check(variants.size()==64,"Two workshop loadouts resolved to the same parts");
        std::set<Parts> roles;
        for (int i=0;i<int(Role::Custom);i++) {
            Frame frame;
            f.models.drawUnit(frame,f.world,sample(Role(i),team),Arena::Jungle,1.3f,fine);
            roles.insert(f.validate(frame));
        }
        check(roles.size()==int(Role::Custom),"Two preset roles resolved to the same parts");
    }
}

void structures(const Fixture& f) {
    Battle b;
    b.arena=Arena::Desert;
    b.power={200,200};
    b.time=1.78f;
    b.relays[0].owner=0;
    b.relays[1].owner=1;
    b.relays[2].owner=-1;
    for (int amount:{0,60,220}) b.fields.push_back({{float(amount)/4,0,4},amount,220});
    std::set<Parts> previews;
    const float relief=std::max(terrainFor(Arena::Desert).peak,terrainFor(Arena::Jungle).peak);
    for (int i=0;i<int(Structure::Count);++i) {
        const auto type=Structure(i);
        const Vec3 p=onGround(b.arena,{float(i-6)*14,0,-9});
        for (bool valid:{true,false}) {
            Frame ghost;
            f.models.preview(ghost,type,p,valid);
            previews.insert(f.validate(ghost));
            for (const auto& d:ghost.draws)
                check(!d.shadow && d.params.x==4 && (d.params.y>.5f)==valid,"Invalid site preview");
            const auto range=ghost.draws.front().mesh;
            float bottom=0;
            for (unsigned j=0;j<range.indexCount;++j) {
                const auto ix=f.world.mesh.indices[range.firstIndex+j];
                bottom=std::min(bottom,f.world.mesh.vertices[ix].position.y);
            }
            check(-bottom>=relief,"Foundation misses downhill terrain");
        }
        for (int team:{0,1}) {
            auto& building=b.buildings.emplace_back();
            building.type=type;
            building.team=team;
            building.id=int(b.buildings.size());
            building.pos=p+Vec3{0,0,18.f*team};
            building.queue.push_back(Job{});
        }
    }
    check(previews.size()==int(Structure::Count),"Missing or duplicate structure preview");
    for (float progress:{0.f,.5f,1.f}) {
        Frame frame;
        for (auto& site:b.buildings) site.progress=progress;
        f.models.draw(frame,f.world,b,Camera{});
        const auto ids=f.validate(frame);
        for (const auto& parts:previews)
            check(std::find(ids.begin(),ids.end(),parts.front())!=ids.end(),"Preview and site models differ");
        check(std::count_if(frame.draws.begin(),frame.draws.end(),[](auto& d){return d.params.x==5;})==3,
              "Missing mineral fields");
    }
}

void shipyardFacing(const Fixture& f) {
    Battle b;
    auto& yard=b.buildings.emplace_back();
    yard.type=Structure::Shipyard;
    yard.progress=1;
    yard.pos={64,0,81};
    for (float yaw:{0.f,1.57079633f,-1.57079633f,3.14159265f,.68f}) {
        yard.yaw=yaw;
        const Vec3 exit{std::sin(yaw),0,-std::cos(yaw)};
        const auto checkPose=[&](const Frame& frame) {
            f.validate(frame);
            const auto& base=frame.draws.front().model;
            check(length(transformPoint(base,{0,0,-8})-(yard.pos+exit*8))<.001f,
                  "Shipyard slipway does not face the launch point");
        };
        Frame preview;
        f.models.preview(preview,yard.type,yard.pos,true,yard.yaw);
        checkPose(preview);
        for (int team:{0,1}) {
            yard.team=team;
            Frame built;
            f.models.draw(built,f.world,b,Camera{});
            checkPose(built);
        }
    }
}

void largeArmy(const Fixture& f) {
    Battle b;
    Camera camera;
    camera.focus={};
    camera.span=310;
    Frame frame, expected;
    f.models.draw(expected,f.world,b,camera);
    for (int i=0;i<128;i++) {
        auto u=sample(Role::Custom,i/64,combination(i%64));
        u.id=i+1;
        u.pos={(i%16-7.5f)*9.5f,0,(i/16-3.5f)*9.5f};
        b.units.push_back(u);
        f.models.drawUnit(expected,f.world,u,b.arena,b.time,false);
    }
    f.models.draw(frame,f.world,b,camera);
    check(f.validate(frame)==f.validate(expected),"Army was truncated or a model was skipped");
    std::cout << b.units.size() << " units, " << frame.draws.size() << " draw ranges.\n";
}
} // namespace

int main() try {
    Fixture f;
    structures(f);
    // Match the desktop client's post-upload lifetime.
    f.world.mesh={};
    units(f);
    shipyardFacing(f);
    largeArmy(f);
    std::cout << "All structure previews, unit roles and 64 designs passed on both teams.\n";
} catch (const std::exception& e) {
    std::cerr << "Model check failed: " << e.what() << '\n';
    return 1;
}
