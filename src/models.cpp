#include "models.hpp"

#include "core/random.hpp"
#include "mech/skeleton.hpp"

namespace tc {
namespace {
using namespace art;

// Octagonal stations give the boat and aircraft shells a narrow nose and
// stepped sill while keeping the top and bottom facets horizontal.
struct Station { float y, z, beam, length; };
void shell(Kit& b, Color finish, std::initializer_list<Station> stations) {
    std::vector<std::vector<Vec3>> rings;
    for (auto s:stations) {
        auto& ring=rings.emplace_back();
        constexpr Vec2 rim[]{{-.61f,-1},{-1,-.54f},{-1,.72f},{-.71f,1},
                             {.71f,1},{1,.72f},{1,-.54f},{.61f,-1}};
        for (auto p:rim) ring.push_back({p.x*s.beam,s.y,s.z+p.y*s.length});
    }
    b.color=finish;
    b.loft(rings,true,true,.49f);
}

MeshRange tire(WorldData& world, int team) {
    Kit b(team);
    b.pipe(black,-right*.61f,right*.61f,1.17f,18);
    for (int i=0;i<16;++i) b.at(rx(i*pi/8),[&]{
        b.plate(metal({.036f,.045f,.059f}),{0,1.156f,0},{.63f,.088f,.149f});
    });
    for (float s:sides) {
        b.pipe(steel,right*(s*.59f),right*(s*.69f),.86f,14);
        b.pipe(navy,right*(s*.69f),right*(s*.73f),.66f,14);
        b.pipe(b.paint.hull,right*(s*.73f),right*(s*.84f),.46f,8);
        b.pipe(silver,right*(s*.84f),right*(s*.88f),.2f,6);
        for (int i=0;i<6;i++) {
            Vec3 p{s*.744f,.55f*std::sin(i*pi/3),.55f*std::cos(i*pi/3)};
            b.plate(hazard,p,{.021f,.064f,.065f});
        }
    }
    return b.appendTo(world);
}

// The wheel and lift carriers share Titan's 3.15 m slew-bearing datum.
MeshRange roadChassis(WorldData& world, int team) {
    Kit b(team);
    shell(b,navy,{{.74f,.17f,2.18f,3.54f},{1.37f,0,2.67f,4.14f},{2.54f,0,2.77f,4.16f},
                  {3.17f,.17f,2.46f,3.69f}});
    b.turntable(steel,3.12f,3.41f,2.06f,1.93f);
    for (float z:{-2.74f,0.f,2.74f}) {
        b.pipe(steel,{-3.22f,1.25f,z},{3.22f,1.25f,z},.37f);
    }
    for (float s:sides) {
        b.plate(b.paint.hull,{s*3.13f,2.88f,0},{.98f,.38f,4.11f},.23f);
        b.plate(b.paint.stripe,{s*3.55f,3.27f,0},{.13f,.043f,3.78f});
        for (float e:sides) {
            b.plate(steel,{s*1.72f,2.15f,e*3.96f},{.85f,.41f,.25f},.11f);
            b.plate(b.paint.lamp,{s*1.72f,2.17f,e*4.22f},{.63f,.19f,.04f});
        }
    }
    return b.appendTo(world);
}

Assembly hovercraft(WorldData& world, int team) {
    Kit b(team), jets(team);
    shell(b,navy,{{1.55f,0,1.73f,2.64f},{2.09f,0,3.26f,3.72f},
                  {2.56f,.06f,3.3f,3.74f},{3.14f,.09f,2.47f,3.37f}});
    for (float s:sides) for (float end:sides) {
        const Vec3 p{s*3.28f,0,2.67f*end};
        b.pipe(steel,{s*1.62f,2.39f,1.45f*end},p+up*2.35f,.48f);
        b.at(T(p),[&]{
            b.turntable(navy,1.09f,1.72f,1.09f,1.54f);
            b.turntable(b.paint.lamp,1.72f,1.97f,1.54f,1.54f);
            b.turntable(b.paint.hull,1.97f,2.89f,1.54f,1.51f);
            b.turntable(b.paint.stripe,2.89f,3.24f,1.52f,1.39f);
            b.turntable(black,3.24f,3.32f,1.12f,1.12f);
            b.turntable(b.paint.lamp,3.32f,3.41f,.39f,.35f);
            for (float x:{-.7f,-.35f,0.f,.35f,.7f})
                b.plate(steel,{x,3.36f,0},{.061f,.036f,std::sqrt(1.23f-x*x)});
        });
        jets.stack(b.paint.lamp,p+up*.22f,.95f,.41f,.91f);
        jets.stack(ivory,p+up*.04f,.59f,.27f,.39f);
    }
    return {b.appendTo(world),jets.appendTo(world)};
}

MeshRange heavyArmor(WorldData& world, int team) {
    Kit b(team);
    // Stand-off protection is attached to the chest, not to the swinging
    // gun mounts. The optics and the centreline howitzer stay uncovered.
    for (float s:sides) {
        b.at(T({s*2.66f,3.15f,-.08f})*rz(-s*.15f),[&]{
            b.plate(navy,{0,-.17f,0},{1.08f,.51f,2.33f},.33f);
            b.plate(b.paint.hull,{0,.17f,0},{1.04f,.48f,2.41f},.29f);
            b.plate(b.paint.stripe,{.14f*s,.65f,-1.34f},{.48f,.039f,.32f});
            for(int j=0;j<4;j++) b.plate(black,{0,.65f,.14f+j*.46f},{.61f,.038f,.12f});
            b.plate(b.paint.lamp,{0,.21f,-2.43f},{.58f,.096f,.041f});
        });
        b.plate(steel,{s*2.51f,.97f,-2.89f},{.73f,.54f,.56f},.18f);
        b.plate(b.paint.hull,{s*2.53f,.97f,-3.43f},{.64f,.39f,.17f},.13f);
    }
    return b.appendTo(world);
}

Assembly infantry(WorldData& world, int team, Role role) {
    Kit b(team), thigh(team);
    const auto [hull,stripe,lamp]=b.paint;
    const bool engineer=role==Role::Engineer, heavy=role==Role::Rocketeer;
    b.plate(black,{0,1.87f,0},{.44f,.24f,.32f},.14f);
    shell(b,hull,{{1.92f,0,.4f,.31f},{2.63f,-.06f,.62f,.44f},{2.94f,-.03f,.59f,.38f},
                  {3.05f,-.02f,.44f,.32f}});
    b.plate(stripe,{0,2.63f,-.49f},{.37f,.14f,.068f},.04f);
    b.plate(steel,{0,2.53f,.46f},{.46f,.58f,.25f},.13f);
    b.plate(black,{0,3.31f,-.04f},{.41f,.38f,.41f},.19f);
    b.plate(lamp,{0,3.34f,-.44f},{.33f,.107f,.06f},.045f);
    b.plate(engineer?hazard:stripe,{0,3.64f,-.07f},{.5f,.27f,.51f},.18f);
    b.plate(engineer?hazard:hull,{0,3.51f,-.26f},{.47f,.08f,.44f},.058f);
    for (float s:sides) {
        const Vec3 shoulder{s*.61f,2.86f,0}, elbow{s*.71f,2.27f,-.26f};
        const Vec3 fist=engineer?Vec3{s*.59f,2.12f,-.79f}:
                        heavy?Vec3{s*.51f,2.72f,-.83f}:Vec3{.26f,2.55f,-.93f+s*.27f};
        b.plate(hull,shoulder,{.25f,.26f,.34f},.13f);
        b.pipe(steel,shoulder,elbow,.156f);
        b.pipe(navy,elbow,fist,.17f);
        b.plate(black,fist,{.18f,.18f,.18f},.09f);
    }
    if (engineer) {
        // Rescue pack, hard hat, oxygen bottles and a luminous welding lance.
        for (float s:sides) b.stack(copper,{s*.33f,2.04f,.74f},1.16f,.22f,.22f);
        b.plate(hazard,{0,2.62f,.86f},{.29f,.31f,.14f},.06f);
        b.pipe(silver,{.58f,2.08f,-.38f},{.58f,2.32f,-1.52f},.13f);
        b.pipe(lamp,{.58f,2.32f,-1.52f},{.58f,2.36f,-1.78f},.083f);
        b.cable(black,{{.36f,2.37f,.71f},{.86f,1.87f,.49f},{.93f,1.82f,-.35f},{.58f,2.08f,-.6f}},.078f);
    } else if (heavy) {
        b.pipe(steel,{.83f,3.16f,.94f},{.83f,3.16f,-1.52f},.34f);
        for (float z:{-.93f,.58f}) b.pipe(hazard,{.83f,3.16f,z},{.83f,3.16f,z+.22f},.36f);
        b.pipe(black,{.83f,3.16f,-1.53f},{.83f,3.16f,-1.71f},.28f);
        for (float x:{-.34f,.14f}) b.stack(navy,{x,2.12f,.64f},1.55f,.21f,.21f);
    } else {
        b.plate(navy,{.26f,2.6f,-.94f},{.17f,.21f,.76f},.07f);
        b.pipe(black,{.26f,2.64f,-1.56f},{.26f,2.64f,-2.17f},.093f);
        b.plate(silver,{.26f,2.89f,-1},{.12f,.1f,.26f},.056f);
        b.plate(black,{.26f,2.29f,-1},{.12f,.21f,.17f});
    }
    // Both legs reuse these meshes. Their pivots are at hip and knee height.
    thigh.plate(navy,{0,-.41f,0},{.219f,.49f,.23f},.12f);
    thigh.plate(hull,{0,-.49f,-.17f},{.228f,.3f,.12f},.07f);
    return {b.appendTo(world),thigh.appendTo(world)};
}

MeshRange boot(WorldData& world,int team) {
    Kit b(team);
    b.plate(black,{0,-.37f,0},{.21f,.47f,.22f},.12f);
    b.plate(steel,{0,-.11f,-.18f},{.23f,.23f,.16f},.11f);
    b.plate(navy,{0,-.78f,-.1f},{.236f,.139f,.39f},.08f);
    return b.appendTo(world);
}

Assembly hauler(WorldData& world, int team) {
    Kit b(team), drum(team);
    b.plate(navy,{0,1.66f,0},{2.87f,.85f,4.27f},.4f);
    b.plate(hazard,{0,2.64f,0},{3.8f,.34f,4.27f},.24f);
    b.plate(b.paint.hull,{0,3.58f,-2.78f},{2.69f,.82f,1.38f},.3f);
    b.plate(black,{0,4.74f,-2.77f},{2.37f,.73f,1.15f},.23f);
    b.plate(b.paint.lamp,{0,4.87f,-3.92f},{1.92f,.27f,.041f});
    b.plate(b.paint.stripe,{0,5.61f,-2.72f},{2.61f,.26f,1.39f},.19f);
    b.plate(steel,{0,3.24f,1.43f},{3.29f,.43f,2.71f});
    b.plate(black,{0,3.66f,1.43f},{2.97f,.11f,2.45f});
    for (float side:sides) {
        b.plate(b.paint.hull,{side*3.13f,4.34f,1.47f},{.26f,1.24f,2.73f},.18f);
        b.plate(hazard,{side*3.13f,5.53f,1.47f},{.31f,.13f,2.74f});
        b.plate(steel,{0,4.32f,1.44f+side*2.55f},{2.92f,1.13f,.225f},.17f);
        b.pipe(copper,{side*3.36f,3.16f,-3.45f},{side*3.36f,1.15f,-4.59f},.23f);
        b.stack(steel,{side*2.98f,3,-2.11f},3.12f,.22f,.21f);
        b.stack(black,{side*2.98f,6.12f,-2.11f},.18f,.29f,.28f);
    }
    drum.pipe(navy,-right*3.39f,right*3.39f,.81f,14);
    for (int i=-4;i<=4;++i) drum.at(T(right*(.72f*i))*rx(.6f*i),[&]{
        drum.plate(hazard,{},{.12f,1.02f,.28f});
        drum.plate(silver,{},{.13f,.25f,1.02f});
    });
    return {b.appendTo(world),drum.appendTo(world)};
}

MeshRange load(WorldData& world,int team) {
    Kit b(team);
    Rng rng(421);
    for (float x : {-2.16f,-1.07f,0.f,1.07f,2.16f})
        for (float z : {-.21f,.83f,1.87f,2.91f}) {
            Vec3 bottom{x,0,z};
            float h=rng.range(1.23f,2.17f);
            b.stack(hazard,bottom,h,.72f,.42f,5);
            b.stack(tinted(Material::Neon,{.58f,.27f,.011f}),bottom+up*h,.61f,.41f,.03f,5);
        }
    return b.appendTo(world);
}

Assembly patrolBoat(WorldData& world, int team) {
    Kit b(team), gun(team);
    const auto [hull,stripe,lamp]=b.paint;
    shell(b,navy,{{-.57f,.45f,1.87f,3.98f},{.93f,-.21f,3.14f,5.08f},{1.46f,-.28f,3.34f,5.38f}});
    shell(b,stripe,{{1.46f,-.28f,3.34f,5.38f},{1.67f,-.31f,3.37f,5.41f}});
    shell(b,hull,{{1.67f,-.31f,3.37f,5.41f},{2.09f,-.36f,3.42f,5.49f}});
    shell(b,steel,{{2.09f,-.36f,3.42f,5.49f},{2.2f,-.36f,3.34f,5.36f}});
    // Paired transom jets, fender rails and port/starboard navigation lights.
    for (float s:sides) {
        b.pipe(black,{s*3.29f,1.25f,-2.94f},{s*3.29f,1.25f,3.18f},.21f);
        b.pipe(steel,{s*1.52f,.62f,4.41f},{s*1.52f,.62f,5.45f},.66f,12);
        b.pipe(black,{s*1.52f,.62f,5.45f},{s*1.52f,.62f,5.51f},.51f,12);
        for(int i=0;i<4;i++) b.stack(navy,{s*3.08f,2.2f,-2.5f+i*1.84f},.57f,.062f,.062f,5);
        b.pipe(silver,{s*3.08f,2.77f,-2.5f},{s*3.08f,2.77f,3.02f},.071f);
        b.stack(tinted(s<0?Material::SignalRed:Material::SignalGreen),{s*2.88f,2.2f,-2.66f},.32f,.22f,.17f);
        b.plate(stripe,{s*2.39f,2.24f,.15f},{.13f,.049f,2.17f});
    }
    shell(b,hull,{{2.18f,1.34f,2.03f,2.17f},{3.29f,1.53f,1.67f,1.82f}});
    shell(b,black,{{3.29f,1.53f,1.67f,1.82f},{4.24f,1.67f,1.47f,1.72f}});
    b.plate(lamp,{0,3.81f,-.18f},{.97f,.18f,.15f});
    b.plate(stripe,{0,4.33f,1.67f},{1.53f,.21f,1.81f},.14f);
    b.pipe(steel,{0,4.5f,2.51f},{0,6.14f,2.51f},.14f);
    b.plate(hull,{0,6.09f,2.51f},{1.09f,.16f,.23f});
    b.stack(lamp,{0,6.24f,2.51f},.34f,.15f,.12f);
    for (float s:sides) {
        b.plate(navy,{s*.89f,4.63f,1.43f},{.38f,.135f,.62f},.07f);
        b.pipe(black,{s*.89f,4.72f,1.71f},{s*.92f,6.15f,1.88f},.055f);
        b.plate(lamp,{s*1.61f,3.77f,1.51f},{.076f,.18f,.89f});
    }
    b.stack(navy,{0,2.18f,-2.55f},.44f,1.18f,1.02f);
    gun.plate(hull,{0,.48f,0},{.97f,.59f,1.02f},.19f);
    for (float s:sides) gun.pipe(steel,{.51f*s,.54f,-.93f},{.51f*s,.54f,-3.47f},.193f);
    return {b.appendTo(world),gun.appendTo(world)};
}

Assembly gunship(WorldData& world,int team) {
    Kit b(team), rotor(team);
    const auto [hull,stripe,lamp]=b.paint;
    shell(b,navy,{{.54f,-.47f,.88f,2.48f},{1.35f,-.81f,1.56f,3.17f}});
    shell(b,hull,{{1.35f,-.81f,1.56f,3.17f},{2.63f,-.91f,1.6f,3.16f},
                  {3.43f,-.17f,1.21f,2.03f}});
    shell(b,black,{{1.83f,-2.78f,1.56f,1.46f},{2.44f,-2.68f,1.49f,1.47f},
                   {3.38f,-1.92f,1.1f,1.07f}});
    b.pipe(silver,{0,1.86f,-4.24f},{0,3.39f,-3.02f},.067f);
    b.plate(lamp,{0,1.64f,-4.09f},{.54f,.087f,.11f});
    b.pipe(hull,{0,2.26f,1.59f},{0,3.17f,6.51f},.41f);
    b.plate(stripe,{0,3.13f,5.14f},{1.52f,.082f,.4f});
    b.at(T({0,3.74f,6.51f})*rx(.49f),[&]{
        b.plate(hull,{},{.14f,1.21f,.54f},.093f);
        b.plate(lamp,{0,1.26f,0},{.12f,.057f,.2f});
    });
    for (float s:sides) {
        b.plate(hull,{s*2.13f,2.04f,-.31f},{1.34f,.13f,.75f},.09f);
        b.pipe(steel,{s*2.73f,1.72f,-1.54f},{s*2.73f,1.72f,.79f},.43f);
        b.pipe(black,{s*2.73f,1.72f,-1.61f},{s*2.73f,1.72f,-1.55f},.39f);
        b.pipe(stripe,{s*1.06f,3.06f,-.72f},{s*1.06f,3.06f,2.25f},.55f);
        b.pipe(navy,{s*1.06f,3.06f,2.25f},{s*1.06f,3.06f,2.51f},.43f);
        for (float z:{-1.42f,1.05f}) b.pipe(steel,{s*.89f,1,z},{s*1.48f,.12f,z},.107f);
        b.cable(black,{{s*1.48f,.43f,-2.44f},{s*1.48f,.12f,-1.94f},{s*1.48f,.12f,1.83f}},.127f);
    }
    b.turntable(steel,3.27f,4.25f,.31f,.24f);
    rotor.turntable(black,-.17f,.19f,.56f,.44f);
    for (int j=0;j<4;++j) rotor.at(ry(j*pi/2),[&]{
        rotor.plate(navy,{3.07f,0,0},{2.85f,.053f,.18f});
        rotor.plate(hazard,{5.69f,.005f,0},{.23f,.063f,.18f});
    });
    return {b.appendTo(world),rotor.appendTo(world)};
}

MeshRange tailRotor(WorldData& world,int team) {
    Kit b(team);
    b.pipe(black,{},right*.44f,.14f);
    for (int i=0;i<3;i++) b.at(rx(i*2*pi/3),[&]{
        b.plate(navy,{.43f,.62f,0},{.063f,.6f,.099f});
        b.plate(hazard,{.43f,1.21f,0},{.067f,.11f,.104f});
    });
    return b.appendTo(world);
}

MeshRange scaffold(WorldData& world,int team) {
    Kit b(team);
    for (float x:sides) for (float z:sides) {
        b.plate(hazard,{x,.5f,z},{.031f,.5f,.031f});
        b.plate(b.paint.lamp,{x,1.02f,z},{.046f,.035f,.046f});
        b.pipe(steel,{x,.06f,z},{-x,.91f,z},.018f);
        b.pipe(steel,{x,.06f,z},{x,.91f,-z},.018f);
    }
    for (float s:sides) {
        b.plate(hazard,{s,1,0},{.029f,.029f,1});
        b.plate(hazard,{0,1,s},{1,.029f,.029f});
    }
    return b.appendTo(world);
}

void emit(Frame& frame, MeshRange range, Mat4 model, Vec4 params, bool shadow=true) {
    if (range.indexCount) frame.draws.push_back({range,model,params,shadow});
}

Mat4 groundFrame(Vec3 p, float yaw, Arena arena) {
    const auto normal=groundNormal(arena,p);
    const auto x=normalize(cross(normal,transformVector(ry(-yaw),back)));
    return Mat4::fromBasis(x,normal,cross(x,normal),p);
}

void axleSet(Frame& frame, MeshRange tireMesh, const Mat4& basis, float phase, Vec4 tint) {
    for (float x:sides) for(float z:{-2.74f,0.f,2.74f})
        emit(frame,tireMesh,basis*T({x*3.23f,1.25f,z})*rx(-phase),tint);
}
} // namespace

void Models::build(WorldData& world) {
    buildRigs(world);
    outpost=art::buildOutpost(world);
    for (int team=0;team<2;++team) {
        auto& f=fleet[team];
        for (int i=0;i<3;i++) f.troops[i]=infantry(world,team,Role(int(Role::Rifleman)+i));
        f.boot=boot(world,team);
        f.tire=tire(world,team);
        f.wheels=roadChassis(world,team);
        const auto lift=hovercraft(world,team);
        f.hover=lift.body;
        f.jets=lift.moving;
        f.armor=heavyArmor(world,team);
        f.truck=hauler(world,team);
        f.cargo=load(world,team);
        f.boat=patrolBoat(world,team);
        f.helicopter=gunship(world,team);
        f.tailRotor=tailRotor(world,team);
        f.scaffold=scaffold(world,team);
    }
}

void Models::drawUnit(Frame& frame, const WorldData& world, const Unit& u,
                      Arena arena, float time, bool fine) const {
    const auto& f=fleet[u.team];
    const Vec4 tint{3,u.hurt,float(u.team),0};
    const float clock=time+.19f*u.id;
    const float gait=smoothstep(.04f,2.f,length(u.velocity));
    if (isVehicle(u.role)) {
        const auto d=u.design;
        const auto kit=u.role==Role::Custom?spec(d).kit:u.kit;
        const auto pose=animateRig(u.team,{u.pos,u.velocity,u.yaw,u.pitch,u.phase,u.recoil,u.hurt,
                                  0,clock,kit,u.heavyRecoil,u.baseYaw,u.elevation,u.recoilRight,arena});
        const auto& model=world.mechs[u.team];
        // Replace the crawler below the slew ring. All turret transforms
        // and weapon sockets remain exactly those used by the simulation.
        const bool wheels=d.drive==0, hover=d.drive==3;
        for (int j=0;j<mech::Count;++j) {
            if (!(pose.visible&(1ull<<j))) continue;
            if ((wheels || hover) && j>=mech::Crawler && j<mech::Chest) continue;
            const auto part=fine?model.parts[j]:model.farParts[j];
            emit(frame,part,pose.parts[j],{1,u.hurt,float(u.team),0});
        }
        if (d.hull) emit(frame,f.armor,pose.parts[mech::Chest],tint);
        if (wheels) {
            const auto& basis=pose.parts[mech::Crawler];
            emit(frame,f.wheels,basis,tint);
            axleSet(frame,f.tire,basis,u.phase*1.05f/1.25f,tint);
        } else if (hover) {
            const auto& basis=pose.parts[mech::Crawler];
            emit(frame,f.hover,basis,tint);
            const float plume=.86f+.12f*std::sin(clock*18.f);
            emit(frame,f.jets,basis*T(up*(1-plume))*Mat4::scale({1,plume,1}),tint,false);
        }
    } else if (u.role==Role::Helicopter) {
        const Mat4 craft=T(u.pos+up*(.29f*std::sin(clock*2.9f)))*ry(-u.yaw)*rx(-gait*.117f);
        emit(frame,f.helicopter.body,craft,tint);
        emit(frame,f.helicopter.moving,craft*T(up*4.31f)*ry(clock*19.7f),tint,false);
        emit(frame,f.tailRotor,craft*T({0,3.54f,6.52f})*rx(-clock*38.f),tint,false);
    } else if (u.role==Role::Gunboat) {
        const auto hull=T(u.pos+up*(.095f*std::sin(clock*2.5f)-.16f))*ry(-u.baseYaw)*
                        rx(.035f*gait+.018f*std::sin(clock*2.15f))*rz(.035f*std::sin(clock*1.73f));
        emit(frame,f.boat.body,hull,tint);
        const auto bearing=transformPoint(hull,{0,2.59f,-2.55f});
        emit(frame,f.boat.moving,T(bearing)*ry(-u.yaw)*rx(u.pitch)*T(back*(u.recoil*.19f)),tint);
    } else if (u.role==Role::Harvester) {
        const auto body=groundFrame(u.pos,u.baseYaw,arena);
        emit(frame,f.truck.body,body,tint);
        axleSet(frame,f.tire,body,u.phase/1.25f,tint);
        const float drill=u.gathering?clock*9.f:-u.phase*.42f;
        emit(frame,f.truck.moving,body*T({0,1.11f,-4.58f})*rx(drill),tint);
        if (u.cargo>0) {
            const float fill=float(u.cargo)/cargoCapacity;
            emit(frame,f.cargo,body*T(up*3.71f)*Mat4::scale({1,fill,1}),tint);
        }
    } else {
        const auto& soldier=f.troops[int(u.role)-int(Role::Rifleman)];
        const float angle=u.phase*(2*pi/3.25f);
        const float stridePhase=gait*std::sin(angle);
        const float sway=.075f*stridePhase;
        // Lower the hip at full extension. The straight supporting leg
        // stays planted while the opposite knee folds during the swing.
        const float extension=.49f*stridePhase;
        const float drop=1.81f*(1.f-std::cos(extension));
        const Vec3 origin=u.pos-up*drop;
        const auto body=T(origin)*ry(-u.yaw)*rz(sway)*T(back*(.13f*u.recoil));
        emit(frame,soldier.body,body,tint);
        for (float side:sides) {
            const float bend=.07f+gait*std::max(0.f,side*std::cos(angle))*.81f;
            const auto hip=T(origin)*ry(-u.baseYaw)*T({side*.251f,1.81f,0})*rx(side*extension+.39f*bend);
            emit(frame,soldier.moving,hip,tint);
            emit(frame,f.boot,hip*T(-up*.9f)*rx(-bend),tint);
        }
    }
}

void Models::draw(Frame& frame, const WorldData& world, const Battle& battle, const Camera& camera) const {
    const float time=battle.time;
    const Frustum frustum=Frustum::fromMatrix(camera.matrix());
    for (const auto& building:battle.buildings) {
        const auto team=building.team;
        const auto& model=outpost.structures[team][int(building.type)];
        const Vec4 tint{3,0,float(team),0};
        const auto h=spec(building.type).half;
        const Vec3 p=building.pos;
        const bool complete=building.progress>=1.f;
        const Mat4 origin=T(p)*ry(building.type==Structure::Shipyard?-building.yaw:team?pi:0.f);
        // As each floor clears the site, the lattice gantry rises with it.
        const Mat4 base=origin*T(-up*((1-building.progress)*1.95f*h.y));
        if (!complete) {
            const float level=std::max(.22f,building.progress);
            emit(frame,fleet[team].scaffold,origin*Mat4::scale({h.x,2*h.y*level,h.z}),tint);
        }
        emit(frame,model.body,base,tint);
        if (!model.moving.indexCount) continue;
        const bool powered=complete && battle.power[team]>=battle.demand[team];
        const float phase=time+building.id*.43f;
        Mat4 motion;
        switch (building.type) {
            case Structure::Power: motion=ry(complete?phase*4.7f:0); break;
            case Structure::Radar: motion=ry(powered?phase*1.34f:0); break;
            case Structure::Factory:
                if (powered && !building.queue.empty()) motion=T(up*(1.72f*std::sin(phase*3.3f)));
                break;
            case Structure::Shipyard:
                if (powered) motion=T(right*(3.52f*std::sin(phase*.82f)));
                break;
            case Structure::Turret: case Structure::Cannon: case Structure::Missile:
                motion=ry((team?pi:0.f)-building.yaw)*T(back*(building.recoil*.41f));
                break;
            default: break;
        }
        emit(frame,model.moving,base*motion,tint);
    }
    for (const auto& r:battle.relays) {
        const auto& drill=outpost.drills[r.owner<0?2:r.owner];
        const auto base=T(r.pos);
        const Vec4 tint{3,0,float(r.owner),0};
        emit(frame,drill.body,base,tint);
        emit(frame,drill.moving,base*ry(time*(r.owner<0?.46f:3.85f)),tint);
    }
    for (const auto& ore:battle.fields) {
        const int level=ore.amount<=0 ? 0 : ore.amount*2<ore.initial ? 1 : 2;
        const auto site=groundFrame(ore.pos,ore.pos.x*.071f,battle.arena);
        emit(frame,outpost.mineral[level],site,{5,0,0,0});
    }
    for (const auto& u:battle.units) {
        // Retain off-screen casters within the longest ground shadow.
        if (!frustum.intersects(u.pos,48.f)) continue;
        drawUnit(frame,world,u,battle.arena,time,camera.ppm()>10 && frustum.intersects(u.pos,18.f));
    }
}

void Models::preview(Frame& frame, Structure type, Vec3 pos, bool valid, float yaw) const {
    if (int(type)<0 || type>=Structure::Count) return;
    const auto& model=outpost.structures[0][int(type)];
    const Vec4 tint{4,valid?1.f:0.f,0,0};
    const Mat4 transform=T(pos)*ry(-yaw);
    emit(frame,model.body,transform,tint,false);
    emit(frame,model.moving,transform,tint,false);
}
} // namespace tc

