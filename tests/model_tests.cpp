#include "models.hpp"
#include "mech/skeleton.hpp"
#include "archive.hpp"
#include "battery.hpp"
#include "gunboat.hpp"

#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using namespace tc;

void check(bool valid,const char* message) {
    if (!valid) throw std::runtime_error(message);
}

void malformedLofts() {
    MeshBuilder b;
    const std::vector<Vec3> triangle{{0,0,0},{1,0,0},{0,0,1}};
    b.loft({{},{}},false,false,.5f);
    b.loft({triangle,{}},true,true,.5f);
    b.loft({triangle,{{0,1,0},{1,1,0}}},true,true,.5f);
    check(b.mesh.vertices.empty(),"Malformed loft generated vertices");
}

void scaledNormals() {
    const Vec3 tangent{1,.5f,-.7f}, bitangent{-.3f,1,.65f};
    const auto normal=normalize(cross(tangent,bitangent));
    for (float sign:{1.f,-1.f}) {
        const auto basis=art::T({-7,1,3})*art::ry(.62f)*
                         Mat4::scale({3.4f*sign,.14f,1.8f})*art::rx(-.37f);
        const auto n=surfaceNormal(basis,normal);
        check(std::abs(length(n)-1)<1e-5f,"Non-unit normal under scaling");
        for(const auto& edge:{tangent,bitangent})
            check(std::abs(dot(n,normalize(transformVector(basis,edge))))<1e-5f,
                  "Scaled normal is not perpendicular to transformed tangent");
        check(dot(n,transformVector(basis,normal))>0,"Mirrored surface normal faces inward");
        MeshBuilder mesh;
        mesh.transform=basis;
        const auto id=mesh.vertex({},normal,{});
        check(length(unpackNormal(mesh.mesh.vertices[id])-n)<4e-5f,"Baked vertex lost normal transform");
    }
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
    u.hp=u.maxHp=bp.hp;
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

Design combination(int n) { return {n&3,n>>2&1,n>>3&1,n>>4&1,n>>5}; }

void mortarMuzzle(const Fixture& f) {
    Frame frame;
    auto u=sample(Role::Custom,0,signature(Doctrine::Union));
    f.models.drawUnit(frame,f.world,u,Arena::Pier,0,true,Doctrine::Union);
    f.validate(frame);
    // The last roof part is the recoiling tube, in local barrel coordinates.
    const auto [start,count]=frame.draws.back().mesh;
    auto point=[&](size_t i) {return f.world.mesh.vertices[f.world.mesh.indices[i]].position;};
    bool lip=false;
    for(size_t i=start;i<start+count;i+=3) {
        const auto a=point(i),b=point(i+1),c=point(i+2);
        if(std::max({a.z,b.z,c.z})>mech::ShellTip.z+.001f) continue;
        lip=true;
        // A cap triangle spanning the bore covers the axis in projection.
        const float ab=cross(a,b).z,bc=cross(b,c).z,ca=cross(c,a).z;
        check(std::min({ab,bc,ca})<-.0001f && std::max({ab,bc,ca})>.0001f,
              "Mortar has a cap across the muzzle");
    }
    check(lip,"Mortar lip does not reach ShellTip");
}

void units(const Fixture& f) {
    for (int team=0;team<maxPlayers;++team) for (bool fine:{false,true}) {
        std::set<Parts> variants;
        for(int drive=0;drive<=6;++drive) for(int roof=0;roof<=5;++roof)
        for(int hull:{0,1}) for(int left:{0,1}) for(int right:{0,1}) {
            const Design design{drive,hull,left,right,roof};
            if(!validDesign(design)) continue;
            auto u=sample(Role::Custom,team,design);
            for(float deployed:{0.f,.85f,1.f}) {
                if(deployed && !canEntrench(u)) break;
                u.deployment=deployed;
                if(deployed) u.velocity={};
                Frame frame;
                f.models.drawUnit(frame,f.world,u,Arena::Jungle,1.3f,fine);
                for(const auto& part:frame.draws)
                    check(part.params.z==team,"Workshop parts lost their owner");
                auto parts=f.validate(frame);
                if(!deployed) variants.insert(parts);
            }
        }
        check(variants.size()==288,"Two workshop loadouts resolved to the same parts");
        for(int platform:{1,2}) {
            std::set<Parts> fleet;
            for(int drive:{0,1}) for(int payload=0;payload<(platform==1?5:3);++payload) {
                Unit u=sample(platform==1?Role::Gunboat:Role::Helicopter,team);
                u.design={drive,0,payload,0,0,false,platform};
                u.bombs=3;
                Frame frame;
                f.models.drawUnit(frame,f.world,u,Arena::Jungle,1.3f,fine);
                fleet.insert(f.validate(frame));
            }
            check(fleet.size()==(platform==1?10u:6u),"Missing platform or payload geometry");
        }
        std::set<Parts> loads;
        for(int rich:{0,60,cargoCapacity}) {
            Unit u=sample(Role::Harvester,team);
            u.richCargo=rich;
            Frame frame;
            f.models.drawUnit(frame,f.world,u,Arena::Jungle,1.3f,fine);
            loads.insert(f.validate(frame));
        }
        check(loads.size()==3,"Missing mixed, rich or normal cargo");
        std::set<Parts> roles;
        for (int i=0;i<int(Role::Custom);i++) {
            Frame frame;
            f.models.drawUnit(frame,f.world,sample(Role(i),team),Arena::Jungle,1.3f,fine);
            roles.insert(f.validate(frame));
        }
        check(roles.size()==int(Role::Custom),"Two preset roles resolved to the same parts");
    }
}

bool painted(const MeshData& mesh, MeshRange range) {
    for (uint32_t i=0;i<range.indexCount;++i) {
        const auto index=mesh.indices.at(range.firstIndex+i);
        if(mesh.vertices.at(index).color.a==art::Hull) return true;
    }
    return false;
}

void liveries(const Fixture& f) {
    Battle b;
    b.settings.players=maxPlayers;
    Frame original;
    f.models.setColors(original,b);
    for(int id=0;id<maxPlayers;++id) {
        const auto& paint=original.scene.paint[id];
        for(int prev=0;prev<id;++prev) {
            const auto& other=original.scene.paint[prev];
            check(length(paint.hull.xyz()-other.hull.xyz())>.1f,"Duplicate player paint");
            check(length(paint.lamp.xyz()-other.lamp.xyz())>.1f,"Duplicate ring color");
        }
    }
    const auto& mesh=f.world.mesh;
    for(int id:{0,maxPlayers-1}) for(int role=0;role<int(Role::Custom);++role) {
        Frame frame;
        f.models.drawUnit(frame,f.world,sample(Role(role),id),Arena::Pier,0);
        bool found=false;
        for(const auto& part:frame.draws)
            if(painted(mesh,part.mesh)) { found=true; break; }
        check(found,"Unit has no paintable hull");
    }
    std::reverse(b.settings.colors.begin(),b.settings.colors.end());
    auto& plant=b.buildings.emplace_back();
    plant.team=maxPlayers-1;
    plant.type=Structure::Power;
    plant.progress=1;
    plant.disabled=true;
    b.relays[0].owner=plant.team;
    b.relays[1].owner=-1;
    Frame frame;
    f.models.draw(frame,f.world,b,Camera{});
    f.validate(frame);
    for(int id=0;id<maxPlayers;++id)
        check(length(frame.scene.paint[id].hull.xyz()-original.scene.paint[maxPlayers-1-id].hull.xyz())==0,
              "Changing player colors failed to update scene paint");
    check(frame.draws.size()>=2+2*drillCount,"Missing plant or drill assembly");
    const size_t drills=frame.draws.size()-2*drillCount;
    check(painted(mesh,frame.draws[0].mesh),"Power plant has no owner paint");
    for(size_t i=0;i<drills;++i)
        check(frame.draws[i].params.z==plant.team && frame.draws[i].params.w<0,"Power-down state lost");
    check(painted(mesh,frame.draws[drills].mesh) && frame.draws[drills].params.z==plant.team,"Drill ignored owner");
    check(!painted(mesh,frame.draws[drills+2].mesh) && frame.draws[drills+2].params.z<0,"Neutral drill took player paint");
}

void machinery(const Fixture& f) {
    auto show=[&](const Unit& u,float t=1.f) {
        Frame frame;
        f.models.drawUnit(frame,f.world,u,Arena::Pier,t);
        f.validate(frame);
        return frame.draws;
    };
    for(auto role:{Role::Brawler,Role::Harvester,Role::Gunboat,Role::Helicopter,Role::RepairTruck,
                   Role::GunnerBot,Role::FlameBot,Role::LaserBot,Role::Tank,Role::Bastion}) {
        auto machine=sample(role,0);
        machine.pos.y=6.75f;
        machine.id=15;
        machine.maxHp=800;
        machine.hp=399;
        const auto worn=show(machine);
        machine.hp=30;
        const auto critical=show(machine);
        machine.hp=400;
        const auto repaired=show(machine);
        check(!worn.empty() && worn.size()==critical.size() && worn.size()==repaired.size(),
              "Wear changed assembly visibility");
        for(size_t i=0;i<worn.size();++i) {
            const float intact=repaired[i].params.w;
            const auto travel=mobility(machine);
            const int datum=travel==Mobility::Air?255:travel==Mobility::Water?254:27;
            check(int(intact)==4+15*256+datum,"Articulated parts lost their common finish");
            check(intact==std::floor(intact) && intact<worn[i].params.w &&
                  worn[i].params.w<critical[i].params.w && critical[i].params.w<intact+.5f,
                  "Health did not change surface wear independently of the paint mode");
        }
        machine.id=11;
        check(show(machine).front().params.w!=repaired.front().params.w,"Identical paint damage on all units");
    }
    for(const auto& part:show(sample(Role::Medic,0)))
        check(part.params.w==0,"Vehicle weathering on clothing");
    for(int team:{0,1}) {
        std::set<Parts> carriers;
        for(int drive=0;drive<4;drive++) for(int heavy:{0,1}) {
            auto truck=sample(Role::Harvester,team);
            truck.pos={};
            truck.baseYaw=0;
            truck.design={drive,heavy,0,0,0,true};
            truck.extraction=1;
            truck.cargo=0;
            const auto empty=show(truck);
            Parts ids;
            for (const auto& d:empty) ids.push_back(d.mesh.firstIndex);
            carriers.insert(ids);
            const auto& drum=empty.back();
            Aabb drumBox;
            for(uint32_t j=0;j<drum.mesh.indexCount;j++) {
                const auto ix=f.world.mesh.indices[drum.mesh.firstIndex+j];
                drumBox.add(transformPoint(drum.model,f.world.mesh.vertices[ix].position));
            }
            check(drumBox.extent().x>4.1f && drumBox.lo.y<.34f && drumBox.lo.y>-.1f,
                  "Collector fails to sweep the ground");
            const auto moving=show(truck,1.2f);
            check(length(moving.back().model.col[1].xyz()-drum.model.col[1].xyz())>.5f,
                  "Collector does not rotate during extraction");
            truck.cargo=cargoCapacity/2;
            const auto half=show(truck);
            truck.cargo=cargoCapacity;
            const auto full=show(truck);
            check(half.size()==empty.size()+1 && full.size()==half.size() &&
                  half.back().mesh.firstIndex==full.back().mesh.firstIndex &&
                  length(half.back().model.col[1].xyz()*2.f-full.back().model.col[1].xyz())<.001f,
                  "Hopper level does not reflect cargo");
        }
        check(carriers.size()==8,"Missing industrial carrier or heavy armor variant");
        auto service=sample(Role::RepairTruck,team);
        service.pos={};
        service.yaw=service.baseYaw=0;
        const auto stowed=show(service);
        service.servicing=true;
        const auto working=show(service);
        const auto tip=transformPoint(working.back().model,{0,-3,0});
        check(stowed.back().model.col[3].z>3 && tip.z< -6 && std::abs(tip.y-5)<.44f,
              "Repair crane cannot reach the work point");
        const auto drone=show(sample(Role::Helicopter,team));
        check(std::count_if(drone.begin(),drone.end(),[](auto& d){return !d.shadow;})==4,
              "Quad aircraft lost a rotor");
        auto tank=sample(Role::FlameTank,team);
        const auto flame=show(tank);
        const auto aim=[](const Unit& u) {
            return Vec3{std::sin(u.yaw)*std::cos(u.pitch),std::sin(u.pitch),-std::cos(u.yaw)*std::cos(u.pitch)};
        };
        check(length(transformPoint(flame.back().model,{0,0,-6.8f})-centerOfUnit(tank)-aim(tank)*6.8f)<.001f,
              "Flame jet detached from nozzle");
        for(auto role:{Role::GunnerBot,Role::FlameBot,Role::LaserBot}) {
            auto bot=sample(role,team);
            bot.velocity={};bot.recoil=0;
            const auto links=show(bot);
            check(links.size()==6,"Robot needs a torso, weapon and four leg segments");
            const auto& gun=links[1];
            const auto direction=aim(bot);
            const auto muzzle=bot.pos+art::up*2.8f+direction*2.4f;
            float reach=-1;
            for(uint32_t j=0;j<gun.mesh.indexCount;++j) {
                const auto ix=f.world.mesh.indices[gun.mesh.firstIndex+j];
                const auto p=transformPoint(gun.model,f.world.mesh.vertices[ix].position);
                reach=std::max(reach,dot(p-muzzle,direction));
            }
            check(std::abs(reach)<.02f && length(transformPoint(gun.model,{0,0,-2.4f})-muzzle)<.001f,
                  "Robot weapon and projectile origin disagree");
        }
    }
}

void debris(const Fixture& f) {
    Battle b;
    b.settings.players=maxPlayers;
    Camera camera;
    camera.focus={};
    const auto at=[&](const Effect& wreck) {
        Frame frame;
        b.effects={wreck};
        f.models.draw(frame,f.world,b,camera);
        f.validate(frame);
        return frame.draws;
    };
    for(int team=0;team<maxPlayers;++team) {
        for(int i=0;i<int(Structure::Count);i++) {
            Effect wreck{Fx::Wreck,{},{},team,.19f,2.45f};
            wreck.structure=Structure(i);
            check(at(wreck).size()==drillCount*2,"Unbuilt structure produced a full wreck");
            wreck.phase=1;
            check(at(wreck).size()>drillCount*2+1,"Missing structural debris");
        }
        for(int i=0;i<=int(Role::Custom);i++) {
            Effect wreck{Fx::Wreck,{},{},team,0,1.85f,Role(i)};
            wreck.design=spec(wreck.role).design;
            const auto initial=at(wreck);
            wreck.age=.6f;
            const auto burst=at(wreck);
            const auto frozen=at(wreck);
            if (humanInfantry(wreck.role)) continue;
            if (robotInfantry(wreck.role)) {
                check(!wreck.fallenSoldier() && burst.size()==drillCount*2+6,
                      "Robot did not split into mechanical parts");
                wreck.age=3.f;
                const auto settled=at(wreck);
                check(settled.size()==burst.size(),"Robot parts vanished before settling");
                wreck.age=wreck.restLifetime()-.5f;
                const auto fading=at(wreck);
                check(fading.size()==settled.size(),"Robot parts disappeared before fading");
                for(size_t j=drillCount*2;j<settled.size();j++)
                    check(fading[j].params.y<0 && length(fading[j].model.col[3].xyz()-
                          settled[j].model.col[3].xyz())<.001f,"Fading parts must remain still");
                wreck.age=wreck.restLifetime();
                check(at(wreck).size()==drillCount*2,"Expired robot still visible");
            }
            check(burst.size()>drillCount*2+1 && frozen.size()==burst.size() && initial.size()==burst.size(),
                  "Missing vehicle debris");
            for(size_t j=drillCount*2;j<burst.size();j++)
                check(length(frozen[j].model.col[3].xyz()-burst[j].model.col[3].xyz())<.001f,
                      "Paused fragments moved");
            if (wreck.role==Role::Brawler) {
                std::size_t links=0;
                for(size_t j=drillCount*2;j<burst.size();j++)
                    if (length(burst[j].model.col[3].xyz()-initial[j].model.col[3].xyz())>1) ++links;
                check(links>=10,"Titan did not separate into articulated links");
            }
        }
    }
}

void structures(const Fixture& f) {
    Battle b;
    b.settings.players=maxPlayers;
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
        const Vec3 p=onGround(b.arena,{float(i%10-5)*14,0,float(i/10-1)*25});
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
        for (int team=0;team<maxPlayers;++team) {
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
        std::vector<uint32_t> ore;
        for(const auto& d:frame.draws) if (d.params.x==5) {
            ore.push_back(d.mesh.indexCount);
            for(uint32_t j=0;j<d.mesh.indexCount;j++) {
                const auto ix=f.world.mesh.indices[d.mesh.firstIndex+j];
                check(f.world.mesh.vertices[ix].position.y<3.f,"Ore hides a soldier");
            }
        }
        check(ore.size()==3 && ore[0]<ore[1] && ore[1]<ore[2],
              "Mineral cell does not visibly deplete");
    }
}

void productionModels(const Fixture& f) {
    Battle b;
    auto& site=b.buildings.emplace_back();
    auto draw=[&] {
        Frame frame;
        f.models.draw(frame,f.world,b,Camera{});
        f.validate(frame);
        check(frame.draws.size()>2*drillCount,"Production site was culled");
        frame.draws.resize(frame.draws.size()-2*drillCount);
        return frame.draws;
    };
    constexpr Doctrine sides[]{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan};
    for(auto type:{Structure::HQ,Structure::Factory,Structure::Refinery}) {
        std::set<unsigned> kits;
        for(auto side:sides) {
            b.settings.doctrine[0]=side;
            site.type=type;
            site.progress=1;
            Frame ghost;
            f.models.preview(ghost,type,{},true,0,side);
            f.validate(ghost);
            const auto idle=draw();
            check(idle.size()==ghost.draws.size() && idle.size()>=2,"Missing faction equipment");
            for(size_t i=0;i<idle.size();++i)
                check(idle[i].mesh.firstIndex==ghost.draws[i].mesh.firstIndex &&
                      !ghost.draws[i].shadow,"Placement preview lacks the site's fittings");
            const auto kit=idle[1].mesh;
            check(kits.insert(kit.firstIndex).second,"Generic production silhouette");
            check(kit.indexCount<3*6000,"Site overlay exceeds its triangle budget");
            for(unsigned j=0;j<kit.indexCount;++j) {
                const auto p=f.world.mesh.vertices[f.world.mesh.indices[kit.firstIndex+j]].position;
                check(std::max(std::abs(p.x),std::abs(p.z))<=buildCell*1.5f,"Equipment outside 3x3 pad");
            }
            site.progress=.25f;
            const auto early=draw();
            site.progress=.54f;
            const auto late=draw();
            check(early.size()==idle.size()+2 && late.size()==early.size(),"Missing gantry or scaffold");
            const auto step=late[1].model.col[3].xyz()-early[1].model.col[3].xyz();
            check(step.y>3 && std::abs(step.z)>1,"Construction bridge did not travel on its rails");
            site.progress=1;
            if(type==Structure::Factory) {
                auto& job=site.queue.emplace_back();
                job.progress=.15f;
                const auto a=draw();
                job.progress=.8f;
                const auto z=draw();
                check(a.size()==idle.size()+1 && a.size()==z.size(),"Tool should only appear on an active line");
                check(z[z.size()-2].model.col[3].x-a[a.size()-2].model.col[3].x>6,
                      "Production slide ignores job progress");
                site.queue.clear();
            }
            if(type==Structure::Refinery) {
                b.time=.62f;
                const auto spinning=draw();
                site.disabled=true;
                const auto stopped=draw();
                check(length(spinning.back().model.col[0].xyz()-stopped.back().model.col[0].xyz())>.5f,
                      "Refinery impeller ignored power");
                site.disabled=false;
                b.time=0;
            }
        }
    }
    std::set<unsigned> tracks;
    for(auto side:sides) {
        Frame tank;
        f.models.drawUnit(tank,f.world,sample(Role::Tank,0),b.arena,0,true,side);
        check(tracks.insert(f.validate(tank).back()).second,"Missing faction-specific track detail");
    }
}

void bunkers(const Fixture& f) {
    const auto limits=[&](const Draw& draw) {
        Aabb bounds;
        const auto& mesh=f.world.mesh;
        for(unsigned j=0;j<draw.mesh.indexCount;++j) {
            const auto v=mesh.indices[draw.mesh.firstIndex+j];
            bounds.add(transformPoint(draw.model,mesh.vertices[v].position));
        }
        return bounds;
    };
    for(auto type:{Structure::Bunker,Structure::FieldBunker,Structure::SteelBunker,Structure::SandbagBunker}) {
        Frame site;
        f.models.preview(site,type,{},true);
        f.validate(site);
        const float h=.5f*buildCell*footprint(type);
        for(const auto& part:site.draws) {
            const auto box=limits(part);
            check(box.lo.x>=-h && box.hi.x<=h && box.lo.z>=-h && box.hi.z<=h,
                  "Bunker projects into the neighboring cell");
            check(box.hi.y<=2*spec(type).half.y,"Bunker roof above collision volume");
        }
        if(type!=Structure::FieldBunker) continue;
        auto u=sample(Role::BunkerTruck,0);
        u.pos={};
        u.baseYaw=0;
        Frame truck;
        f.models.drawUnit(truck,f.world,u,Arena::Pier,0);
        f.validate(truck);
        const auto& packed=truck.draws.back();
        check(site.draws.size()==2 && site.draws.back().mesh.firstIndex==packed.mesh.firstIndex &&
              painted(f.world.mesh,packed.mesh),"Field bunker lost its painted truck module");
        const auto box=limits(packed);
        check(std::abs(box.lo.y-4.03f)<.1f && box.lo.z>=-1.2f && box.hi.z<4.4f,
              "Folded firing cell misses the truck bed");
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

void defenses(const Fixture& f) {
    Battle b;
    auto& site=b.buildings.emplace_back();
    site.progress=1;
    site.pos={31,2,9};
    b.demand[0]=b.demand[1]=20;
    b.power[0]=20;
    b.power[1]=19;
    for (Structure type:{Structure::Turret,Structure::Cannon,Structure::Missile,Structure::FlameTurret,
                        Structure::RotaryBattery,Structure::Flak,Structure::LaserTower})
    for (int team:{0,1}) for (float pitch:{-.31f,.42f,1.14f}) {
        site.type=type;
        site.team=team;
        site.yaw=team?-.74f:2.24f;
        site.pitch=pitch;
        const Vec3 direction{std::sin(site.yaw)*std::cos(pitch),std::sin(pitch),
                             -std::cos(site.yaw)*std::cos(pitch)};
        Vec3 ready{};
        for (float recoil:{0.f,1.f}) {
            site.recoil=recoil;
            Frame frame;
            f.models.draw(frame,f.world,b,Camera{});
            f.validate(frame);
            for(int i=0;i<3;i++)
                check((frame.draws.at(i).params.w<0)==(team==1),"Defense lighting ignores the owner's grid");
            const auto& gun=frame.draws.at(2);
            check(length(transformVector(gun.model,{0,0,-1})-direction)<.001f,
                  "Defense barrel missed its aim direction");
            const Vec3 muzzle=batteryMuzzle(site,17);
            // The simulation's emission point must sit inside the visible muzzle ring.
            int rim=0;
            for (unsigned j=0;j<gun.mesh.indexCount;++j) {
                const auto ix=f.world.mesh.indices[gun.mesh.firstIndex+j];
                const Vec3 delta=transformPoint(gun.model,f.world.mesh.vertices[ix].position)-muzzle;
                if (std::abs(dot(delta,direction))<.001f && length(delta)<.5f) ++rim;
            }
            check(rim>=8,"Shot origin detached from barrel");
            if (!recoil) ready=muzzle;
            else check(dot(ready-muzzle,direction)>.1f,"Missing defense recoil");
        }
    }
}

void cutter(const Fixture& f) {
    auto boat=sample(Role::Gunboat,5);
    boat.pos={4,0,7};
    boat.id=63;
    for (float time:{0.f,1.f,1.7f}) for (float recoil:{0.f,.48f,1.f}) {
        boat.recoil=recoil;
        Frame frame;
        f.models.drawUnit(frame,f.world,boat,Arena::Pier,time);
        f.validate(frame);
        check(frame.draws.size()==4,"Gunboat lost a moving part");
        const auto& barrels=frame.draws[2];
        const auto muzzle=gunboatMuzzle(boat,time);
        int rim=0;
        for(unsigned j=0;j<barrels.mesh.indexCount;++j) {
            const auto v=f.world.mesh.indices[barrels.mesh.firstIndex+j];
            const Vec3 delta=transformPoint(barrels.model,f.world.mesh.vertices[v].position)-muzzle;
            if(length(delta)<.3f && std::abs(dot(delta,barrels.model.col[2].xyz()))<.001f) ++rim;
        }
        check(rim>=10,"Gunboat shot origin detached from recoil pose");
    }
}

void visibility(const Fixture& f) {
    Battle b;
    Camera camera;
    const Vec3 far=camera.right()*530.f;
    auto& site=b.buildings.emplace_back();
    site.type=Structure::Factory;
    site.progress=1;
    for(auto& relay:b.relays) relay.pos=far;
    site.pos=far;
    Frame away;
    f.models.draw(away,f.world,b,camera);
    check(away.draws.empty(),"Offscreen buildings or drills submitted");
    camera.focus=far;
    Frame visible;
    f.models.draw(visible,f.world,b,camera);
    check(visible.draws.size()>2*drillCount,"Camera recenter skipped visible structures");
}

void editedSuspension(const Fixture& f) {
    // The stock pier is flat. A painted slope rises from left to right,
    // with level ground along the vehicle's longitudinal axis.
    auto layer=std::make_unique<titan::TerrainLayer>(Arena::Pier);
    constexpr int mid=titan::Terrain::cells/2;
    for(int z=-3;z<=3;++z) for(int x=-3;x<=3;++x)
        layer->mesh.grid[mid+z][mid+x]=8.f+.75f*x;
    const titan::Ground ground{Arena::Pier,layer.get()};
    const auto normal=groundNormal(ground,{});
    check(normal.x<-.1f,"suspension fixture must have a slope");
    for(auto role:{Role::Tank,Role::Minelayer,Role::Crawler,Role::APC,Role::Bastion}) {
        auto u=sample(role,0);
        u.pos=onGround(ground,{});
        u.baseYaw=u.phase=u.recoil=0;
        u.velocity={0,0,9};
        const auto pose=[&] {
            Frame frame;
            f.models.drawUnit(frame,f.world,u,ground,0);
            f.validate(frame);
            return frame.draws;
        };
        const auto neutral=pose();
        const auto& chassis=neutral.front().model;
        check(length(normalize(chassis.col[1].xyz())-normal)<.001f &&
              length(chassis.col[3].xyz()-u.pos)<.001f,"chassis ignored edited slope");
        if(role==Role::APC || role==Role::Bastion) continue;
        check(neutral.size()>=4 && length(neutral[1].model.col[3].xyz()-u.pos)<.001f,
              "field tank suspension sampled stock terrain");
        u.recoil=1;
        const auto fired=pose();
        check(length(fired.front().model.col[3].xyz()-u.pos)<.001f &&
              length(fired[1].model.col[3].xyz()-u.pos)>.07f,
              "recoil must move the hull independently of the tracks");
        if(role!=Role::Crawler)
            check(length(fired.back().model.col[3].xyz()-u.pos)<.001f,"track fittings moved with the hull");
    }
}

void editedStreets() {
    auto map=stockMap(Arena::Pier);
    const auto stock=titan::streetPlan(map.arena);
    const auto place=[&](TerrainTool tool,titan::StreetKind kind) {
        for(size_t i=0;i<stock.size();++i)
            if(stock[i].kind==kind && map.paint(tool,stock[i].pos)) return i;
        throw std::runtime_error("No editable utility span");
    };
    const auto raised=place(TerrainTool::Raise,titan::StreetKind::Pole);
    const auto wet=place(TerrainTool::Water,titan::StreetKind::Pole);
    const auto road=place(TerrainTool::Road,titan::StreetKind::Light);
    Battle b;
    b.reset(map.arena,{},&map);
    check(b.street.size()==stock.size(),"Edits changed street target count");
    for(size_t i=0;i<stock.size();++i) {
        const auto& p=b.street[i].prop;
        check(p.kind==stock[i].kind && p.pos.x==stock[i].pos.x && p.pos.z==stock[i].pos.z &&
              p.cableTo==stock[i].cableTo,"Edits shifted street target IDs");
        check(p.pos.y==groundHeight(b.ground(),p.pos),"Street object ignores edited ground");
    }
    check(b.street[raised].prop.pos.y>1 && !b.street[raised].prop.omitted,"Pole did not follow raised terrain");
    check(!b.streetLightOn(int(road)) && !b.streetLightOn(int(wet/5)*5+3),"Missing utility still lights street");
    for(auto i:{wet,road}) {
        auto& s=b.street[i];
        check(s.prop.omitted && s.knownGone && !s.hp,"Street object intersects painted road or pond");
        // Simulate the old archive state, with a live target in an edited cell.
        s.hp=s.prop.durability();
        s.knownGone=false;
    }
    Battle restored;
    SectorMap chart;
    check(archive::decode(archive::encode(b,map),restored,chart) && restored.street.size()==stock.size(),
          "Cannot restore custom street slots");
    check(!restored.street[wet].hp && restored.street[road].knownGone &&
          restored.street[raised].prop.pos==b.street[raised].prop.pos,"Restored street lost terrain edits");
}

void fairground(const Fixture& f) {
    WorldData park;
    auto& w=park.wheel;
    w.radius=12;
    w.axle=art::T({-311,15,110})*art::ry(.31f);
    w.rim={31,6};
    w.car={37,6};
    Camera camera;
    camera.focus=w.axle.col[3].xyz();
    Battle b;
    b.arena=Arena::Pripyat;
    b.weather.wind={6,0,-1};
    Vec3 previous{};
    for(int second:{0,5,39}) {
        b.time=float(second);
        Frame frame;
        f.models.draw(frame,park,b,camera);
        int cars=0;
        for(const auto& part:frame.draws) if(part.mesh.firstIndex==w.car.firstIndex) {
            const auto pin=part.model.col[3].xyz();
            check(std::abs(length(pin-camera.focus)-w.radius)<.001f,"floating wheel basket");
            check(part.model.col[1].y>.96f,"inverted basket");
            if(!cars++) {
                if(second) check(length(previous-pin)>1.f,"frozen fairground wheel");
                previous=pin;
            }
        }
        check(cars==FerrisWheel::seats-2,"abandoned wheel lost its damaged silhouette");
    }
}

void largeArmy(const Fixture& f) {
    Battle b;
    Camera camera;
    camera.focus={};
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
    malformedLofts();
    scaledNormals();
    Fixture f;
    mortarMuzzle(f);
    liveries(f);
    structures(f);
    productionModels(f);
    bunkers(f);
    defenses(f);
    machinery(f);
    cutter(f);
    // Match the desktop client's post-upload lifetime.
    f.world.mesh={};
    units(f);
    debris(f);
    visibility(f);
    shipyardFacing(f);
    editedSuspension(f);
    editedStreets();
    fairground(f);
    largeArmy(f);
    std::cout << "Structures, debris, vehicles and 288 combat designs passed for all eight player slots.\n";
} catch (const std::exception& e) {
    std::cerr << "Model check failed: " << e.what() << '\n';
    return 1;
}
