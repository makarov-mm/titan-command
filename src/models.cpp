#include "models.hpp"

#include "battery.hpp"
#include "gunboat.hpp"
#include "core/random.hpp"
#include "mech/foundry.hpp"
#include "mech/skeleton.hpp"
#include <bit>

namespace tc {
namespace {
using namespace art;

// Keep the two original rig geometries. Player identity travels separately in
// Draw::params.z so a change of ownership never requires another mesh upload.
constexpr int variant(int owner) { return owner==0 ? 0 : 1; }

// Titan's foundry bakes paint into the vertex buffer. Identify its livery
// once at build time, leaving neutral materials, glass and decals intact.
void tagRigPaint(std::span<Vertex> vertices) {
    const mech::Palette series[]{mech::Palette(false),mech::Palette(true)};
    for (auto& vertex:vertices) {
        auto& c=vertex.color;
        const auto matches=[c](Color pigment) {
            return std::bit_cast<uint32_t>(c)==std::bit_cast<uint32_t>(pigment);
        };
        for (const auto& paint:series) {
            if (matches(paint.shell)) c.a=Hull;
            else if (matches(paint.stripe)) c.a=Stripe;
            else if (matches(paint.power)) c.a=Lamp;
            else if (matches(paint.accent)) c.a=Accent;
            else if (matches(paint.visor)) c.a=Visor;
            else continue;
            break;
        }
    }
}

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

// Skip-welded armour joints. A heat-affected strip sits flush with the
// deck and the individual beads pick up light from either side. Kept in
// the parent mesh so these details never need separate draw calls.
void deckWeld(Kit& b,Vec3 a,Vec3 end) {
    const Vec3 delta=end-a;
    b.pipe(metal({.066f,.047f,.039f}),a,end,.096f,6);
    for(int i=0;i<3;++i) {
        const auto start=a+delta*((i+.075f)/3.f)+up*.072f;
        b.pipe(tinted(Material::GalvanizedSteel,{.39f,.35f,.31f}),start,start+delta*.254f,.061f,5);
    }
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
            deckWeld(b,{s*2.52f,3.22f,e*1.35f},{s*3.81f,3.22f,e*1.35f});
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
    const bool grenadier=role==Role::Grenadier;
    Kit throwingArm(team);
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
        if(grenadier && s>0) continue;
        const Vec3 fist=grenadier?Vec3{-.42f,2.5f,-.76f}:
                        engineer?Vec3{s*.59f,2.12f,-.79f}:
                        heavy?Vec3{s*.51f,2.72f,-.83f}:Vec3{.26f,2.55f,-.93f+s*.27f};
        b.plate(hull,shoulder,{.25f,.26f,.34f},.13f);
        b.pipe(steel,shoulder,elbow,.156f);
        b.pipe(navy,elbow,fist,.17f);
        b.plate(black,fist,{.18f,.18f,.18f},.09f);
    }
    if(grenadier) {
        const auto webbing=metal({.32f,.3f,.145f});
        b.plate(webbing,{0,2.41f,.72f},{.55f,.52f,.32f},.14f);
        b.plate(hazard,{0,3.88f,-.03f},{.39f,.062f,.34f},.057f);
        b.at(T({0,2.43f,-.51f})*rz(.47f),[&]{
            b.plate(black,{},{.56f,.17f,.057f},.04f);
            for(int i=-1;i<=1;++i) {
                const Vec3 base{.31f*i,-.2f,-.085f};
                b.stack(webbing,base,.31f,.127f,.117f,6);
                b.stack(hazard,base+up*.31f,.105f,.122f,.086f,6);
                b.stack(steel,base+up*.417f,.053f,.066f,.066f,6);
            }
        });
        // Shoulder is the local pivot. The hand sweeps over the helmet on release.
        const Vec3 elbow{.37f,-.31f,.32f}, hand{.56f,.33f,.16f};
        throwingArm.plate(hull,{},{.27f,.26f,.32f},.12f);
        throwingArm.pipe(steel,{},elbow,.18f);
        throwingArm.pipe(navy,elbow,hand,.184f);
        throwingArm.plate(black,hand,{.19f,.17f,.21f},.108f);
    } else if(role==Role::Medic) {
        const auto green=tinted(Material::Neon,{.14f,.94f,.43f});
        b.plate(silver,{0,2.52f,.73f},{.67f,.66f,.31f},.12f);
        b.plate(green,{0,2.58f,1.05f},{.47f,.12f,.03f});
        for(float s:sides) b.plate(green,{0,2.58f+s*.295f,1.05f},{.12f,.175f,.03f});
        b.plate(silver,{0,3.8f,-.04f},{.51f,.18f,.51f},.14f);
        b.plate(green,{0,3.99f,-.04f},{.37f,.02f,.11f});
        for(float s:sides) b.plate(green,{0,3.99f,-.04f+s*.24f},{.11f,.02f,.13f});
        b.plate(steel,{.29f,2.38f,-1.16f},{.42f,.37f,.26f},.08f);
        b.plate(green,{.29f,2.43f,-1.44f},{.27f,.096f,.02f});
    } else if (engineer) {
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
    thigh.plate(hull,{0,-.49f,-.185f},{.228f,.3f,.12f},.07f);
    return {b.appendTo(world),thigh.appendTo(world),
            grenadier?throwingArm.appendTo(world):MeshRange{}};
}

MeshRange boot(WorldData& world,int team) {
    Kit b(team);
    b.plate(black,{0,-.37f,0},{.21f,.47f,.22f},.12f);
    b.plate(steel,{0,-.11f,-.18f},{.23f,.23f,.16f},.11f);
    b.plate(navy,{0,-.78f,-.1f},{.236f,.139f,.39f},.08f);
    return b.appendTo(world);
}

// Powered infantry share a compact walking frame. Each leg pivots at the
// hip and knee, so its links can also come apart when the robot is hit.
MeshRange robotThigh(WorldData& world,int team) {
    Kit b(team);
    b.pipe(steel,{-.32f,0,0},{.32f,0,0},.26f);
    b.pipe(black,{0,0,0},{0,-.87f,0},.22f);
    b.plate(b.paint.hull,{0,-.42f,-.15f},{.31f,.34f,.23f},.11f);
    b.pipe(silver,{0,-.22f,.19f},{0,-.82f,.24f},.095f,6);
    return b.appendTo(world);
}

MeshRange robotBoot(WorldData& world,int team) {
    Kit b(team);
    b.pipe(black,{-.34f,0,0},{.34f,0,0},.23f);
    b.pipe(steel,{-.36f,0,0},{.36f,0,0},.13f);
    b.plate(navy,{0,-.36f,0},{.24f,.38f,.25f},.09f);
    b.plate(b.paint.stripe,{0,-.23f,-.23f},{.28f,.29f,.13f},.08f);
    b.plate(black,{0,-.8f,-.12f},{.34f,.11f,.54f},.06f);
    b.plate(b.paint.hull,{0,-.65f,-.32f},{.33f,.14f,.38f},.08f);
    return b.appendTo(world);
}

Assembly infantryRobot(WorldData& world,int team,Role role,MeshRange thigh) {
    Kit b(team), gun(team);
    const auto [hull,stripe,lamp]=b.paint;
    const auto flame=role==Role::FlameBot, laser=role==Role::LaserBot;
    const auto pilot=tinted(Material::Neon,{1,.21f,.018f});
    const auto beam=tinted(Material::Neon,{.08f,1,.91f});

    // A rotating chest, horizontal trunnions and a recessed sensor head.
    b.plate(navy,{0,1.88f,0},{.61f,.23f,.42f},.13f);
    b.turntable(steel,2.06f,2.32f,.46f,.5f,8);
    shell(b,hull,{{2.23f,0,.53f,.45f},{2.92f,0,.82f,.68f},{3.5f,.04f,.71f,.55f}});
    b.pipe(black,{-1.15f,2.8f,0},{1.15f,2.8f,0},.29f);
    b.plate(black,{0,3.71f,-.15f},{.55f,.39f,.55f},.16f);
    b.plate(stripe,{0,4.03f,-.16f},{.57f,.14f,.56f},.095f);
    b.plate(hull,{0,4.16f,-.06f},{.34f,.048f,.38f},.035f);
    if(laser) {
        b.pipe(silver,{0,3.69f,-.65f},{0,3.69f,-.81f},.255f);
        b.pipe(beam,{0,3.69f,-.81f},{0,3.69f,-.86f},.184f);
    } else {
        b.plate(flame?pilot:lamp,{0,3.71f,-.7f},{.42f,.108f,.041f});
    }

    // The entire weapon cradle elevates about the same axis as its arms.
    gun.plate(navy,{0,0,-.96f},{.47f,.4f,.42f},.14f);
    for(float s:sides) {
        gun.pipe(steel,{s*.98f,0,0},{s*.98f,-.4f,-.65f},.2f);
        gun.pipe(hull,{s*.98f,-.4f,-.65f},{s*.4f,-.14f,-1.07f},.235f);
        gun.pipe(black,{s*.81f,-.4f,-.65f},{s*1.24f,-.4f,-.65f},.237f);
        gun.pipe(silver,{s*1.24f,-.4f,-.65f},{s*1.28f,-.4f,-.65f},.13f);
        if(flame) {
            // Twin high-visibility pressure vessels with armored caps.
            const Vec3 tank{s*.84f,2.11f,.63f};
            b.stack(copper,tank,2.03f,.42f,.42f,9);
            for(float y:{.23f,1.69f}) b.stack(black,tank+up*y,.19f,.44f,.44f,9);
            b.stack(hazard,tank+up*2.03f,.26f,.42f,.25f,9);
            b.stack(steel,tank+up*2.29f,.09f,.19f,.19f,8);
            b.plate(hull,{s*1.02f,3.07f,-.22f},{.36f,.42f,.44f},.14f);
            b.cable(black,{tank+up*.18f,{s*1.38f,2.07f,.22f},{s*1.2f,2.32f,-.66f}},.11f);
        } else if(laser) {
            // Swept capacitor fins frame the single optical sensor.
            b.at(T({s*.92f,3.36f,.36f})*rz(-s*.36f)*rx(.34f),[&]{
                shell(b,hull,{{-.81f,0,.25f,.31f},{.42f,0,.35f,.47f},{1.15f,.17f,.19f,.32f}});
                b.plate(beam,{0,.12f,-.456f},{.11f,.39f,.044f});
                b.plate(steel,{0,1.14f,.16f},{.22f,.09f,.34f},.062f);
                b.plate(beam,{0,1.24f,.16f},{.11f,.026f,.21f});
            });
        } else {
            // Broad gun shields and a vented ammunition pack.
            b.plate(hull,{s*1.02f,3.15f,0},{.56f,.55f,.71f},.19f);
            b.plate(stripe,{s*1.06f,3.695f,0},{.21f,.05f,.52f});
            b.plate(lamp,{s*1.02f,3.19f,-.71f},{.36f,.072f,.035f});
            b.plate(navy,{s*.41f,2.95f,.84f},{.4f,.8f,.39f},.11f);
            for(float z:{.68f,.98f}) b.plate(steel,{s*.41f,3.75f,z},{.25f,.024f,.063f});
        }
    }
    if(flame) {
        gun.pipe(steel,{0,0,-1.18f},{0,0,-2.16f},.29f);
        for(float z:{-1.42f,-1.74f}) gun.pipe(hazard,{0,0,z},{0,0,z-.17f},.337f);
        gun.pipe(black,{0,0,-2.03f},{0,0,-2.35f},.45f);
        gun.pipe(pilot,{0,0,-2.35f},{0,0,-2.39f},.31f);
        gun.pipe(black,{0,0,-2.39f},{0,0,-2.4f},.19f);
        gun.pipe(pilot,{0,-.44f,-2.19f},{0,-.44f,-2.39f},.092f);
    } else if(laser) {
        gun.pipe(beam,{0,0,-1.34f},{0,0,-2.4f},.161f);
        for(float s:sides) {
            gun.plate(stripe,{s*.31f,0,-1.76f},{.135f,.32f,.61f},.085f);
            gun.plate(beam,{s*.444f,0,-1.79f},{.025f,.075f,.41f});
        }
    } else {
        gun.pipe(steel,{0,0,-1.1f},{0,0,-1.54f},.47f);
        gun.pipe(navy,{0,0,-2.f},{0,0,-2.22f},.42f);
        for(int i=0;i<6;++i) {
            const float a=2*pi*i/6;
            const Vec3 p{.27f*std::sin(a),.27f*std::cos(a),0};
            gun.pipe(steel,p-back*1.48f,p-back*2.4f,.117f,7);
            gun.pipe(black,p-back*2.4f,p-back*2.41f,.081f,7);
        }
        b.cable(copper,{{.6f,2.45f,.86f},{1.32f,2.04f,.48f},{1.4f,1.99f,-.54f},{1.11f,2.28f,-.72f}},.153f);
    }
    return {b.appendTo(world),thigh,gun.appendTo(world)};
}

// The industrial chassis uses the same 3.15 m deck and tire gauge as the
// combat vehicles. The cab sits ahead of the hopper or crane turntable.
void workCab(Kit& b,int team,bool omitSerial=false) {
    const auto [hull,stripe,lamp]=b.paint;
    b.plate(navy,{0,3.39f,0},{3.59f,.27f,4.24f},.21f);
    shell(b,hull,{{3.46f,-2.61f,3.32f,1.56f},{4.24f,-2.73f,3.43f,1.64f},
                  {4.65f,-2.62f,3.19f,1.55f}});
    shell(b,tinted(Material::WindowGlass),{{4.59f,-2.71f,2.38f,1.41f},{5.84f,-2.42f,2.f,1.14f}});
    b.plate(stripe,{0,5.91f,-2.48f},{2.28f,.18f,1.36f},.14f);
    b.plate(hull,{0,6.1f,-2.43f},{1.82f,.12f,1.17f},.1f);
    b.plate(black,{0,4.06f,-4.32f},{1.22f,.4f,.106f},.08f);
    for(int i=-4;i<=4;++i)
        b.plate(steel,{.251f*i,4.08f,-4.434f},{.048f,.31f,.021f});
    for(float side:sides) {
        b.pipe(navy,{side*1.41f,4.56f,-4.14f},{side*1.19f,5.8f,-3.56f},.095f);
        b.pipe(silver,{side*.27f,4.56f,-4.14f},{side*.24f,5.8f,-3.56f},.053f);
        b.plate(lamp,{side*.66f,4.86f,-4.04f},{.51f,.065f,.058f});
        b.plate(navy,{side*1.82f,4.31f,-4.31f},{.55f,.29f,.19f},.14f);
        for(float offset:{-.22f,.22f})
            b.pipe(tinted(Material::LampCold),{side*1.82f+offset,4.32f,-4.48f},
                   {side*1.82f+offset,4.32f,-4.53f},.14f);
        b.stack(steel,{side*1.97f,6.07f,-2.21f},.15f,.25f,.2f);
        b.stack(tinted(Material::SignalAmber),{side*1.97f,6.22f,-2.21f},.28f,.171f,.116f);
        b.plate(black,{side*2.7f,4.65f,-2.41f},{.45f,.13f,.95f},.09f);
        for (int i=0;i<5;i++)
            b.plate(steel,{side*2.71f,4.79f,-3.18f+i*.29f},{.39f,.05f,.071f});
        b.stack(steel,{side*2.92f,4.66f,-1.69f},1.42f,.235f,.225f,12);
        b.stack(black,{side*2.92f,6.07f,-1.69f},.13f,.29f,.27f,12);
        b.cable(hazard,{{side*3.18f,4.53f,-1.47f},{side*3.37f,5.33f,-1.68f},
                        {side*3.37f,5.33f,-2.9f},{side*3.18f,4.54f,-3.18f}},.078f);
        for (float z:{-3.52f,3.81f})
            b.plate(hazard,{3.57f*side,3.46f,z},{.099f,.151f,.32f});
    }
    if (omitSerial) return;
    mech::Tool stencil(team!=0,false);
    stencil.b.transform=Mat4::fromBasis(-right,back,up,{0,6.225f,-2.41f});
    stencil.serial({},1.71f,team?42:7,stripe);
    b.mesh.append(stencil.b.mesh);
}

MeshRange bunkerCab(WorldData& world,int team) {
    Kit b(team);
    workCab(b,team,true);
    // Drop frame, folded hydraulic feet and the latches that secure the
    // telescoping firing cell until the crew lowers it over the wheelbase.
    b.plate(steel,{0,3.8f,1.58f},{3.57f,.23f,2.77f},.12f);
    for(float side:sides) {
        b.pipe(navy,{side*3.59f,4.27f,-.5f},{side*3.59f,4.27f,3.67f},.27f);
        for(float end:sides) {
            const Vec3 foot{side*3.58f,3.31f,1.58f+end*2.08f};
            b.stack(black,foot,.23f,.57f,.54f,8);
            b.stack(silver,foot+up*.23f,.91f,.23f,.23f,8);
            b.stack(hazard,foot+up*1.14f,1.41f,.34f,.34f,8);
            b.stack(navy,foot+up*2.55f,.29f,.42f,.38f,8);
            b.plate(b.paint.hull,foot+Vec3{-side*.32f,2.84f,0},{.53f,.26f,.37f},.12f);
        }
        b.plate(navy,{side*3.17f,5.51f,1.58f},{.21f,1.67f,.33f},.12f);
        b.plate(b.paint.stripe,{side*3.39f,5.8f,1.58f},{.052f,.42f,.25f});
    }
    return b.appendTo(world);
}

Assembly hauler(WorldData& world, int team) {
    Kit b(team), drum(team), arms(team);
    const auto [hull,stripe,lamp]=b.paint;
    workCab(b,team);
    // Recessed bed, ribbed side plates, hinged tailgate and warning beacons.
    b.plate(black,{0,3.77f,1.55f},{3.29f,.18f,2.67f},.12f);
    for(int i=-3;i<=3;i++)
        b.plate(steel,{0,3.964f,1.54f+i*.65f},{2.98f,.055f,.16f});
    for (float s:sides) {
        b.plate(hull,{s*3.19f,4.9f,1.57f},{.28f,1.27f,2.79f},.18f);
        b.plate(hazard,{s*3.19f,6.17f,1.57f},{.34f,.13f,2.84f},.08f);
        // The inside rail is rubbed bright by falling ore.
        b.pipe(silver,{s*2.91f,6.25f,-1.15f},{s*2.91f,6.25f,4.26f},.078f);
        b.plate(steel,{0,4.84f,1.57f+s*2.59f},{2.93f,1.06f,.19f},.11f);
        b.plate(hazard,{0,5.94f,1.57f+s*2.59f},{2.97f,.089f,.21f});
        for (int j=0;j<4;j++) {
            const float z=-.79f+j*1.58f;
            b.plate(navy,{s*3.49f,4.84f,z},{.18f,1.24f,.15f},.103f);
            b.plate(stripe,{s*3.57f,5.27f,z},{.122f,.51f,.099f});
            b.pipe(silver,{s*3.68f,4.25f,z},{s*3.73f,4.25f,z},.095f,6);
        }
        b.cable(copper,{{s*3.58f,3.54f,-.89f},{s*3.65f,3.86f,-.61f},
                        {s*3.65f,3.86f,3.51f},{s*3.58f,3.54f,3.77f}},.088f);
        b.pipe(steel,{s*3.56f,4.16f,-2.69f},{s*4.12f,4.16f,-2.69f},.47f,12);
        b.plate(hull,{s*1.45f,4.93f,4.36f},{1.42f,.73f,.13f},.096f);
        b.pipe(navy,{s*1.69f,4.03f,4.34f},{s*2.92f,4.03f,4.34f},.18f);
        b.plate(lamp,{s*3.11f,5.61f,4.38f},{.23f,.32f,.048f});
        b.plate(navy,{s*1.45f,4.91f,4.52f},{1.15f,.33f,.068f});
        for(int j=0;j<4;j++)
            b.at(T({s*(.65f+.53f*j),4.91f,4.6f})*rz(-s*.51f),[&]{
                b.plate(hazard,{},{.12f,.35f,.036f});
            });
    }
    // A counter-wound pair of picks funnels the ore towards the centre.
    drum.pipe(navy,-right*4.13f,right*4.13f,.91f,20);
    for (float s:sides) {
        drum.pipe(hazard,right*(s*3.6f),right*(s*3.95f),1.31f,16);
        drum.pipe(steel,right*(s*3.95f),right*(s*4.01f),1.09f,16);
        drum.pipe(black,right*(s*4.01f),right*(s*4.28f),.63f,12);
        drum.pipe(hazard,right*(s*4.28f),right*(s*4.38f),.38f,8);
        for (int i=0;i<6;i++) {
            const float x=s*(.39f+i*.578f);
            drum.pipe(steel,right*(x-.112f),right*(x+.112f),1.09f,12);
            for (int j=0;j<4;j++) drum.at(T(right*x)*rx(j*pi/2+i*.33f),[&]{
                drum.plate(hazard,{0,1.16f,0},{.21f,.197f,.18f},.047f);
                drum.plate(silver,{0,1.39f,-.076f},{.224f,.083f,.163f},.042f);
            });
        }
        // The link is parameterized from the axle to the cab. The pose
        // stretches it to the solved suspension height, including walkers.
        arms.plate(hazard,{4.14f*s,0,.49f},{.177f,.273f,.53f},.083f);
        arms.plate(navy,{4.32f*s,0,.48f},{.042f,.149f,.39f});
        arms.pipe(silver,{3.77f*s,.38f,.04f},{3.77f*s,.38f,.91f},.105f);
        arms.pipe(steel,{3.77f*s,.38f,.51f},{3.77f*s,.38f,1},.168f);
    }
    return {b.appendTo(world),drum.appendTo(world),arms.appendTo(world)};
}

MeshRange binArmor(WorldData& world,int team) {
    Kit b(team);
    for(float s:sides) {
        for(int i=0;i<3;i++) {
            const float z=.015f+i*1.58f;
            b.plate(steel,{s*3.68f,4.91f,z},{.29f,1.04f,.78f},.18f);
            b.plate(b.paint.hull,{s*3.93f,5.11f,z},{.17f,.72f,.66f},.14f);
            b.plate(hazard,{s*4.1f,5.43f,z},{.043f,.115f,.51f});
        }
        b.plate(b.paint.hull,{s*2.71f,5.01f,-2.88f},{.45f,.41f,.84f},.19f);
    }
    return b.appendTo(world);
}

MeshRange load(WorldData& world,int team,float rich) {
    Kit b(team);
    Rng rng(421);
    const auto baseColor=rich>.5f?metal({.23f,.22f,.26f}):metal({.42f,.21f,.030f});
    b.plate(baseColor,{0,.71f,0},{2.83f,.71f,2.38f},.27f);
    // Each scoop drops several broken pieces around one impact. Stack inward
    // from the sides so a full load rises in a rough ridge down the center.
    for(int i=0;i<32;++i) {
        const float x=rng.range(-2.27f,2.27f),z=rng.range(-1.85f,1.85f);
        for(int j=0;j<4;++j) {
            const float dx=std::clamp(x+rng.range(-.68f,.68f),-2.46f,2.46f);
            const float dz=std::clamp(z+rng.range(-.72f,.72f),-2.02f,2.02f);
            const float y=2.86f-.12f*dx*dx-.14f*dz*dz+rng.range(-.14f,.31f);
            const float r=rng.range(.26f,.58f);
            const bool gem=rng.unit()<rich;
            const auto pigment=gem?gemColors[(i+j)%3]:Vec3{.70f,rng.range(.29f,.44f),.045f};
            b.at(T({dx,y-.57f,dz})*ry(rng.range(0,2*pi))*rz(rng.range(-.69f,.69f)),[&]{
                b.stack(metal(pigment*.55f),-up*.66f,.91f,r*.85f,r,5);
                b.stack(tinted(Material::Neon,pigment*.84f),up*.25f,r*.79f,r,.044f,5);
            });
        }
    }
    return b.appendTo(world);
}

Assembly fieldService(WorldData& world,int team) {
    Kit b(team), boom(team), extension(team);
    const auto [hull,stripe,lamp]=b.paint;
    workCab(b,team,true);
    const auto mint=tinted(Material::Neon,{.03f,1,.48f});
    for(float s:sides) {
        b.plate(stripe,{2.72f*s,4.38f,1.42f},{.97f,.92f,2.38f},.23f);
        b.plate(navy,{3.69f*s,4.42f,1.42f},{.08f,.71f,1.81f});
        b.plate(mint,{3.79f*s,4.42f,1.42f},{.05f,.17f,.68f});
        for(float t:sides) b.plate(mint,{3.79f*s,4.42f+t*.375f,1.42f},{.05f,.205f,.17f});
        b.plate(hull,{2.72f*s,5.28f,1.42f},{.97f,.158f,2.38f},.096f);
        for(int i=0;i<5;i++)
            b.plate(steel,{2.72f*s,5.44f,-.58f+i*.29f},{.69f,.059f,.071f});
        b.plate(navy,{2.72f*s,5.45f,2.14f},{.71f,.096f,1.12f},.081f);
        b.plate(hazard,{2.72f*s,5.56f,2.14f},{.62f,.051f,.96f});
        for(float end:sides)
            b.plate(steel,{2.72f*s,5.63f,2.14f+end*.54f},{.66f,.044f,.081f});
        b.stack(copper,{1.14f*s,3.54f,3.26f},1.42f,.38f,.37f);
        b.stack(steel,{1.14f*s,4.95f,3.26f},.25f,.37f,.16f);
        b.plate(lamp,{2.72f*s,4.59f,3.85f},{.67f,.13f,.051f});
    }
    b.turntable(navy,3.5f,4.35f,1.53f,1.4f);
    b.turntable(mint,4.34f,4.53f,1.4f,1.4f);
    b.turntable(hull,4.52f,5.92f,1.4f,.91f);
    b.plate(mint,{0,6.26f,-2.46f},{.99f,.067f,.24f});
    for(float s:sides) b.plate(mint,{0,6.26f,-2.46f+s*.56f},{.24f,.067f,.32f});
    boom.plate(hazard,{0,0,-1.69f},{.59f,.57f,2.31f},.23f);
    boom.pipe(navy,-right*.89f,right*.89f,.74f,14);
    for(float s:sides) {
        boom.pipe(silver,right*(.89f*s),right*(1.02f*s),.49f);
        boom.pipe(steel,{s*.64f,-.38f,-.56f},{s*.64f,-.38f,-2.73f},.19f);
        boom.pipe(silver,{s*.64f,-.38f,-2.71f},{s*.64f,-.38f,-3.95f},.125f);
    }
    for(int i=0;i<4;i++) boom.at(T({0,.566f,-1.24f-i*.61f})*ry(.42f),[&]{
        boom.plate(black,{},{.59f,.03f,.129f});
    });
    extension.plate(steel,{0,0,1.77f},{.38f,.36f,1.94f},.13f);
    extension.pipe(hazard,-right*.65f,right*.65f,.52f,14);
    extension.pipe(navy,-right*.72f,right*.72f,.24f);
    return {b.appendTo(world),boom.appendTo(world),extension.appendTo(world)};
}

MeshRange welder(WorldData& world,int team) {
    Kit b(team);
    for(float s:sides) {
        b.pipe(black,{s*.26f,0,0},{s*.2f,-2.2f,0},.072f);
        b.cable(steel,{{s*.38f,-2.16f,0},{s*.63f,-2.43f,0},{s*.36f,-2.93f,0}},.112f);
    }
    b.turntable(hazard,-2.59f,-2.04f,.36f,.51f);
    b.turntable(tinted(Material::LampCold),-3,-2.59f,.081f,.21f);
    return b.appendTo(world);
}

Assembly flameTank(WorldData& world,int team) {
    Kit b(team), turret(team), jet(team);
    const auto [hull,stripe,lamp]=b.paint;
    b.plate(navy,{0,3.32f,0},{3.47f,.31f,4.08f},.25f);
    b.turntable(steel,3.45f,3.99f,2.36f,2.18f);
    for(float s:sides) {
        b.plate(hull,{s*3.23f,3.58f,0},{.84f,.47f,4.09f},.32f);
        b.plate(hazard,{s*3.25f,4.06f,-2.93f},{.59f,.046f,.19f});
        b.plate(lamp,{s*3.25f,3.7f,-4.09f},{.47f,.12f,.045f});
        for(int i=0;i<6;i++) b.plate(black,{s*3.25f,4.06f,1.37f+i*.39f},{.49f,.043f,.10f});
    }
    shell(turret,hull,{{-1.42f,.35f,2.71f,2.97f},{-.46f,0,2.85f,3.16f},
                       {.86f,.29f,2.21f,2.47f},{1.07f,.47f,1.97f,2.16f}});
    turret.turntable(black,1.04f,1.21f,1.07f,.93f);
    turret.turntable(stripe,1.19f,1.39f,.83f,.71f);
    turret.turntable(hull,1.39f,1.46f,.61f,.54f);
    turret.plate(navy,{0,1.34f,-1.51f},{.88f,.28f,.37f},.12f);
    turret.plate(lamp,{0,1.36f,-1.89f},{.56f,.107f,.037f});
    for (int j=0;j<5;j++)
        turret.plate(steel,{0,1.09f,.99f+j*.334f},{1.09f,.064f,.074f});
    for(float s:sides) {
        // Pressurised incendiary tanks and diverging copper feeds.
        const float x=2.16f*s;
        turret.pipe(copper,{x,.66f,-.81f},{x,.66f,2.79f},.79f,14);
        turret.pipe(hazard,{x,.66f,2.77f},{x,.66f,3.07f},.58f);
        for(float z:{-.55f,1.94f})
            turret.pipe(navy,{x,.66f,z},{x,.66f,z+.31f},.86f,14);
        turret.pipe(hazard,{x,.66f,.21f},{x,.66f,.76f},.812f,14);
        turret.pipe(steel,{x,.66f,-1.02f},{x,.66f,-.79f},.51f,14);
        turret.stack(steel,{x,1.37f,1.51f},.24f,.27f,.26f);
        turret.stack(tinted(Material::SignalAmber),{x,1.61f,1.51f},.13f,.176f,.14f);
        turret.plate(navy,{s*2.74f,-.55f,.13f},{.149f,.39f,1.78f},.11f);
        for(int j=0;j<6;j++)
            turret.at(T({s*2.9f,-.54f,-1.13f+j*.48f})*rx(.42f),[&]{
                turret.plate(hazard,{},{.032f,.29f,.119f});
            });
        turret.cable(hazard,{{x,.66f,-.81f},{x,.66f,-1.48f},{1.41f*s,.38f,-2.42f},
                             {1.12f*s,0,-2.68f}},.162f);
        turret.plate(steel,{1.2f*s,-.14f,-2.74f},{.47f,.68f,.84f},.25f);
    }
    jet.pipe(navy,{},-back*5.64f,.51f,14);
    for(int i=0;i<4;i++)
        jet.pipe(steel,-back*(3.25f+i*.47f),-back*(3.45f+i*.47f),.61f,14);
    jet.pipe(hazard,-back*5.32f,-back*5.69f,.73f,14);
    jet.pipe(black,-back*5.67f,-back*6.79f,.58f,14);
    const auto hot=tinted(Material::Neon,{1,.22f,.01f});
    jet.pipe(hot,-back*6.73f,-back*6.8f,.42f,14);
    for(int i=0;i<8;i++) jet.at(rz(i*pi/4),[&]{
        jet.plate(hot,{0,.565f,-6.12f},{.062f,.034f,.32f});
    });
    return {b.appendTo(world),turret.appendTo(world),jet.appendTo(world)};
}

// The cutter uses a fine forward entry and a wide transom. Each closed
// waterline section follows the stem, two chines and the beveled quarters.
std::vector<Vec3> waterline(float y,float beam,float bow,float stern) {
    constexpr Vec2 rim[]{{0,-1},{-.64f,-.79f},{-.94f,-.49f},{-1,-.28f},
                         {-1,.66f},{-.91f,.92f},{-.69f,1},{.69f,1},
                         {.91f,.92f},{1,.66f},{1,-.28f},{.94f,-.49f},{.64f,-.79f}};
    std::vector<Vec3> ring;
    ring.reserve(std::size(rim));
    for(auto p:rim) ring.push_back({beam*p.x,y,p.y*(p.y<0?bow:stern)});
    return ring;
}

void cutterHull(Kit& b) {
    const auto [hull,stripe,lamp]=b.paint;
    const auto keel=waterline(-.84f,1.53f,3.8f,4.27f);
    const auto chine=waterline(.49f,2.77f,5.23f,4.68f);
    const auto belt=waterline(1.09f,3.18f,5.71f,4.85f);
    const auto rim=waterline(1.32f,3.23f,5.86f,4.87f);
    const auto rail=waterline(1.91f,3.35f,6.31f,4.89f);
    const auto edge=waterline(2.09f,3.28f,6.19f,4.84f);
    const auto deck=waterline(2.14f,3.02f,5.94f,4.65f);
    b.color=navy;
    b.loft({keel,chine,belt},true,true,.28f);
    b.color=stripe;
    b.loft({belt,rim},true,false,.28f);
    b.color=hull;
    b.loft({rim,rail,edge},true,false,.28f);
    b.color=silver;
    b.loft({edge,deck},true,false,.28f);
    b.color=metal({.108f,.159f,.193f});
    b.loft({waterline(2.08f,2.99f,5.79f,4.64f),deck},true,true,.28f);

    for(float s:sides) {
        // Armored jet pods, transom nozzles, recessed intakes and split louvers.
        b.at(T({s*2.08f,0,3.41f}),[&]{
            shell(b,navy,{{.37f,0,.62f,1.41f},{1.65f,.14f,1.07f,1.83f},{2.28f,.09f,.89f,1.67f}});
            shell(b,hull,{{2.23f,.08f,.91f,1.68f},{2.73f,.12f,.72f,1.45f}});
            b.plate(stripe,{0,2.75f,-.76f},{.62f,.046f,.16f});
            b.plate(black,{0,2.74f,.46f},{.58f,.065f,.83f});
            for(int j=0;j<5;++j) b.at(T({0,2.84f,-.14f+.30f*j})*rx(.42f),[&]{
                b.plate(steel,{},{.54f,.065f,.105f});
            });
            b.pipe(steel,{0,1.07f,1.3f},{0,1.07f,1.96f},.69f,12);
            b.pipe(silver,{0,1.07f,1.92f},{0,1.07f,2.09f},.64f,12);
            b.pipe(black,{0,1.07f,2.08f},{0,1.07f,2.12f},.53f,12);
            for(float x:{-.24f,0.f,.24f}) b.plate(navy,{x,1.07f,2.15f},{.052f,.42f,.06f});
            b.plate(tinted(Material::SignalAmber),{0,2.42f,1.68f},{.26f,.071f,.054f});
        });
        // A raised gunwale follows the bow, leaving the central foredeck clear.
        const Vec3 nose{s*.23f,2.19f,-5.76f}, knee{s*1.95f,2.19f,-4.59f}, shoulder{s*2.83f,2.19f,-2.86f};
        b.cable(hull,{nose,knee,shoulder,{s*3.f,2.19f,-1.69f}},.139f);
        b.pipe(stripe,knee+up*.125f,shoulder+up*.125f,.092f);
        b.pipe(black,{s*3.23f,1.18f,-1.62f},{s*3.23f,1.18f,3.17f},.167f);
        for(int i=0;i<3;++i) {
            b.plate(navy,{s*3.24f,1.57f,-.93f+i*1.53f},{.128f,.34f,.62f},.091f);
            b.plate(hull,{s*3.36f,1.62f,-.93f+i*1.53f},{.079f,.21f,.54f},.056f);
        }
        for(int i=0;i<4;i++) b.stack(navy,{s*2.99f,2.11f,-1.63f+i*1.14f},.64f,.074f,.06f,6);
        for(float y:{2.46f,2.76f}) b.pipe(silver,{s*2.99f,y,-1.67f},{s*2.99f,y,1.82f},.054f,6);
        b.plate(hazard,{s*2.42f,2.17f,.11f},{.089f,.042f,1.61f});
        b.plate(navy,{s*2.37f,2.31f,-2.43f},{.26f,.19f,.43f},.09f);
        b.plate(tinted(Material::LampCold),{s*2.37f,2.34f,-2.87f},{.143f,.09f,.032f});
        b.plate(hull,{s*1.06f,2.19f,-4.45f},{.38f,.067f,.32f},.051f);
    }
    b.stack(navy,{0,2.1f,4.03f},.22f,.84f,.74f,8);
    b.stack(steel,{0,2.32f,4.03f},.11f,.56f,.56f,8);
    b.plate(hazard,{0,2.45f,4.03f},{.37f,.044f,.09f});
    b.stack(steel,{0,2.13f,-4.96f},.29f,.42f,.37f,8);
}

constexpr Vec3 radarMount{0,6.45f,2.39f};

void cutterBridge(Kit& b,Kit& radar) {
    const auto [hull,stripe,lamp]=b.paint;
    // Reverse-raked, wraparound wheelhouse glazing under an armored brow.
    shell(b,navy,{{2.11f,1.45f,2.12f,2.14f},{2.62f,1.48f,1.97f,1.99f}});
    shell(b,hull,{{2.57f,1.48f,1.99f,2.04f},{3.29f,1.72f,1.66f,1.64f}});
    shell(b,stripe,{{3.27f,1.72f,1.69f,1.66f},{3.43f,1.76f,1.62f,1.62f}});
    shell(b,tinted(Material::WindowGlass),{{3.41f,1.77f,1.57f,1.58f},{4.32f,1.63f,1.75f,1.75f}});
    b.pipe(navy,{0,3.41f,.177f},{0,4.32f,-.15f},.081f);
    for(float s:sides) {
        b.pipe(steel,{s*.96f,3.42f,.18f},{s*1.07f,4.33f,-.12f},.091f);
        b.pipe(navy,{s*1.56f,3.41f,.91f},{s*1.75f,4.33f,.65f},.106f);
        b.pipe(navy,{s*1.57f,3.41f,1.93f},{s*1.75f,4.33f,1.91f},.079f);
        b.pipe(navy,{s*1.53f,3.41f,2.78f},{s*1.72f,4.33f,2.77f},.095f);
        b.plate(navy,{s*1.86f,2.86f,.77f},{.25f,.31f,.68f},.108f);
        b.plate(tinted(s<0?Material::SignalRed:Material::SignalGreen),
                {s*2.08f,2.94f,.48f},{.078f,.127f,.32f});
        b.pipe(steel,{s*.72f,2.37f,3.47f},{s*.72f,4.21f,3.49f},.075f);
    }
    for(int i=0;i<5;++i)
        b.pipe(silver,{-.74f,2.59f+i*.37f,3.48f},{.74f,2.59f+i*.37f,3.48f},.049f);
    shell(b,navy,{{4.28f,1.63f,1.84f,1.89f},{4.45f,1.63f,1.89f,1.93f}});
    shell(b,hull,{{4.45f,1.63f,1.89f,1.93f},{4.73f,1.66f,1.59f,1.69f}});
    b.plate(stripe,{0,4.74f,.76f},{1.48f,.039f,.27f});
    b.plate(steel,{0,4.87f,.57f},{.53f,.21f,.42f},.12f);
    b.plate(black,{0,4.93f,.14f},{.43f,.14f,.041f});
    b.plate(lamp,{0,4.95f,.087f},{.31f,.086f,.03f});
    for(float s:sides) {
        b.plate(navy,{s*1.17f,4.82f,1.94f},{.29f,.109f,.82f},.056f);
        b.pipe(black,{s*1.17f,4.89f,2.53f},{s*1.27f,6.28f,2.76f},.048f,6);
        b.pipe(steel,{s*1.17f,4.89f,1.48f},{s*.31f,5.97f,2.34f},.127f);
    }
    b.stack(navy,{0,4.71f,2.39f},1.53f,.61f,.31f,8);
    b.stack(silver,{0,6.18f,2.39f},.28f,.42f,.42f,10);
    radar.plate(steel,{},{1.53f,.18f,.28f},.087f);
    radar.plate(black,{0,0,-.28f},{1.39f,.128f,.041f});
    radar.plate(lamp,{0,0,-.33f},{1.21f,.073f,.026f});
    radar.turntable(tinted(Material::SignalRed),.18f,.52f,.146f,.117f,8);
}

Assembly patrolBoat(WorldData& world,int team,MeshRange& scanner) {
    Kit b(team), gun(team), barrels(team), radar(team);
    const auto [hull,stripe,lamp]=b.paint;
    cutterHull(b);
    cutterBridge(b,radar);
    scanner=radar.appendTo(world);

    b.stack(navy,{0,2.11f,-2.65f},.29f,1.62f,1.54f,16);
    b.stack(silver,{0,2.4f,-2.65f},.2f,1.49f,1.38f,16);
    gun.turntable(black,-.02f,.24f,1.39f,1.31f,16);
    shell(gun,hull,{{.2f,.37f,1.27f,.92f},{.96f,.52f,1.04f,.78f},{1.19f,.63f,.83f,.64f}});
    gun.plate(stripe,{0,1.22f,.65f},{.26f,.042f,.49f});
    gun.plate(navy,{0,1.32f,.11f},{.38f,.17f,.26f},.083f);
    gun.plate(lamp,{0,1.32f,-.16f},{.26f,.08f,.039f});
    for(float s:sides) {
        gun.plate(hull,{s*1.04f,.57f,-.39f},{.32f,.51f,.78f},.14f);
        gun.pipe(steel,{s*1.27f,.54f,0},{s*1.42f,.54f,0},.31f,10);
        gun.pipe(stripe,{s*1.42f,.54f,0},{s*1.48f,.54f,0},.21f,10);
        const auto axis=right*(gunSpacing*s);
        barrels.pipe(navy,axis+back*.23f,axis-back*1.28f,.34f,10);
        barrels.pipe(silver,axis-back*1.21f,axis-back*2.89f,.192f,10);
        for(int i=0;i<3;++i) barrels.pipe(steel,axis-back*(1.46f+i*.31f),axis-back*(1.62f+i*.31f),.239f,10);
        barrels.pipe(black,axis-back*2.67f,axis-back*(gunLength-.022f),.28f,10);
        barrels.pipe(hazard,axis-back*2.85f,axis-back*3.03f,.293f,10);
        barrels.pipe(silver,axis-back*(gunLength-.096f),axis-back*gunLength,.291f,10);
        barrels.pipe(black,axis-back*(gunLength-.04f),axis-back*(gunLength+.012f),.177f,10);
    }
    return {b.appendTo(world),gun.appendTo(world),barrels.appendTo(world)};
}

// Raised aft nacelles leave the chin sensors and underslung rocket cells
// a wide firing arc. Each duct has its own bearing and contra-rotating fan.
Vec3 nacelle(float side,float end) {
    return {side*(end>0?4.14f:3.74f),2.13f+end*.47f,end*2.99f};
}

Assembly gunship(WorldData& world,int team) {
    Kit b(team), fan(team), duct(team);
    const auto [hull,stripe,lamp]=b.paint;
    shell(b,navy,{{.01f,-1.19f,.81f,2.38f},{1.17f,-.41f,1.67f,3.83f},
                  {2.35f,.04f,1.71f,4.14f}});
    shell(b,hull,{{2.23f,-.04f,1.82f,4.16f},{3.29f,.19f,1.27f,3.08f}});
    shell(b,black,{{1.11f,-3.35f,1.38f,1.14f},{2.28f,-3.12f,1.67f,1.41f},
                   {2.79f,-2.61f,1.48f,1.11f}});
    b.plate(stripe,{0,3.26f,.39f},{.48f,.19f,2.09f},.12f);
    b.plate(navy,{0,3.46f,.42f},{.32f,.09f,1.71f},.08f);
    for(int j=0;j<4;j++) b.plate(lamp,{0,3.56f,-.83f+j*.65f},{.17f,.039f,.19f});
    b.plate(hull,{0,2.47f,-3.71f},{1.28f,.18f,.58f},.174f);
    b.plate(lamp,{0,1.94f,-4.5f},{.94f,.121f,.091f});
    b.pipe(steel,{0,1.49f,-4.25f},{0,1.49f,-4.65f},.47f,12);
    b.pipe(black,{0,1.49f,-4.65f},{0,1.49f,-4.78f},.41f,12);
    b.pipe(tinted(Material::LampWarm),{0,1.49f,-4.77f},{0,1.49f,-4.87f},.244f,12);
    for(float s:sides) {
        b.at(T({s*1.04f,3.28f,2.21f})*rz(-s*.45f)*rx(.49f),[&]{
            b.plate(hull,{},{.12f,1.31f,.68f},.096f);
            b.plate(stripe,{0,.92f,0},{.137f,.137f,.67f});
        });
        b.pipe(steel,{s*.81f,1.49f,2.9f},{s*.81f,1.49f,4.16f},.62f,14);
        b.pipe(black,{s*.81f,1.49f,4.15f},{s*.81f,1.49f,4.31f},.55f,14);
        b.pipe(lamp,{s*.81f,1.49f,4.31f},{s*.81f,1.49f,4.36f},.34f,14);
        for(int i=0;i<5;i++)
            b.plate(navy,{s*.91f,3.28f,-1.79f+i*.51f},{.32f,.063f,.14f});
        b.at(T({s*1.29f,1.76f,-3.69f})*ry(-s*.41f),[&]{
            b.plate(steel,{},{.29f,.69f,.56f},.21f);
            b.plate(hull,{0,.2f,-.49f},{.244f,.38f,.202f},.106f);
            b.pipe(lamp,{0,.16f,-.58f},{0,.16f,-.74f},.138f);
        });
        for(float end:sides) {
            const Vec3 point=nacelle(s,end);
            // Stop the booms at the duct. The impeller turns unobstructed
            // even as the nacelle pitches forward for horizontal thrust.
            const Vec3 arm{s*1.13f,2.13f,0}, spar{s*1.22f,2.18f,end*1.43f};
            b.pipe(steel,arm,point+normalize(arm-point)*1.84f,.37f);
            b.pipe(hull,spar,point+normalize(spar-point)*1.84f,.44f);
        }
    }
    const Vec2 rim[]{{1.72f,-.62f},{2.04f,-.32f},{2.09f,.26f},{1.93f,.59f},
                     {1.68f,.59f},{1.55f,.34f},{1.55f,-.43f},{1.72f,-.62f}};
    duct.color=hull;
    duct.lathe(rim,24);
    const Vec2 band[]{{2.049f,-.29f},{2.074f,-.14f},{2.086f,.03f}};
    duct.color=lamp;
    duct.lathe(band,24);
    const Vec2 lip[]{{1.94f,.6f},{1.68f,.6f},{1.55f,.38f}};
    duct.color=stripe;
    duct.lathe(lip,24);
    for (int j=0;j<3;j++) duct.at(ry(j*2*pi/3),[&]{
        duct.pipe(steel,{0,-.33f,0},{1.66f,-.39f,0},.081f);
        duct.plate(navy,{1.81f,.62f,0},{.167f,.034f,.19f});
    });
    fan.turntable(black,-.31f,.36f,.56f,.38f);
    fan.turntable(lamp,.36f,.51f,.31f,.26f);
    for(int j=0;j<7;j++) fan.at(ry(j*2*pi/7)*T({.92f,0,0})*ry(.26f)*rx(.24f),[&]{
        fan.plate(navy,{},{.59f,.047f,.163f},.038f);
        fan.plate(silver,{.49f,0,0},{.091f,.059f,.164f});
    });
    return {b.appendTo(world),fan.appendTo(world),duct.appendTo(world)};
}

// Armored deck outriggers surround the original planing hull, leaving the
// gun trunnion and waterline in the same position for all six fittings.
MeshRange sponsons(WorldData& world,int team) {
    Kit b(team);
    for(float side:sides) b.at(T({side*3.1f,0,.1f}),[&]{
        shell(b,navy,{{.08f,.2f,.57f,3.8f},{1.68f,0,1.18f,4.87f},{2.47f,.31f,1.12f,4.06f}});
        shell(b,b.paint.hull,{{2.4f,.31f,1.15f,4.11f},{3.f,.47f,.92f,3.59f}});
        b.plate(b.paint.stripe,{0,3,-1.7f},{.9f,.06f,.46f});
        b.plate(steel,{0,3,1.5f},{.76f,.09f,1.45f});
        for(int i=0;i<6;i++)b.plate(black,{0,3.1f,.46f+i*.41f},{.58f,.05f,.12f});
        b.pipe(steel,{0,1.23f,3.9f},{0,1.23f,4.86f},.84f,12);
        b.pipe(black,{0,1.23f,4.86f},{0,1.23f,4.93f},.64f,12);
        b.plate(b.paint.lamp,{0,2.52f,-3.76f},{.58f,.12f,.09f});
    });
    return b.appendTo(world);
}
MeshRange signalArray(WorldData& world,int team) {
    Kit b(team);
    // A rotating directional jammer. The open reflector and the projecting
    // dipole boom read as a radio antenna even at the tactical camera scale.
    b.turntable(navy,-.3f,.6f,1.48f,1.21f);
    b.turntable(b.paint.hull,.6f,.87f,1.15f,.79f);
    b.turntable(b.paint.lamp,.87f,1.07f,.76f,.76f);
    b.turntable(steel,1.07f,2.54f,.52f,.37f);
    for(float side:sides) {
        b.pipe(b.paint.hull,{side*.91f,.64f,0},{side*.79f,2.69f,0},.17f);
        b.pipe(silver,{side*.74f,2.54f,0},{side*1.04f,2.54f,0},.38f);
    }
    b.at(T({0,2.54f,0})*rx(.32f),[&]{
        b.plate(navy,{0,0,.26f},{1.07f,.44f,.56f},.12f);
        b.pipe(steel,{0,0,.1f},{0,0,-3.39f},.137f);
        for(float side:sides) {
            b.pipe(black,{0,0,.93f},{side*2.83f,0,.16f},.148f);
            b.pipe(b.paint.hull,{0,.96f,.93f},{side*2.83f,.96f,.16f},.14f);
            b.pipe(b.paint.hull,{0,-.96f,.93f},{side*2.83f,-.96f,.16f},.14f);
            for(int j=1;j<=6;++j) {
                float x=j*.467f,z=.93f-x*.269f;
                b.pipe(j==6?b.paint.lamp:silver,{side*x,-.96f,z},{side*x,.96f,z},j==6?.132f:.065f,6);
            }
            b.pipe(copper,{side*2.61f,0,.21f},{0,0,-1.62f},.068f);
        }
        for(int j=0;j<4;++j) {
            float x=1.39f-.217f*j,z=1.11f+j*.717f;
            b.pipe(silver,{-x,0,-z},{x,0,-z},.106f);
            b.plate(j==3?b.paint.lamp:hazard,{0,0,-z},{.21f,.173f,.18f},.041f);
        }
    });
    return b.appendTo(world);
}
MeshRange launcher(WorldData& world,int team) {
    Kit b(team);
    b.turntable(navy,-.47f,.14f,1.39f,1.13f);
    for(float side:sides) b.at(T({side*.99f,.29f,-.5f})*rx(.29f),[&]{
        b.plate(b.paint.hull,{},{.94f,1.03f,1.61f},.19f);
        b.plate(b.paint.stripe,{0,1,.48f},{.85f,.08f,.22f});
        for(float x:sides)for(float y:sides){
            const Vec3 v{x*.422f,y*.45f,0};
            b.pipe(black,v-back*1.52f,v-back*1.77f,.41f);
            b.pipe(hazard,v-back*1.75f,v-back*1.85f,.27f);
            b.pipe(ivory,v-back*1.82f,v-back*2.08f,.15f);
        }
    });
    return b.appendTo(world);
}
MeshRange dronePod(WorldData& world,int team,int kind) {
    Kit b(team);
    for(float s:sides)b.at(T({s*2.07f,.28f,-2.14f}),[&]{
        b.pipe(steel,{-s*.89f,1.21f,.24f},{},.28f);
        b.plate(b.paint.hull,{},{.83f,.64f,1.78f},.21f);
        b.plate(b.paint.stripe,{0,.61f,-.64f},{.71f,.06f,.29f});
        if(kind==0) {
            for(int j=0;j<6;++j)b.at(rz(j*pi/3),[&]{
                b.pipe(steel,{0,.27f,-1.57f},{0,.27f,-3.75f},.11f);
            });
            for(float z:{-1.91f,-3.41f})b.pipe(black,{0,0,z},{0,0,z-.17f},.5f,12);
        } else if(kind==1) {
            b.pipe(silver,{0,0,-1.49f},{0,0,-3.27f},.49f,12);
            for(int k=0;k<5;k++)b.pipe(k==4?b.paint.lamp:copper,{0,0,-1.84f-.33f*k},{0,0,-2.06f-.33f*k},.58f);
            b.pipe(b.paint.lamp,{0,0,-3.33f},{0,0,-3.47f},.36f,12);
        } else {
            b.plate(hazard,{0,.01f,-1.75f},{.7f,.48f,.1f});
            b.plate(navy,{0,.08f,-1.87f},{.1f,.44f,.04f});
            for(int i=0;i<3;i++) b.plate(silver,{0,-.8f,float(i)-1},{.8f,.17f,.17f});
        }
    });
    return b.appendTo(world);
}
MeshRange bomb(WorldData& world,int team) {
    Kit b(team);
    b.pipe(black,{-1.f,0,0},{1.f,0,0},.49f);
    for(float s:sides) {
        b.pipe(hazard,{s*.62f,0,0},{s*.83f,0,0},.50f);
        b.pipe(steel,{s*.99f,0,0},{s*1.17f,0,0},.38f);
    }
    return b.appendTo(world);
}
MeshRange liftWing(WorldData& world,int team) {
    Kit b(team);
    b.plate(navy,{0,1.95f,.19f},{4.36f,.53f,1.28f},.24f);
    b.plate(b.paint.hull,{0,3.5f,.36f},{2.01f,.43f,2.85f},.33f);
    b.plate(b.paint.stripe,{0,3.97f,-1.9f},{1.68f,.05f,.21f});
    for(float s:sides){
        b.plate(steel,{s*2.15f,2.12f,.26f},{.59f,.75f,1.23f},.21f);
        for(int i=0;i<6;i++) b.plate(black,{s*.89f,3.95f,-.95f+.55f*i},{.51f,.06f,.13f});
    }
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
    // Butt the crossbars against the side rails below the corner lamps.
    constexpr float rail=.029f;
    for (float s:sides) {
        b.plate(hazard,{s,1,0},{rail,rail,1});
        b.plate(hazard,{0,1,s},{1-rail,rail,rail});
    }
    return b.appendTo(world);
}

void emit(Frame& frame, MeshRange range, Mat4 model, Vec4 params, bool shadow=true) {
    if (range.indexCount) frame.draws.push_back({range,model,params,shadow});
}

Mat4 groundFrame(Vec3 p, float yaw, titan::Ground arena) {
    const auto normal=groundNormal(arena,p);
    const auto x=normalize(cross(normal,transformVector(ry(-yaw),back)));
    return Mat4::fromBasis(x,normal,cross(x,normal),p);
}

#include "expedition.inc"
#include "frontier.inc"
#include "specialist_models.inc"
#include "arsenal_models.inc"

void axleSet(Frame& frame, MeshRange tireMesh, const Mat4& basis, float phase, Vec4 tint) {
    for (float x:sides) for(float z:{-2.74f,0.f,2.74f})
        emit(frame,tireMesh,basis*T({x*3.23f,1.25f,z})*rx(-phase),tint);
}

// The construction lift must start below the highest roof attachment.
float siteRise(Structure type) {
    switch(type) {
        case Structure::HQ:return 20.5f;
        case Structure::Factory:return 17.f;
        case Structure::Refinery:return 15.4f;
        default:return 1.95f*spec(type).half.y;
    }
}

Mat4 siteTransform(Vec3 p, Structure type,float yaw) {
    // Refineries have a fixed +Z unloading lane. Defense yaw belongs to the
    // swiveling mount. Other structures keep their facing even after capture.
    return type==Structure::Refinery || !baseBuilding(type)
           ? T(p) : T(p)*ry(-yaw);
}

// Sort the existing triangles in place once before upload. A completed
// building still uses one draw, but its roof and fittings can fly apart
// separately when the central slab and long walls collapse.
std::vector<MeshRange> splitSite(MeshData& mesh, MeshRange body, Structure type) {
    std::array<std::vector<uint32_t>,17> groups;
    const int count=1+footprint(type);
    const float cell=buildCell*footprint(type)/count;
    auto bin=[&](float v) { return std::clamp(int(v/cell+count*.5f),0,count-1); };
    for(uint32_t offset=body.firstIndex;offset<body.firstIndex+body.indexCount;offset+=3) {
        Aabb box;
        auto first=mesh.indices.begin()+offset;
        for(int i=0;i<3;i++) box.add(mesh.vertices[first[i]].position);
        const auto p=box.center();
        const int group=box.lo.y<.85f || length(box.extent())>cell*.62f ?
            0 : 1+bin(p.x)+count*bin(p.z);
        groups[group].insert(groups[group].end(),first,first+3);
    }
    std::vector<MeshRange> pieces;
    uint32_t first=body.firstIndex;
    for(const auto& group:groups) {
        if (group.empty() && !pieces.empty()) continue;
        pieces.push_back({first,uint32_t(group.size())});
        std::copy(group.begin(),group.end(),mesh.indices.begin()+first);
        first+=uint32_t(group.size());
    }
    return pieces;
}
} // namespace

#include "doctrine.inc"
#include "wildlife_models.inc"

void Models::build(WorldData& world) {
    const auto first=world.mesh.vertices.size();
    buildRigs(world);
    tagRigPaint(std::span(world.mesh.vertices).subspan(first));
    outpost=art::buildOutpost(world);
    buildDepot(world);
    buildWildlife(world);
    Kit concrete(2);
    concrete.plate(tinted(Material::FacadeConcrete,{.273f,.25f,.212f}),{},{1.4f,.35f,.86f},.12f);
    concrete.plate(tinted(Material::FacadeBrick,{.42f,.163f,.067f}),{-.59f,.61f,0},{.58f,.26f,.58f});
    concrete.pipe(steel,{.56f,.2f,.19f},{1.76f,.72f,.41f},.093f);
    concreteShard=concrete.appendTo(world);
    // Keep fragment pivots alive after the CPU mesh buffer is released.
    bounds.clear();
    const auto measure=[&](MeshRange range) {
        if (!range.indexCount) return;
        auto& box=bounds[range.firstIndex];
        for(uint32_t i=range.firstIndex;i<range.firstIndex+range.indexCount;i++)
            box.add(world.mesh.vertices[world.mesh.indices[i]].position);
    };
    arsenalArt::outfit(world,arsenal);
    for(const auto& craft:{arsenal.atlas,arsenal.surveyor,arsenal.listener,arsenal.gear,arsenal.rotary,arsenal.flak,arsenal.heli}) {
        measure(craft.body);measure(craft.moving);measure(craft.barrel);
    }
    measure(arsenal.ram); measure(arsenal.panniers); measure(arsenal.grenade);
    specialistArt::outfit(world,specialist);
    for(const auto& rig:{specialist.kestrel,specialist.rampart}) {
        measure(rig.spine); measure(rig.thigh); measure(rig.shin); measure(rig.foot);
    }
    for(const auto& mount:{specialist.optic,specialist.mortar,specialist.hoist}) {
        measure(mount.body); measure(mount.moving); measure(mount.barrel);
    }
    for(auto part:{specialist.halfTrack,specialist.anchor,specialist.line,specialist.hook,
                   specialist.canopy,specialist.stand}) measure(part);
    for (int team=0;team<2;++team) {
        auto& f=fleet[team];
        const auto thigh=robotThigh(world,team);
        f.robotBoot=robotBoot(world,team);
        measure(thigh);measure(f.robotBoot);
        for(auto role:infantryRoles) {
            auto& trooper=f.troops[soldierIndex(role)];
            if(robotInfantry(role)) {
                trooper=infantryRobot(world,team,role,thigh);
                measure(trooper.body);measure(trooper.barrel);
            } else trooper=infantry(world,team,role);
        }
        Kit runningGear(team);
        tracks(runningGear);
        f.fieldTracks=runningGear.appendTo(world);
        measure(f.fieldTracks);
        f.fieldTanks={fieldTank(world,team,Role::Tank),fieldTank(world,team,Role::Minelayer),
                      fieldTank(world,team,Role::Crawler),fieldTank(world,team,Role::Resonator),
                      fieldTank(world,team,Role::Crucible),fieldTank(world,team,Role::Tempest)};
        for(const auto& craft:f.fieldTanks) {
            measure(craft.body);measure(craft.moving);measure(craft.barrel);
        }
        Kit mine(team);
        pressurePlate(mine,{});
        f.mine=mine.appendTo(world);
        f.boot=boot(world,team);
        f.tire=tire(world,team);
        f.wheels=roadChassis(world,team);
        const auto lift=hovercraft(world,team);
        f.hover=lift.body;
        f.jets=lift.moving;
        f.armor=heavyArmor(world,team);
        f.truck=hauler(world,team);
        f.bunkerCab=bunkerCab(world,team);
        measure(f.bunkerCab);
        f.cargo=load(world,team,0);
        f.mixed=load(world,team,.48f);
        f.rich=load(world,team,1);
        measure(f.mixed);measure(f.rich);
        f.plating=binArmor(world,team);
        f.repair=fieldService(world,team);
        f.hook=welder(world,team);
        f.burner=flameTank(world,team);
        f.boat=patrolBoat(world,team,f.scanner);
        measure(f.scanner);
        f.gunship=gunship(world,team);
        f.pontoons=sponsons(world,team);
        f.launcher=launcher(world,team);
        f.array=signalArray(world,team);
        f.wing=liftWing(world,team);
        f.bomb=bomb(world,team);
        for(int j=0;j<3;++j) {f.pods[j]=dronePod(world,team,j);measure(f.pods[j]);}
        for(auto part:{f.pontoons,f.launcher,f.array,f.wing,f.bomb}) measure(part);
        f.scaffold=scaffold(world,team);
        f.expedition={airTransport(world,team,true),armored(world,team,false,f.stabilizer),
                      airTransport(world,team,false),maritime(world,team,false),
                      maritime(world,team,true),armored(world,team,true,f.stabilizer)};
        static_assert(int(Role::Bastion)-int(Role::Carrier)==5);
        for(const auto& craft:f.expedition) {
            measure(craft.body);measure(craft.moving);measure(craft.barrel);
        }
        measure(f.stabilizer);
        Kit cable(team);
        for(float s:sides)for(float z:sides) {
            cable.pipe(steel,{s*3.1f,0,z*3.04f},{s*2.35f,-1,z*2.57f},.086f);
            cable.pipe(hazard,{s*2.35f,-1,z*2.57f},{0,-1,z*2.57f},.16f);
        }
        f.sling=cable.appendTo(world);
        for(auto part:world.mechs[team].farParts) measure(part);
        for(auto part:{f.wheels,f.tire,f.hover,f.jets,f.armor,f.cargo,f.plating,f.hook}) measure(part);
        for(const auto& kit:{f.truck,f.repair,f.burner,f.boat,f.gunship}) {
            measure(kit.body);
            measure(kit.moving);
            measure(kit.barrel);
        }
        for (int i=0;i<int(Structure::Count);++i) {
            const auto& site=outpost.structures[team][i];
            f.debris[i]=splitSite(world.mesh,site.body,Structure(i));
            for(auto part:f.debris[i]) measure(part);
            measure(site.moving);
            measure(site.barrel);
        }
    }
    measure(outpost.rotaryDrum);
    buildFittings(world);
    for(auto part:{standard.tracks,foundry.tracks,convoy.tracks,fieldKit}) measure(part);
}

void Models::drawUnit(Frame& frame, const WorldData& world, const Unit& u,
                      titan::Ground arena, float time, bool fine, Doctrine doctrine) const {
    const auto firstPart=frame.draws.size();
    const auto& f=fleet[variant(u.team)];
    const bool drone=u.role==Role::Helicopter || u.role==Role::Bomber || u.role==Role::Rotorcraft;
    const bool ship=u.role==Role::Gunboat || escort(u.role);
    // Keep a single mud line across all the articulated parts. The integer
    // field in params.w carries the paint lot and the axle datum in quarter
    // metres (254 = marine, 255 = aircraft). See vehicleFinish in surface.glsl.
    const auto motion=mobility(u);
    const float datum=motion==Mobility::Air ? 255.f : motion==Mobility::Water ? 254.f :
                      std::clamp(std::round(u.pos.y*4.f),0.f,253.f);
    const float finish=humanInfantry(u.role) ? 0.f :
                       4.f+float(u.id&15)*256.f+datum+.4f*damageWear(u);
    const Vec4 tint{3,u.hurt,float(u.team),finish};
    const float clock=time+.19f*u.id;
    const float gait=smoothstep(.04f,2.f,length(u.velocity));
    const bool transport=u.role==Role::Harvester;
    const bool burner=u.role==Role::FlameTank;
    const auto& fittings=fittingsFor(doctrine);
    if(u.role==Role::AtlasLauncher || counterTruck(u.role)) {
        if(counterTruck(u.role)) {
            const auto body=groundFrame(u.pos,u.baseYaw,arena);
            emit(frame,f.wheels,body,tint);
            axleSet(frame,f.tire,body,u.phase/1.25f,tint);
        }
        arsenalArt::platforms(frame,u,arena,arsenal,clock,tint);
    } else if(u.role==Role::Tank || u.role==Role::Minelayer || u.role==Role::Crawler || specialistTank(u.role)) {
        const auto& craft=f.fieldTanks[u.role==Role::Tank?0:u.role==Role::Minelayer?1:u.role==Role::Crawler?2:3+int(u.role)-int(Role::Resonator)];
        const auto chassis=groundFrame(u.pos,u.baseYaw,arena);
        emit(frame,f.fieldTracks,chassis,tint);
        drawFieldTank(frame,u,craft,arena,chassis,clock,tint);
        if(u.role!=Role::Crawler) emit(frame,fittings.tracks,chassis,tint);
    } else if(u.role>=Role::Carrier && u.role<=Role::Bastion) {
        const auto& craft=f.expedition[int(u.role)-int(Role::Carrier)];
        drawExpedition(frame,u,craft,f.stabilizer,tint,arena,clock,gait,time);
        if(u.role==Role::APC)
            emit(frame,fittings.tracks,groundFrame(u.pos,u.baseYaw,arena),tint);
    } else if (isVehicle(u.role) || transport || burner) {
        const auto d=burner?Design{1}:u.design;
        const auto kit=u.role==Role::Custom || transport || burner ? spec(d).kit:u.kit;
        // Civilian vehicles and the fire tank report distance, whereas
        // Titan's locomotion solver takes a gait or sprocket angle.
        const float phase=(transport || burner)?
            (d.drive==2 ? u.phase*(2*pi/10.f) : u.phase/1.05f) : u.phase;
        const auto pose=animateRig(variant(u.team),{u.pos,u.velocity,transport?u.baseYaw:u.yaw,u.pitch,
                                  phase,u.recoil,u.hurt,0,clock,kit,u.heavyRecoil,u.baseYaw,
                                  u.elevation,u.recoilRight,arena});
        const auto& model=world.mechs[variant(u.team)];
        const bool wheels=d.drive==0, hover=d.drive==3;
        const int last=(transport || burner)?mech::Chest:d.roof>=2?mech::Rack:mech::Count;
        const bool strider=u.role==Role::Strider;
        const auto bogie=transformVector(ry(-u.baseYaw),back*2.02f);
        // Strider's front and rear leg pairs alternate on opposite steps.
        if(strider) {
            const auto rear=animateRig(variant(u.team),{u.pos+bogie,u.velocity,u.yaw,u.pitch,
                        phase+pi,u.recoil,u.hurt,0,clock,kit,u.heavyRecoil,u.baseYaw,u.elevation,u.recoilRight,arena});
            for(int j=mech::ThighL;j<mech::Crawler;++j) if(rear.visible&(1ull<<j))
                emit(frame,fine?model.parts[j]:model.farParts[j],rear.parts[j],{1,u.hurt,float(u.team),finish});
        }
        for (int j=d.drive>=4?int(mech::Chest):0;j<last;++j) {
            if (!(pose.visible&(1ull<<j))) continue;
            if ((wheels || hover) && j>=mech::Crawler && j<mech::Chest) continue;
            if ((transport || burner) && j==mech::Pelvis && d.drive!=2) continue;
            const auto part=fine?model.parts[j]:model.farParts[j];
            auto transform=pose.parts[j];
            if(strider && j==mech::Pelvis)transform=transform*Mat4::scale({1,1,1.97f});
            else if(strider && j<mech::Crawler)transform=T(-bogie)*transform;
            emit(frame,part,transform,{1,u.hurt,float(u.team),finish});
        }
        const auto& basis=pose.parts[mech::Crawler];
        if(d.drive==1)
            emit(frame,fittings.tracks,basis*T(up*.46f)*Mat4::scale({.96f,1,.91f}),tint);
        if(d.drive==4 || d.drive==5) {
            const auto& rig=d.drive==4?specialist.kestrel:specialist.rampart;
            specialistArt::walk(frame,u,arena,pose,rig,specialist.anchor,tint);
        } else if(d.drive==6) {
            emit(frame,specialist.halfTrack,basis,tint);
            for(float side:sides)
                emit(frame,f.tire,basis*T({side*3.12f,1.25f,-3.39f})*rx(-phase*1.05f/1.25f),tint);
        } else if (wheels) {
            emit(frame,f.wheels,basis,tint);
            axleSet(frame,f.tire,basis,phase*1.05f/1.25f,tint);
        } else if (hover) {
            emit(frame,f.hover,basis,tint);
            const float plume=.86f+.12f*std::sin(clock*18.f);
            emit(frame,f.jets,basis*T(up*(1-plume))*Mat4::scale({1,plume,1}),tint,false);
        }
        if (transport) {
            const auto body=d.drive==2 ? pose.parts[mech::Chest]*T(-up*3.15f) : basis;
            emit(frame,f.truck.body,body,tint);
            if (d.hull) emit(frame,f.plating,body,tint);
            // The drum follows the terrain at its own contact point, while
            // the two telescoping links stay pinned to the chassis.
            Vec3 contact=transformPoint(T(u.pos)*ry(-u.baseYaw),{0,0,-5.85f});
            const bool digging=u.extraction>0;
            const Vec3 axle=onGround(arena,contact)+up*(digging?1.52f:1.93f);
            const auto drum=groundFrame(axle,u.baseYaw,arena);
            const Vec3 pin=transformPoint(body,{0,4.16f,-2.69f});
            const Vec3 axis=pin-axle, x=transformVector(drum,right);
            const Vec3 y=normalize(cross(axis,x),up);
            emit(frame,f.truck.barrel,Mat4::fromBasis(cross(y,normalize(axis)),y,axis,axle),tint);
            emit(frame,f.truck.moving,drum*rx(digging?clock*5.7f:u.phase*.41f),tint);
            if (u.cargo>0) {
                const float fill=saturate(float(u.cargo)/cargoCapacity);
                const auto ore=u.richCargo==0?f.cargo:u.richCargo==u.cargo?f.rich:f.mixed;
                emit(frame,ore,body*T({0,4.02f,1.54f})*Mat4::scale({1,fill,1}),tint);
            }
        } else if (burner) {
            emit(frame,f.burner.body,basis,tint);
            const auto turret=T(u.pos+up*5.2f)*ry(-u.yaw);
            emit(frame,f.burner.moving,turret,tint);
            emit(frame,f.burner.barrel,turret*rx(u.pitch),tint);
        } else if (d.hull) emit(frame,f.armor,pose.parts[mech::Chest],tint);
        if(!transport && d.roof==2)
            emit(frame,f.array,pose.parts[mech::Chest]*T(mech::RackPivot)*ry(clock),tint);
        if(!transport && d.roof>=3)
            specialistArt::roof(frame,u,arena,pose,specialist,clock,tint);
    } else if (u.role==Role::RepairTruck || u.role==Role::BunkerTruck) {
        const auto body=groundFrame(u.pos,u.baseYaw,arena);
        emit(frame,f.wheels,body,tint);
        axleSet(frame,f.tire,body,u.phase/1.25f,tint);
        if(u.role==Role::BunkerTruck) {
            emit(frame,f.bunkerCab,body,tint);
            const auto& cell=outpost.structures[variant(u.team)][int(Structure::FieldBunker)];
            emit(frame,cell.moving,body*T({0,2.71f,1.58f})*Mat4::scale({.79f,.84f,.61f}),tint);
            return;
        }
        emit(frame,f.repair.body,body,tint);
        if(doctrine==Doctrine::Caravan) emit(frame,fieldKit,body,tint);
        const float pitch=u.servicing?.32f+.038f*std::sin(clock*3):.34f;
        const float yaw=u.servicing ? u.yaw : u.baseYaw+pi;
        const auto arm=T(u.pos+up*5.89f)*ry(-yaw)*rx(pitch);
        const auto end=arm*T(-back*(u.servicing?7.f:4.29f));
        emit(frame,f.repair.moving,arm,tint);
        emit(frame,f.repair.barrel,end,tint);
        emit(frame,f.hook,end*rx(-pitch),tint);
    } else if (drone) {
        const Mat4 craft=T(u.pos+up*(.29f*std::sin(clock*2.9f)))*ry(-u.yaw)*
                         rx(-gait*.117f)*rz(.041f*std::sin(clock*2.37f));
        const bool conventional=u.role==Role::Rotorcraft || doctrine==Doctrine::Caravan;
        emit(frame,conventional?arsenal.heli.body:f.gunship.body,craft,tint);
        const bool heavy=u.design.drive==1;
        const int kind=std::clamp(u.design.left,0,2);
        emit(frame,f.pods[kind],craft,tint);
        if(kind==2) for(int j=0;j<u.bombs && j<3;++j)
            emit(frame,f.bomb,craft*T({0,-.86f,1.32f*j-1.43f}),tint);
        if(conventional) {
            if(heavy) emit(frame,arsenal.panniers,craft,tint);
            emit(frame,arsenal.heli.moving,craft*T(up*4.18f)*ry(clock*14.75f),tint,false);
            emit(frame,arsenal.heli.barrel,craft*T(arsenalArt::tailAxle)*rx(clock*39.4f),tint,false);
            return;
        }
        if(heavy){
            emit(frame,f.wing,craft,tint);
            for(float s:sides) {
                const auto mount=craft*T({s*5.58f,2.31f,0});
                emit(frame,f.gunship.barrel,mount,tint);
                emit(frame,f.gunship.moving,mount*ry(s*clock*17.f),tint,false);
            }
        }
        for(float s:sides) for(float end:sides) {
            const auto mount=craft*T(nacelle(s,end)+back*(heavy?end*1.06f:0.f))*rx(-gait*.19f);
            emit(frame,f.gunship.barrel,mount,tint);
            emit(frame,f.gunship.moving,mount*ry(s*end*clock*18.7f),tint,false);
        }
    } else if (ship) {
        const auto pose=gunboatPose(u,time);
        emit(frame,f.boat.body,pose.hull,tint);
        if(u.design.drive==1) emit(frame,f.pontoons,pose.hull,tint);
        if(u.design.left==3 || u.design.left==4 || u.role==Role::GatlingBoat || u.role==Role::FlakBoat)
            arsenalArt::shipGun(frame,pose,u,arsenal,u.design.left==3 || u.role==Role::GatlingBoat,time,tint);
        else if(u.design.left==2) emit(frame,f.array,pose.mount*ry(clock*1.42f),tint);
        else if(u.design.left==1) emit(frame,f.launcher,pose.barrels,tint);
        else {
            emit(frame,f.boat.moving,pose.mount,tint);
            emit(frame,f.boat.barrel,pose.barrels,tint);
        }
        emit(frame,f.scanner,pose.hull*T(radarMount)*ry(2.84f*clock),tint);
    } else {
        const auto& soldier=f.troops[soldierIndex(u.role)];
        const float angle=u.phase*(2*pi/3.25f);
        const float stridePhase=gait*std::sin(angle);
        const bool robot=robotInfantry(u.role);
        const float stance=robot?.427f:.251f;
        const float sway=(robot?.034f:.075f)*stridePhase;
        // Lower the hip at full extension. The straight supporting leg
        // stays planted while the opposite knee folds during the swing.
        const float extension=.49f*stridePhase;
        const float drop=1.81f*(1.f-std::cos(extension));
        const Vec3 origin=u.pos-up*drop;
        const auto body=T(origin)*ry(-u.yaw)*rz(sway)*T(back*(.13f*u.recoil));
        emit(frame,soldier.body,body,tint);
        if(robot) emit(frame,soldier.barrel,body*T(up*2.8f)*rx(u.pitch),tint);
        if(u.role==Role::Grenadier) {
            const auto arm=body*T({.61f,2.86f,0})*rx(-1.85f*smoothstep(.04f,1.f,u.recoil));
            emit(frame,soldier.barrel,arm,tint);
            if(u.recoil<.1f) emit(frame,arsenal.grenade,arm*T({.56f,.41f,.05f}),tint);
        }
        for (float side:sides) {
            const float bend=.07f+gait*std::max(0.f,side*std::cos(angle))*.81f;
            const auto hip=T(origin)*ry(-u.baseYaw)*T({side*stance,1.81f,0})*rx(side*extension+.39f*bend);
            emit(frame,soldier.moving,hip,tint);
            emit(frame,robot?f.robotBoot:f.boot,hip*T(-up*.9f)*rx(-bend),tint);
        }
    }
    const float size=modelScale(u);
    if(size!=1.f) {
        const auto scale=T(u.pos)*Mat4::scale({size,size,size})*T(-u.pos);
        for(auto i=firstPart;i<frame.draws.size();++i)
            frame.draws[i].model=scale*frame.draws[i].model;
    }
}

void Models::setColors(Frame& frame, const Battle& battle) const {
    // Hull paint, contrasting recognition stripes, lights and ground rings.
    // Colors follow the setup menu order. All values here are linear RGB.
    constexpr Paint palette[maxPlayers]{
        {{.034f,.145f,.420f,0}, {.62f,.66f,.70f,0}, {.050f,.42f,1,0}}, // blue
        {{.430f,.028f,.020f,0}, {.72f,.46f,.10f,0}, {1,.085f,.046f,0}}, // red
        {{.036f,.260f,.062f,0}, {.62f,.72f,.60f,0}, {.075f,.90f,.20f,0}}, // green
        {{.560f,.360f,.022f,0}, {.045f,.048f,.052f,0}, {1,.68f,.05f,0}}, // yellow
        {{.205f,.052f,.470f,0}, {.66f,.60f,.76f,0}, {.46f,.18f,1,0}}, // violet
        {{.580f,.135f,.014f,0}, {.055f,.045f,.040f,0}, {1,.30f,.035f,0}}, // orange
        {{.016f,.400f,.425f,0}, {.040f,.070f,.085f,0}, {.03f,.88f,1,0}}, // cyan
        {{.500f,.040f,.215f,0}, {.74f,.64f,.68f,0}, {1,.14f,.52f,0}} // pink
    };
    for(int id=0;id<maxPlayers;++id)
        frame.scene.paint[id]=palette[std::clamp(battle.color(id),0,maxPlayers-1)];
}

// Keep the two rotors aligned to the same pitching and recoiling breech
// during play, placement previews and the initial pose of a falling wreck.
static void emitBattery(Frame& frame,const Outpost& parts,const Assembly& model,Structure type,
                        Mat4 pose,Vec4 tint,float spin=0,bool shadow=true) {
    emit(frame,model.barrel,pose,tint,shadow);
    if(type==Structure::RotaryBattery) for(float s:sides)
        emit(frame,parts.rotaryDrum,pose*T(right*barrelTip(type,s).x)*rz(s*spin),tint,shadow);
}

void Models::draw(Frame& frame, const WorldData& world, const Battle& battle, const Camera& camera) const {
    setColors(frame,battle);
    const float time=battle.time;
    const Frustum frustum=Frustum::fromMatrix(camera.matrix());
    const auto& plots=coverFor(battle.ground());
    for(const auto& a:battle.wildlife) {
        if(a.deathTick>=0 && battle.ticks-a.deathTick>=animalTrailTicks) continue;
        if(frustum.intersects(a.pos,11.f) && battle.canSee(0,a.pos))
            drawAnimal(frame,a,battle.ground(),battle.ticks);
    }
    // Integrated wind keeps the rotor continuous across gusts and pauses.
    for(const auto& turbine:world.turbines) {
        if(!frustum.intersects(turbine.axle.col[3].xyz(),turbine.radius+40.f)) continue;
        const float turn=(time*1.45f+battle.weather.drift.x*.92f)/std::sqrt(turbine.radius+4.f);
        emit(frame,world.rotor,turbine.axle*rz(turbine.phase-turn),{},turbine.radius<20.f);
    }
    // A derelict wheel coasts on its axle. Only its pivot follows the
    // rotating rim. Each gondola hangs vertically and swings independently.
    const auto& wheel=world.wheel;
    if(wheel.rim.indexCount && frustum.intersects(wheel.axle.col[3].xyz(),wheel.radius+48.f)) {
        const auto spin=rz(.047f*time+.043f*std::sin(.22f*time));
        emit(frame,wheel.rim,wheel.axle*spin,{});
        const float wind=dot(battle.weather.wind,wheel.axle.col[0].xyz());
        for(int i=0;i<FerrisWheel::seats;++i) {
            if(FerrisWheel::missing(i)) continue;
            const float a=2*pi*i/FerrisWheel::seats;
            const auto hinge=transformVector(spin,Vec3{std::cos(a),std::sin(a),0}*wheel.radius);
            const float gust=.5f+.5f*std::sin(.74f*time+hinge.y*.15f);
            const float sway=std::sin((2.12f+.14f*std::cos(3*a))*time+7*a);
            const float tilt=wind*.009f*gust+sway*(.05f+.011f*std::abs(wind)*gust);
            emit(frame,wheel.car,wheel.axle*T(hinge)*rz(tilt),{});
        }
    }
    // Spin broken concrete and protruding steel along short ballistic paths.
    for(const auto& e:battle.effects) if(e.kind==Fx::Explosion && e.phase>0 &&
       battle.canSee(0,e.from) && frustum.intersects(e.to,56.f)) {
        Rng rng(hash32(int(e.from.x*10),int(e.from.z*10),int(e.phase)));
        for(int i=0;i<(e.phase==3?29:15);++i) {
            float angle=rng.range(0,2*pi);
            const Vec3 dir{std::sin(angle),0,std::cos(angle)};
            const auto start=e.to+Vec3{dir.x*e.extent.x,0,dir.z*e.extent.z}*rng.range(.06f,.86f);
            const float size=rng.range(.32f,1.08f), speed=rng.range(3.43f,13.8f);
            const float lift=rng.range(3.f,16.f);
            const float age=std::max(0.f,e.age-rng.range(0,.15f));
            const float flight=std::min(age,(lift+std::sqrt(lift*lift+70*std::max(0.f,start.y-e.from.y)))/35);
            auto p=start+dir*(speed*flight)+up*((lift-17.5f*flight)*flight);
            p.y=std::max(p.y,groundHeight(battle.ground(),p)+.3f*size);
            p.y-=smoothstep(.76f,1.f,e.age/e.duration)*3;
            emit(frame,concreteShard,T(p)*ry(angle+flight*speed)*rz(i+flight*3)*rx(flight*6)*
                 Mat4::scale({size,size,size}),{});
        }
    }
    for(int i=0;i<int(world.streetMeshes.size()) && i<int(battle.street.size());++i) {
        const auto& site=battle.street[i];
        const auto& mesh=world.streetMeshes[i];
        const int to=site.prop.cableTo;
        if(!frustum.intersects(site.prop.pos,to>=0?56.f:13.f)) continue;
        if(site.knownGone) {
            emit(frame,mesh.debris,{},{});
            continue;
        }
        emit(frame,mesh.intact,{},{});
        if(to>=0 && !battle.street[to].knownGone) emit(frame,mesh.cable,{},{});
        if(battle.night && battle.streetLightOn(i)) emit(frame,mesh.lens,{},{});
    }
    for(const auto& lot:world.cityLots) {
        const auto& city=battle.city[lot.index];
        const auto center=plots[lot.index].center;
        if(!frustum.intersects(center,68.f)) continue;
        const bool seen=battle.cityVisible(0,lot.index);
        int stage=seen?city.stage():city.knownStage;
        if(city.depot && stage!=3) {
            drawDepot(frame,world,battle,lot.index);
            continue;
        }
        if(city.bridge && seen && !city.open && city.progress>0)
            stage=city.progress<.5f?1:2;
        emit(frame,lot.stages[stage],{},{});
    }
    for(const auto& mine:battle.mines) if(battle.allied(0,mine.team) && frustum.intersects(mine.pos,4.f))
        emit(frame,fleet[variant(mine.team)].mine,T(mine.pos),{3,0,float(mine.team),2});
    for (const auto& building:battle.buildings) {
        // Include towers, construction gantries and off-screen shadow casters.
        if (!frustum.intersects(building.pos,58.f)) continue;
        if(!battle.allied(0,building.team) && !battle.canSee(0,building.pos))continue;
        const auto team=building.team;
        const auto& model=outpost.structures[variant(team)][int(building.type)];
        const auto& type=spec(building.type);
        const auto h=type.half;
        const Vec3 p=building.pos;
        const bool complete=building.progress>=1.f;
        const bool powered=complete && !building.disabled && !battle.lowPower(team);
        const bool dark=building.disabled || (complete && (type.range>0 || factionSite(building.type) ||
            building.type==Structure::CounterBattery) && !powered);
        const Vec4 tint{3,0,float(team),dark?-1.f:1.f};
        const Mat4 origin=siteTransform(p,building.type,building.yaw);
        // As each floor clears the site, the lattice gantry rises with it.
        const float rise=siteRise(building.type);
        const Mat4 base=origin*T(-up*((1-building.progress)*rise));
        if (!complete) {
            const float top=rise*std::max(.22f,building.progress);
            emit(frame,fleet[variant(team)].scaffold,origin*Mat4::scale({h.x,top,h.z}),tint);
            if(footprint(building.type)==3) {
                // Use work progress instead of wall time. Loss of a prerequisite
                // stops the gantry in the same position as the unfinished roof.
                const float traverse=.87f*h.z*std::sin(building.progress*8*pi);
                emit(frame,beam,origin*T({0,top+.48f,traverse})*Mat4::scale({h.x,1,1}),tint);
            }
        }
        emit(frame,model.body,base,tint);
        const auto doctrine=battle.settings.doctrine[team];
        const Mat4 deck=complete?base:base*T(-up*(3.f*(1.f-building.progress)));
        dressSite(frame,building.type,doctrine,deck,tint,true,complete && building.disabled,time);
        if (!model.moving.indexCount) continue;
        const float phase=time+building.id*.43f;
        Mat4 motion;
        switch (building.type) {
            case Structure::Silo: {
                const float fill=battle.siloFill(building);
                if(fill<=0) continue;
                motion=T(up*1.78f)*Mat4::scale({1,fill,1})*T(-up*1.78f);
                break;
            }
            case Structure::Wall: case Structure::WireWall:
                if(complete && building.hp<building.maxHp*.66f)
                    motion=T(-up*(building.hp<building.maxHp*.33f?2.45f:1.24f))*rz(.078f);
                break;
            case Structure::Power: motion=ry(complete && !building.disabled?phase*4.7f:0); break;
            case Structure::Jammer: case Structure::Reactor: case Structure::Tech:
            case Structure::Radar: motion=ry(powered?phase*1.34f:0); break;
            case Structure::RelayPost: motion=ry(powered?phase*.76f:0); break;
            case Structure::CounterBattery: motion=ry(powered?phase*1.16f:0); break;
            case Structure::Forge:
                if(powered) motion=T(-up*(.96f*(1.f-std::cos(phase*2.15f))));
                break;
            case Structure::SalvageYard: motion=ry(powered?1.15f*std::sin(phase*.55f):0.f); break;
            case Structure::Refinery:
                if(powered) motion=T(impeller)*ry(phase*2.35f)*T(-impeller);
                break;
            case Structure::Factory:
                if(complete && !building.disabled && !building.queue.empty()) {
                    // The slide crosses the bay once per job. A blocked exit
                    // leaves it at the far end. Backup power slows both axes.
                    const float job=saturate(building.queue.front().progress);
                    motion=T(up*(1.72f*std::sin(job*10*pi)));
                    emit(frame,tooling,base*T({11.64f*(job-.5f),9.78f,-7.12f}),tint);
                }
                break;
            case Structure::Shipyard:
                if (powered) motion=T(right*(3.52f*std::sin(phase*.82f)));
                break;
            case Structure::Turret: case Structure::Cannon: case Structure::Missile:
            case Structure::FlameTurret: case Structure::RotaryBattery:
            case Structure::Flak: case Structure::LaserTower:
                motion=ry(-building.yaw);
                break;
            default: break;
        }
        emit(frame,model.moving,base*motion,tint);
        if (model.barrel.indexCount) {
            const auto gun=barrelPose(building.type,building.pitch,building.recoil);
            const float spin=powered && (building.target>=0 || building.recoil>0)?time*14.f:0.f;
            emitBattery(frame,outpost,model,building.type,base*motion*gun,tint,spin);
        }
    }
    for(int i=0;i<2;++i) {
        const auto& yard=battle.works[i];
        if(!yard.active || !frustum.intersects(yard.pos,36.f) || !battle.canSee(0,yard.pos)) continue;
        const auto type=worksType(i);
        const auto& model=outpost.structures[0][int(type)];
        const auto base=siteTransform(yard.pos,type,0.f);
        const Vec4 neutral{3,0,-1,-1};
        emit(frame,model.body,base,neutral);
        if(model.moving.indexCount) emit(frame,model.moving,base,neutral);
    }
    for (const auto& r:battle.relays) {
        if (!frustum.intersects(r.pos,42.f)) continue;
        const int holder=battle.canSee(0,r.pos)?r.owner:-1;
        const auto& drill=outpost.drills[holder<0?2:variant(holder)];
        const auto base=T(r.pos);
        const Vec4 tint{3,0,float(holder),1};
        emit(frame,drill.body,base,tint);
        emit(frame,drill.moving,base*ry(r.pos.x*.33f+time*(holder<0?.31f:1.75f)),tint);
    }
    for (const auto& ore:battle.fields) {
        if (!frustum.intersects(ore.pos,16.f)) continue;
        const float yaw=float(hash32(int(ore.pos.x),int(ore.pos.z))&3)*(.5f*pi);
        const auto site=groundFrame(ore.pos,yaw,battle.ground());
        const auto i=size_t(&ore-battle.fields.data());
        const int amount=i<battle.knownOre.size()?battle.knownOre[i]:ore.amount;
        if(amount>=0 && battle.explored(0,ore.pos))
            emit(frame,outpost.deposit(amount,ore.initial,ore.rich),site,{5,0,0,0});
    }
    for (const auto& u:battle.units) {
        // Retain off-screen casters within the longest ground shadow.
        if (!frustum.intersects(u.pos,48.f)) continue;
        if (!battle.allied(0,u.team) && !battle.canSeeUnit(0,u)) continue;
        const auto doctrine=battle.settings.doctrine[u.team];
        drawUnit(frame,world,u,battle.ground(),time,camera.ppm()>10 && frustum.intersects(u.pos,18.f),doctrine);
        if(doctrine==Doctrine::Caravan && u.refitPad>=0) {
            const auto* truck=battle.find(u.refitPad);
            if(truck && truck->role==Role::RepairTruck && battle.canSeeUnit(0,*truck))
                emit(frame,deployedBay,groundFrame(truck->pos,truck->baseYaw,battle.ground()),
                     {3,truck->hurt,float(truck->team),2});
        }
        if(u.role==Role::Carrier) if(const auto* load=battle.airlift(u.id)) {
            // Assemble the carried rig on its normal footing first. Raise the
            // entire set of parts, including independently grounded wheels.
            Unit suspended=*load;
            suspended.pos=onGround(battle.ground(),u.pos);
            suspended.yaw=suspended.baseYaw=u.baseYaw;
            suspended.velocity={};
            const auto first=frame.draws.size();
            drawUnit(frame,world,suspended,battle.ground(),time,false,battle.settings.doctrine[suspended.team]);
            const float length=std::min(11.9f,std::max(3.f,u.pos.y-suspended.pos.y-.28f));
            const Mat4 offset=T(u.pos-suspended.pos-up*length);
            for(auto i=first;i<frame.draws.size();++i) frame.draws[i].model=offset*frame.draws[i].model;
            emit(frame,fleet[variant(u.team)].sling,T(u.pos)*ry(-u.baseYaw)*Mat4::scale({1,length-1.f,1}),
                {3,0,float(u.team),2});
        }
    }
    for (const auto* events:{&battle.effects,&battle.remains}) for (const auto& e:*events)
        if (e.kind==Fx::Wreck && (battle.allied(0,e.team) || battle.canSee(0,e.to)) &&
            e.age<e.restLifetime() && frustum.intersects(e.to,64.f))
            drawWreck(frame,world,battle,e);
}

void Models::drawWreck(Frame& frame,const WorldData& world,const Battle& battle,const Effect& e) const {
    const bool site=e.structure!=Structure::Count;
    const float fade=smoothstep(e.restLifetime()-1.55f,e.restLifetime(),e.age);
    if(e.fallenSoldier()) {
        // Keep all five original meshes connected. Lower the pelvis as the
        // body rolls onto its pack, spreading the knees on either side.
        const auto& f=fleet[variant(e.team)];
        const auto& soldier=f.troops[soldierIndex(e.role)];
        const float k=smoothstep(0.f,.44f,e.age), swing=.5f-.5f*std::cos(k*pi);
        const float bias=std::sin(e.from.x*12.61f+e.from.z*9.37f);
        const auto ground=groundFrame(onGround(battle.ground(),e.from),e.yaw+(.53f*bias)*k,battle.ground());
        const auto hip=ground*T({0,1.81f-1.42f*k,.32f*k})*rx((pi*.5f-.038f)*swing);
        const Vec4 tint{3,-fade,float(e.team),.18f};
        const auto body=hip*rz(.23f*k*bias)*T(-up*1.81f);
        emit(frame,soldier.body,body,tint,fade<.5f);
        if(e.role==Role::Grenadier)
            emit(frame,soldier.barrel,body*T({.61f,2.86f,0})*rx(-.91f*k),tint,fade<.5f);
        for(float side:sides) {
            const float bend=k*(.36f+side*.17f*bias);
            const auto leg=hip*T({side*.251f,0,0})*rz(side*(.21f+.12f*bias)*k)*rx(.49f*bend);
            emit(frame,soldier.moving,leg,tint,fade<.5f);
            emit(frame,f.boot,leg*T(-up*.9f)*rx(-bend),tint,fade<.5f);
        }
        return;
    }
    size_t first=frame.draws.size();
    if (site) {
        const auto& parts=fleet[variant(e.team)].debris[int(e.structure)];
        const auto& model=outpost.structures[variant(e.team)][int(e.structure)];
        const float build=saturate(e.phase);
        if (build==0.f) return;
        const Vec3 position=e.from-up*((1-build)*siteRise(e.structure));
        const auto base=siteTransform(position,e.structure,e.yaw);
        const Vec4 tint{3,0,float(e.team),1};
        if (e.age<1.6f && parts.front().indexCount) {
            const auto& box=bounds.at(parts.front().firstIndex);
            const float buckle=smoothstep(.08f,.83f,e.age);
            const float drop=smoothstep(.28f,1.56f,e.age);
            const float tilt=(.15f*buckle)*(1.f-drop)*std::sin(e.from.z+e.from.x);
            const auto core=T(-up*((box.hi.y+1.f)*drop))*base*rz(tilt);
            emit(frame,parts.front(),core,tint);
            first=frame.draws.size();
        }
        for (size_t j=1;j<parts.size();j++)
            if (bounds.at(parts[j].firstIndex).hi.y+position.y>e.from.y)
                emit(frame,parts[j],base,tint);
        const auto mount=model.barrel.indexCount ? T(position)*ry(-e.yaw) : base;
        emit(frame,model.moving,mount,tint);
        if (model.barrel.indexCount)
            emitBattery(frame,outpost,model,e.structure,mount*barrelPose(e.structure,batteryRestPitch(e.structure),0),tint);
    } else {
        Unit u{};
        u.role=e.role;
        u.team=e.team;
        u.design=e.design;
        u.kit=orderType(e.role,e.design).kit;
        u.pos=e.from;
        u.yaw=e.yaw;
        u.baseYaw=e.baseYaw;
        u.phase=e.phase;
        if(u.role==Role::AtlasLauncher || counterTruck(u.role)) {
            u.deployment=e.extent.x;
            u.rearmTicks=e.extent.y>0?1:0;
        }
        // Recreate the destroyed machine from its saved loadout. Lock its
        // animation at the instant of impact, then separate the rigid links.
        const auto doctrine=e.team>=0 && e.team<maxPlayers?battle.settings.doctrine[e.team]:Doctrine::Standard;
        drawUnit(frame,world,u,battle.ground(),battle.time-e.age,false,doctrine);
    }
    const auto seed=hash32(int(e.from.x*80),int(e.from.z*80),e.team);
    for(size_t i=first;i<frame.draws.size();++i) {
        auto& draw=frame.draws[i];
        const auto& box=bounds.at(draw.mesh.firstIndex);
        const Vec3 origin=transformPoint(draw.model,box.center());
        const float radius=length(box.extent());
        Rng rng(hash32(seed+uint32_t(i-first)));
        const bool bot=!site && robotInfantry(e.role);
        // Support failure travels up the structure. Heavy sections fold
        // close to the foundation while small fittings can fly clear.
        const float delay=site?std::clamp((origin.y-e.from.y)*.028f,0.f,.56f)+.065f*float((i-first)%4):0.f;
        const float elapsed=std::max(0.f,e.age-delay);
        const float impulse=site?lerp(1.34f,.23f,smoothstep(1.f,6.f,radius)):bot?.62f:1.35f;
        const float speed=impulse*rng.range(8.f,16.f)/(1.f+.12f*radius);
        const float angle=rng.range(0,2*pi);
        const Vec3 direction=normalize(Vec3{origin.x-e.from.x,0,origin.z-e.from.z}+
            Vec3{std::sin(angle),0,std::cos(angle)}*2.f,right);
        const float lift=impulse*rng.range(7.f,site?21.f:16.f);
        // Kinematic debris uses a ballistic arc, a short rebound and a
        // terrain-relative resting height. Nothing enters pathfinding.
        constexpr float gravity=39;
        const float level=groundHeight(battle.ground(),origin+direction*speed)+.15f*radius;
        const float vy=std::sqrt(lift*lift+2*gravity*std::max(0.f,origin.y-level));
        const float impact=(lift+vy)/gravity;
        const float flight=std::min(elapsed,impact);
        const float bounce=std::clamp(elapsed-impact,0.f,.44f*vy/gravity);
        const float motion=flight+.4f*bounce;
        Vec3 pos=origin+direction*(motion*speed);
        pos.y+=flight*(lift-.5f*gravity*flight)+bounce*(.22f*vy-.5f*gravity*bounce);
        const float surface=groundHeight(battle.ground(),pos);
        // Once the last bounce ends, each link rests on the local slope.
        // Dither its coverage during the last 1.55 s without moving it.
        const float spin=motion*speed/(1.3f+radius*.24f);
        const auto rotation=ry(spin*rng.range(-1,1))*rx(spin)*rz(spin*rng.range(-1,1));
        float height=(site?.24f:.1f)*radius;
        if(bot) {
            // Small weapons and limbs disappear into the pavement when the
            // center of each piece is treated as its contact point.
            const auto pose=rotation*draw.model;
            const auto extent=box.extent();
            height=.85f*(std::abs(pose.col[0].y)*extent.x+std::abs(pose.col[1].y)*extent.y+
                         std::abs(pose.col[2].y)*extent.z);
        }
        pos.y=std::max(pos.y,surface+height);
        draw.model=T(pos)*rotation*T(-origin)*draw.model;
        draw.params.y=.74f*(1-smoothstep(0.f,.24f,e.age))-fade;
        if(!site) draw.params.w+=.28f*smoothstep(.1f,.53f,e.age);
        if(fade>=.5f) draw.shadow=false;
    }
}

void Models::preview(Frame& frame, Structure type, Vec3 pos, bool valid, float yaw, Doctrine doctrine) const {
    if (int(type)<0 || type>=Structure::Count) return;
    const auto& model=outpost.structures[0][int(type)];
    const Vec4 tint{4,valid?1.f:0.f,0,0};
    const Mat4 transform=T(pos)*ry(-yaw);
    emit(frame,model.body,transform,tint,false);
    dressSite(frame,type,doctrine,transform,tint,false);
    emit(frame,model.moving,transform,tint,false);
    if (model.barrel.indexCount)
        emitBattery(frame,outpost,model,type,transform*barrelPose(type,batteryRestPitch(type),0),tint,0,false);
}
} // namespace tc

