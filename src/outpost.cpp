#include "outpost.hpp"

#include "battery.hpp"
#include "core/random.hpp"
#include "mech/foundry.hpp"
#include "world/materials.hpp"

namespace tc::art {
namespace {
// A site rests at the simulation's centre height. Carry the skirt through
// the full relief of both landscapes so the downhill edge never floats.
constexpr float footingDepth=24.f;

void foundation(Kit& b, float x, float z, float top, float bevel) {
    b.plate(navy,{0,(top-footingDepth)*.5f,0},{x,(top+footingDepth)*.5f,z},bevel);
}

// Extend the pad out to the construction grid. Neighboring sites share a
// narrow drainage joint. The refinery leaves a full lane for drive-throughs.
void hardstand(Kit& b, Structure type) {
    const float h=.5f*buildCell*footprint(type)-.08f;
    const bool refinery=type==Structure::Refinery;
    const bool compact=footprint(type)==1;
    const auto concrete=tinted(Material::Concrete,{.23f,.27f,.32f});
    const float z0=refinery?(7.5f-h)*.5f:0.f;
    const float depth=h+z0;
    b.plate(concrete,{0,(.3f-footingDepth)*.5f,z0},{h,(footingDepth+.3f)*.5f,depth},.14f);
    // Break the perimeter into precast sections with low railings. The
    // center gaps face the ramp, conveyor, personnel gate or launch lane.
    for(int face=0;face<4;face++) b.at(T(back*z0)*ry(face*pi*.5f),[&]{
        const float gap=compact?.76f:refinery && face==0?5.86f:
                        face==2 && (type==Structure::HQ || type==Structure::Factory)?6.76f:2.4f;
        const float x=face%2?depth:h, z=face%2?h:depth;
        const float w=(x-.91f-gap)*.5f;
        for(float s:sides) {
            const Vec3 rail{s*(w+gap),.53f,z-.41f};
            b.plate(navy,rail,{w,.23f,.29f},.12f);
            b.plate(steel,rail+up*.25f,{w-.12f,.068f,.19f});
            b.plate(hazard,rail-right*(s*(w-.47f))+up*.33f,{.32f,.038f,.16f});
            if(!compact && !(type==Structure::HQ && face%2)) {
                for(float end:sides) b.stack(steel,rail+right*((w-.24f)*end),1.25f,.113f,.1f,5);
                b.pipe(silver,rail+up*1.14f-right*(w-.24f),rail+up*1.14f+right*(w-.24f),.087f,5);
            }
        }
        const Vec3 curb{x-.51f,.31f,z-.51f};
        b.stack(navy,curb,1.06f,.53f,.43f,6);
        b.stack(b.paint.hull,curb+up*.48f,.64f,.52f,.49f,6);
        b.stack(b.paint.lamp,curb+up*1.11f,.17f,.31f,.31f,6);
    });
    if (compact || type==Structure::HQ) return;
    // Ventilated cable galleries and sealed utility cabinets fill the space
    // between the raised machine feet and the outer retaining wall.
    for(float s:sides) {
        const float x=s*(h-2.02f);
        b.plate(navy,{x,.32f,z0},{.84f,.12f,depth-1.42f});
        for(int i=1;i<footprint(type)*6;++i) {
            const float z=(i-footprint(type)*3)*1.46f;
            if(z<z0+depth-1.f) b.plate(steel,{x,.47f,z},{.78f,.058f,.49f});
        }
        if(type!=Structure::Repair && type!=Structure::Helipad) {
            const Vec3 box{x,.55f,-h*.49f};
            b.plate(b.paint.hull,box+up*1.26f,{1.14f,1.32f,2.13f},.22f);
            b.plate(silver,box+up*2.56f,{1.17f,.13f,2.17f},.09f);
            for(int j=-2;j<=2;j++) {
                b.plate(navy,box+Vec3{0,2.72f,j*.55f},{.86f,.04f,.16f});
                b.plate(black,box+Vec3{s*1.14f,1.3f+.29f*j,0},{.037f,.08f,1.61f});
            }
        }
    }
}

// The swept vanes on the service pods read clearly from above.
void intake(Kit& b, Vec3 pos) {
    const Mat4 parent = b.transform;
    b.transform = parent * Mat4::translation(pos);
    b.turntable(black, -.1f, .24f, 2.26f, 2.2f, 24);
    b.turntable(silver, .23f, .35f, 2.22f, 2.14f, 24);
    b.turntable(black, .34f, .39f, 1.91f, 1.91f, 24);
    for (int i = 0; i < 10; ++i) {
        const Mat4 rot = toMat4(Quat::axisAngle(up, i*pi/5), pos);
        b.transform = parent * rot;
        b.color = steel;
        b.quad({.28f, .43f, .05f}, {1.65f, .43f, .66f},
               {1.84f, .49f, .04f}, {.36f, .49f, -.21f});
    }
    b.transform = parent * Mat4::translation(pos);
    b.turntable(navy, .37f, .59f, .56f, .48f);
    b.turntable(b.paint.stripe, .58f, .66f, .34f, .30f);
    b.transform = parent;
}

void servicePod(Kit& b, float side) {
    const float x = side*10.45f;
    const auto [hull, stripe, lamp] = b.paint;
    b.plate(navy, {x, 3.9f, 0}, {3.27f, 3.81f, 8.53f}, .72f);
    b.plate(hull, {x, 7.72f, 0}, {3.3f, .85f, 8.2f}, .62f);
    b.plate(stripe, {x, 6.35f, 0}, {3.31f, .31f, 8.5f}, .25f);
    for (float end : sides) {
        intake(b, {x, 8.57f, end*4.58f});
        b.plate(steel, {x, 3.24f, 8.43f*end}, {2.53f, 2.64f, .48f}, .4f);
        b.plate(black, {x, 3.41f, 8.86f*end}, {1.83f, 1.58f, .07f});
        for (int slat = -3; slat <= 3; ++slat)
            b.plate(slat == 3 ? lamp : navy, {x, 3.4f + slat*.44f, 8.94f*end}, {1.72f, .1f, .055f});
        b.plate(lamp, {x, 8.59f, end*7.28f}, {1.91f, .05f, .14f});
    }
    // Copper coolant pipes bend down into the service duct.
    for (float dz : {-.71f, 0.f, .71f}) {
        const Vec3 points[]{{x - side*2.35f, 8.43f, dz}, {x - side*2.01f, 9.02f, dz},
                            {x + side*2.01f, 9.02f, dz}, {x + side*2.35f, 8.43f, dz}};
        b.color = copper;
        b.tube(points, .22f, 8);
    }
    for (float z : {-5.6f, 0.f, 5.6f}) {
        b.plate(steel, {side*13.4f, 3.6f, z}, {.59f, 3.55f, 1.24f}, .5f);
        b.plate(hull, {side*13.8f, 3.7f, z}, {.2f, 2.14f, .72f}, .15f);
    }
}

// The apron and its identification lights end at the hardstand joint.
void launchBay(Kit& b) {
    const auto [hull, stripe, lamp] = b.paint;
    b.plate(navy, {0, .34f, -11.94f}, {6.72f, .15f, 2.92f}, .12f);
    for (int i = 0; i < 5; ++i)
        b.plate(steel, {0, .5f, -9.63f - i*1.14f}, {6.1f, .018f, .51f});
    for (float side : sides) {
        b.plate(hazard, {side*5.1f, .54f, -11.94f}, {.095f, .012f, 2.76f});
        for (int i = 0; i < 4; ++i)
            b.plate(lamp, {side*6.39f, .51f, -9.93f - 1.33f*i}, {.19f, .03f, .42f});
        b.plate(hull, {side*6.84f, 5.12f, -7.87f}, {.93f, 5.1f, 1.11f}, .4f);
        b.plate(lamp, {side*6.69f, 5.29f, -8.97f}, {.2f, 3.81f, .03f});
        for (int i = 0; i < 6; ++i)
            b.plate(i == 3 ? steel : navy, {side*2.91f, 1.14f + i*1.59f, -7.08f},
                    {2.8f, .76f, .26f}, .17f);
        b.plate(stripe, {side*5.56f, 5, -7.36f}, {.14f, 4.64f, .03f});
        b.plate(lamp, {side*.38f, 5, -7.36f}, {.072f, 1.44f, .03f});
    }
    for (int i = 0; i < 3; ++i) {
        const Vec3 tip{0, .55f, -10.82f - 1.73f*i}, tail = tip + back*.48f;
        const Vec3 a{2.57f, 0, 1.02f}, c{-a.x, 0, a.z};
        b.color = i == 2 ? lamp : stripe;
        b.quad(tip, tail, tail+a, tip+a);
        b.quad(tip, tip+c, tail+c, tail);
    }
    b.plate(steel, {0, 10.77f, -7.78f}, {8.41f, .79f, 1.18f}, .36f);
    b.plate(lamp, {0, 10.47f, -8.99f}, {5.87f, .12f, .01f});
}

void controlTower(Kit& b) {
    const auto [hull, stripe, lamp] = b.paint;
    b.plate(navy, {0, 12.22f, 4.37f}, {6.62f, .71f, 3.09f}, .49f);
    b.plate(hull, {0, 12.91f, 4.37f}, {7.23f, .38f, 3.68f}, .33f);
    b.plate(black, {0, 13.94f, 4.37f}, {6.65f, .69f, 3.19f}, .32f);
    for (float side : sides)
        for (int i = -3; i <= 3; ++i)
            b.plate(lamp, {i*1.7f, 13.94f, 4.37f + side*3.2f}, {.71f, .28f, .025f});
    b.plate(stripe, {0, 14.94f, 4.37f}, {7.1f, .42f, 3.58f}, .37f);
    b.plate(steel, {0, 15.43f, 4.37f}, {3.56f, .21f, 2.45f}, .17f);
    for (int i = -4; i <= 4; ++i) b.plate(black, {.7f*i, 15.66f, 4.37f}, {.2f, .04f, 1.87f});
    for (float x : {4.68f, 5.95f}) {
        const Vec3 foot{x, 15.33f, 5.2f};
        const Vec3 head = foot + up*(x < 5 ? 2.81f : 4.16f);
        b.pipe(navy, foot, foot + up*1.09f, .34f);
        b.pipe(silver, foot, head, .115f);
        b.pipe(lamp, head, head + up*.36f, .18f);
    }
    // A flared receiver with a feed horn held on three struts.
    const Vec3 focus{-5.08f, 16.4f, 4.3f};
    b.pipe(navy, focus - up*1.24f, focus, .63f);
    const auto parent = b.transform;
    b.transform = parent * toMat4(Quat::axisAngle(right, -.62f), focus);
    const Vec2 profile[]{{.08f, -.1f}, {.95f, .16f}, {1.85f, .83f}, {1.85f, 1.06f},
                         {.95f, .42f}, {.08f, .16f}};
    b.color = silver;
    b.lathe(profile, 20, .64f);
    for (int i = 0; i < 3; ++i) {
        const float a = i*2*pi/3;
        b.pipe(navy, {1.77f*std::cos(a), .95f, 1.77f*std::sin(a)}, up*2.07f, .07f);
    }
    b.turntable(lamp, 1.83f, 2.25f, .31f, .24f);
    b.transform = parent;
}

MeshRange headquarters(WorldData& world, int team) {
    Kit b(team);
    hardstand(b,Structure::HQ);
    foundation(b,14,9,.42f,.34f);
    b.plate(black, {0, 5.82f, .53f}, {7.69f, 5.52f, 7.38f}, .36f);
    b.plate(b.paint.hull, {0, 11.36f, .21f}, {8.16f, .55f, 8.52f}, .47f);
    for (float side : sides) {
        servicePod(b, side);
        b.plate(b.paint.stripe, {side*6.81f, 11.92f, -3.55f}, {.36f, .026f, 3.93f});
        b.plate(b.paint.lamp, {side*7.54f, 11.92f, -3.55f}, {.12f, .026f, 3.93f});
        b.plate(steel, {side*6.73f, 5.56f, 8.02f}, {.88f, 5.43f, .92f}, .42f);
        b.plate(b.paint.hull, {side*3.01f, 5.76f, 8.03f}, {2.79f, 4.33f, .48f}, .32f);
        for (int i = 0; i < 6; ++i)
            b.plate(i == 5 ? b.paint.lamp : navy, {side*3.01f, 2.47f + 1.23f*i, 8.52f}, {2.17f, .28f, .12f});
    }
    // The same identification stencil as the corresponding Titan chassis.
    mech::Tool stencil(team != 0, false);
    stencil.b.transform = b.transform * Mat4::fromBasis(-right, back, up, {0, 11.945f, -3.64f});
    stencil.serial({}, 6.25f, team ? 42 : 7, b.paint.stripe);
    b.mesh.append(stencil.b.mesh);
    launchBay(b);
    controlTower(b);
    return b.appendTo(world);
}

// A common footing ties the different production buildings to one faction.
// The skirts extend into the soil where the pad meets a hillside.
void footing(Kit& b, Vec3 h) {
    foundation(b,h.x,h.z,.58f,.39f);
    b.plate(steel,{0,.59f,0},{h.x-.22f,.19f,h.z-.22f},.12f);
    for (float end : sides) {
        b.plate(b.paint.hull,{0,.42f,end*(h.z-.13f)},{h.x-.77f,.18f,.12f});
        for (float side : sides) {
            Vec3 p{side*(h.x-.71f),.7f,end*(h.z-.72f)};
            b.plate(black,p,{.59f,.24f,.56f},.13f);
            b.plate(b.paint.lamp,p+up*.25f,{.4f,.04f,.16f});
        }
    }
}

void tank(Kit& b, Vec3 p, float r, float height, Color paint) {
    b.at(T(p),[&]{
        b.turntable(navy,0,.7f,r*1.04f,r);
        b.turntable(paint,.68f,height-.48f,r,r,20);
        for (float y : {.92f,height*.6f,height-.68f})
            b.turntable(steel,y,y+.17f,1.045f*r,1.045f*r,20);
        b.turntable(silver,height-.48f,height,r,.65f*r,20);
        b.turntable(navy,height,height+.25f,.53f*r,.48f*r);
        b.turntable(b.paint.lamp,height+.25f,height+.29f,.22f*r,.22f*r);
    });
}

void reactor(Kit& b, Kit& rotor) {
    b.turntable(navy,.64f,2.38f,3.8f,3.47f,20);
    b.turntable(b.paint.lamp,2.38f,2.65f,3.44f,3.44f,20);
    // Waisted cooling tower, reinforced rim and exposed turbine.
    constexpr Vec2 shell[]{{3.67f,2.65f},{3.47f,3.5f},{2.69f,6.4f},{2.51f,8.2f},
                           {2.61f,9.6f},{2.97f,11.46f},{2.66f,11.46f},{2.28f,9.27f}};
    b.color=ivory;
    b.lathe(shell,24);
    b.turntable(b.paint.hull,2.79f,4.35f,3.75f,3.35f,24);
    b.turntable(b.paint.hull,9.94f,11.14f,2.73f,2.97f,24);
    b.turntable(black,11.04f,11.18f,2.71f,2.71f,24);
    b.turntable(b.paint.lamp,11.18f,11.2f,2.54f,2.54f,24);
    for (int i=0;i<8;i++) rotor.at(ry(i*pi/4),[&]{
        rotor.plate(navy,{1.27f,11.38f,.16f},{1.19f,.12f,.29f},.09f);
    });
    rotor.turntable(steel,11.17f,11.81f,.81f,.6f);
    for (float s:sides) {
        b.plate(b.paint.hull,{4.48f*s,2.09f,0},{1.21f,1.42f,3.45f},.36f);
        for (float z:{-2.f,0.f,2.f}) {
            Vec3 insulator{4.48f*s,3.47f,z};
            b.stack(steel,insulator,2.14f,.38f,.38f);
            for (int i=0;i<5;i++) b.stack(copper,insulator+up*(.46f*i),.24f,.72f,.66f);
            b.stack(b.paint.lamp,insulator+up*2.15f,.29f,.37f,.29f);
        }
    }
}

void refinery(Kit& b,Kit& rotor) {
    b.stack(steel,impeller-up*.74f,.79f,1.98f,1.94f,12);
    b.stack(black,impeller,.13f,1.81f,1.81f,12);
    rotor.stack(b.paint.hull,impeller+up*.14f,.58f,.57f,.44f,8);
    for(int i=0;i<5;++i) rotor.at(T(impeller)*ry(2*pi*i/5),[&]{
        rotor.plate(i?silver:b.paint.stripe,{1.07f,.36f,.18f},{.58f,.13f,.26f});
    });
    const auto [hull,stripe,lamp]=b.paint;
    for (float z : {-3.13f,3.13f}) {
        tank(b,{-5.26f,.72f,z},2.71f,6.18f,hull);
        b.cable(copper,{{-5.26f,7,z},{-5.26f,7.92f,z},{-4.27f,8.83f,z},
                       {1.86f,8.83f,z},{2.57f,7.96f,z},{2.57f,4,z}},.29f);
    }
    b.plate(steel,{2.98f,3.05f,.57f},{4.85f,2.44f,5.63f},.48f);
    for (int i=0;i<3;i++) {
        const float h=i==1 ? 9.16f:7.23f;
        const Vec3 p{-.04f+i*3.1f,5.44f,2.38f};
        b.stack(navy,p,h,1.35f,.86f,16);
        b.stack(stripe,p+up*(h-2.37f),1.96f,1.05f,1,16);
        b.stack(hull,p+up*(h-1.6f),.65f,1.08f,1.1f,16);
        b.stack(silver,p+up*(h-.43f),.61f,1.16f,1.13f,16);
        b.stack(black,p+up*(h+.17f),.06f,.86f,.86f);
        b.stack(tinted(Material::SignalAmber),p+up*(h+.22f),.04f,.54f,.54f);
        b.plate(hull,{p.x,3,-5.24f},{1.39f,2.28f,.47f},.26f);
        for (int j=0;j<4;j++) b.plate(j==3?lamp:navy,{p.x,2.f+j*.71f,-5.74f},{1.04f,.17f,.07f});
    }
    intake(b,{6.25f,5.49f,-2.14f});
    // The vehicle stops on a ground-projected chevron apron. Stoop beams,
    // guide lamps and conveyor rollers mark the receiving door even at night.
    b.plate(navy,{0,2.44f,6.45f},{4.32f,2.24f,.59f},.33f);
    b.plate(black,{0,2.12f,7.06f},{3.44f,1.39f,.04f});
    for (float s:sides) {
        b.plate(hull,{3.94f*s,2.71f,6.81f},{.58f,2.24f,.47f},.21f);
        for (int j=0;j<4;j++) b.plate(j==3?lamp:hazard,{3.94f*s,1.48f+j*.79f,7.31f},{.38f,.19f,.04f});
    }
    for (int i=0;i<5;i++)
        b.pipe(i&1?steel:silver,{-3.21f,1.17f+i*.41f,7.13f},{3.21f,1.17f+i*.41f,7.13f},.176f);
    b.plate(hazard,{0,4.27f,7.22f},{4.54f,.61f,.48f},.19f);
    for (int j=-3;j<=3;j++) b.at(T({1.18f*j,4.27f,7.71f})*rz(-.46f),[&]{
        b.plate(black,{},{.24f,.57f,.033f});
    });
    for (float s:sides) b.plate(lamp,{2.16f*s,4.84f,7.13f},{.76f,.094f,.23f});
}

void barracks(Kit& b) {
    // Twin prefabricated arches, each with a recessed personnel door.
    for (float side:sides) {
        const float x=side*2.66f;
        b.plate(navy,{x,2.29f,0},{2.34f,1.66f,4.24f},.22f);
        b.pipe(b.paint.hull,{x,3.87f,-4.19f},{x,3.87f,4.19f},2.35f,22);
        for (float z : {-3.83f,-1.34f,1.34f,3.83f})
            b.pipe(z<0?b.paint.stripe:steel,{x,3.87f,z-.14f},{x,3.87f,z+.14f},2.45f,22);
        for (float end:sides) {
            b.plate(steel,{x,2.62f,4.27f*end},{1.62f,1.95f,.21f},.19f);
            b.plate(black,{x,2.3f,4.52f*end},{1.3f,1.66f,.07f});
            b.plate(b.paint.lamp,{x,4.31f,4.54f*end},{1.24f,.13f,.06f});
            b.plate(b.paint.hull,{x,2.21f,4.61f*end},{1.06f,1.41f,.08f});
            b.plate(navy,{x,2.94f,4.72f*end},{.82f,.29f,.03f});
        }
    }
    b.pipe(steel,{0,.7f,3.54f},{0,8.41f,3.54f},.11f);
    b.plate(b.paint.hull,{1.36f,7.55f,3.54f},{1.36f,.81f,.055f});
    b.plate(b.paint.stripe,{1.18f,7.56f,3.54f},{.24f,.81f,.059f});
}

void workshop(Kit& b, Kit& press) {
    // A transverse slide carries the visible tooling outside the press bay.
    b.plate(navy,{0,9.79f,-6.29f},{7.8f,.39f,.49f});
    b.plate(silver,{0,9.91f,-6.82f},{7.74f,.11f,.08f});
    for(float side:sides) {
        b.plate(steel,{side*7.11f,9.52f,-6.49f},{.67f,.68f,.89f});
        b.plate(b.paint.stripe,{side*7.11f,10.26f,-6.49f},{.65f,.09f,.87f});
    }
    // The press travels vertically on two guide rails inside the gantry.
    const auto [hull,stripe,lamp]=b.paint;
    b.plate(black,{0,.75f,0},{5.59f,.19f,6.63f});
    for (float s:sides) {
        const float x=6.9f*s;
        b.plate(hull,{x,3.12f,0},{2.06f,2.62f,6.52f},.52f);
        b.plate(steel,{x,5.74f,0},{1.82f,.16f,6.09f},.13f);
        for (int j=0;j<7;j++) b.plate(navy,{x,5.94f,1.86f+j*.52f},{1.24f,.09f,.13f});
        for (float z:{-4.88f,.8f}) {
            b.plate(navy,{x,4.96f,z},{1.48f,4.39f,.68f},.26f);
            b.plate(lamp,{x,6.43f,z-.68f},{.26f,2.36f,.05f});
        }
        b.plate(hazard,{s*3.85f,.95f,0},{.17f,.025f,6.24f});
        b.pipe(steel,{s*2.2f,5.15f,-2.1f},{s*2.2f,10.48f,-2.1f},.43f);
        press.pipe(copper,{s*2.2f,4.28f,-2.1f},{s*2.2f,7.46f,-2.1f},.66f);
    }
    // The two portals share a single crossbeam each.
    for (float z:{-4.88f,.8f}) {
        b.plate(stripe,{0,9.11f,z},{8.27f,.71f,.75f},.29f);
        for (int i=-4;i<=4;i++) b.plate(steel,{1.56f*i,9.12f,z+.76f},{.41f,.35f,.06f});
    }
    b.plate(hull,{0,9.63f,-2.1f},{4.04f,.64f,3.46f},.41f);
    intake(b,{0,10.27f,-2.1f});
    press.plate(steel,{0,4.81f,-2.1f},{3.57f,.68f,2.48f},.31f);
    press.plate(lamp,{0,4.06f,-2.1f},{3.13f,.13f,2.21f});
    b.plate(hull,{0,3.06f,4.67f},{4.93f,2.47f,2.02f},.4f);
    b.plate(black,{0,3.87f,6.69f},{4.23f,1.08f,.1f});
    for (int i=-2;i<=2;++i) b.plate(lamp,{1.63f*i,3.89f,6.81f},{.56f,.29f,.05f});
}

void silo(Kit& b,Kit& level) {
    tank(b,{0,.7f,0},3.49f,8.35f,b.paint.hull);
    for (int j=0;j<12;++j) b.at(ry(j*pi/6),[&]{
        b.plate(j%3==0?b.paint.stripe:steel,{0,4.93f,3.49f},{.17f,3.55f,.19f});
        if(j%3==0)b.plate(b.paint.lamp,{0,8.33f,3.72f},{.1f,.18f,.05f});
    });
    // The amber strip rises against a quarter-scale behind protective rails.
    for(int k=0;k<4;++k) {
        const auto a=ry((2*k+1)*pi/4);
        b.at(a,[&]{
            b.plate(navy,{0,4.92f,3.65f},{.87f,3.42f,.17f},.13f);
            b.plate(black,{0,4.92f,3.83f},{.68f,3.17f,.044f});
            for(float s:sides)b.pipe(silver,{s*.81f,1.52f,3.81f},{s*.81f,8.37f,3.81f},.088f);
            for(int j=0;j<=4;++j)
                b.plate(ivory,{0,1.78f+j*1.57f,3.99f},{.72f,.063f,.043f});
        });
        level.at(a,[&]{
            level.plate(tinted(Material::Neon,{1.f,.47f,.022f}),{0,4.92f,3.91f},{.59f,3.14f,.04f});
        });
    }
    for(int j=0;j<8;++j)b.at(ry(j*pi/4),[&]{
        b.plate(hazard,{0,9.12f,2.1f},{.17f,.064f,.32f});
    });
}

void reflector(Kit& dish) {
    dish.turntable(navy,7.9f,9.58f,1.14f,.94f);
    dish.at(T({0,9.48f,0})*rx(-.84f),[&]{
        const Vec2 surface[]{{.08f,-.2f},{2.48f,.38f},{4.47f,1.55f},{4.47f,1.89f},
                             {2.41f,.73f},{.08f,.24f}};
        dish.color=ivory;
        dish.lathe(surface,28);
        for (int i=0;i<8;i++) dish.at(ry(i*pi/4),[&]{
            dish.pipe(steel,{0,-.2f,0},{0,.38f,2.53f},.1f);
            dish.pipe(steel,{0,.38f,2.53f},{0,1.69f,4.46f},.1f);
            if (!(i%2)) dish.pipe(navy,{0,1.7f,4.35f},{0,4.4f,0},.09f);
        });
        dish.turntable(dish.paint.hull,3.75f,4.76f,.79f,.54f);
        dish.turntable(dish.paint.lamp,4.76f,5.17f,.53f,.31f);
    });
}

void scanner(Kit& b, Kit& dish) {
    b.turntable(navy,.62f,6.03f,3.54f,1.82f,8);
    b.turntable(b.paint.hull,5.89f,6.82f,2.53f,2.53f,8);
    b.turntable(b.paint.lamp,6.82f,7.13f,2.34f,2.34f);
    b.turntable(steel,7.13f,7.93f,2.3f,1.39f);
    for (int i=0;i<4;i++) b.at(ry(i*pi/2),[&]{
        b.pipe(b.paint.stripe,{0,.76f,4.28f},{0,6.06f,2.01f},.31f);
    });
    reflector(dish);
}

void pad(Kit& b, bool medical) {
    b.turntable(black,.74f,1.08f,medical?5.7f:6.62f,medical?5.4f:6.34f,24);
    b.turntable(steel,1.08f,1.15f,medical?5.05f:5.94f,medical?5.05f:5.94f,24);
    for (int i=0;i<24;i++) b.at(ry(i*pi/12),[&]{
        b.plate(i%3==0?b.paint.lamp:b.paint.stripe,{0,1.17f,medical?4.71f:5.6f},
                {medical?.49f:.64f,.031f,.12f});
    });
    if (medical) {
        const auto green=tinted(Material::Neon,{.034f,.95f,.25f});
        b.plate(green,{0,1.17f,0},{.86f,.04f,3.15f});
        b.plate(green,{0,1.19f,0},{3.15f,.04f,.86f});
    } else b.plate(ivory,{0,1.19f,0},{2.25f,.04f,.54f});
    for (float s:sides) {
        if (!medical) b.plate(ivory,{2.22f*s,1.18f,0},{.5f,.04f,3.44f});
        for (float e:sides) {
            Vec3 p{5.7f*s,.7f,4.52f*e};
            b.plate(b.paint.hull,p+up*.62f,{1.14f,.72f,1.27f},.23f);
            if (medical) {
                Vec3 joint=p+up*3.35f, tip=joint+Vec3{-1.82f*s,.42f,-.89f*e};
                b.pipe(steel,p,joint,.36f);
                b.pipe(hazard,joint,tip,.43f);
                b.pipe(b.paint.lamp,tip,tip-up*.83f,.32f);
            } else b.stack(b.paint.lamp,p+up*1.35f,.48f,.33f,.21f);
        }
    }
}

void shipyard(Kit& b, Kit& hook) {
    // The foundation ends at the slipway so the water between the piers
    // reaches the sloped ramp. Local -Z always faces the launch channel.
    b.at(T(back*6.12f),[&]{foundation(b,9.92f,3.8f,.92f,.27f);});
    b.plate(steel,{0,1.01f,5.64f},{8.69f,.145f,3.12f});
    b.at(T(back*2.12f+up*.48f)*rx(-.235f),[&]{
        b.plate(navy,{0,0,0},{5.21f,.31f,3.91f});
        for (int i=-3;i<=3;i++)
            b.plate(steel,{0,.36f,i*1.06f},{5.17f,.07f,.17f});
    });
    for (float side:sides) {
        const float x=6.83f*side;
        b.at(T(right*side*7.42f),[&]{foundation(b,2.49f,9.87f,1.03f,.25f);});
        for(int i=-4;i<=4;i++) b.plate(steel,{side*9.29f,1.06f,i*2.13f},{.49f,.11f,.92f});
        b.plate(b.paint.hull,{x,1.69f,0},{1.93f,1.1f,8.86f},.51f);
        b.plate(steel,{x,2.77f,0},{1.78f,.24f,8.49f},.17f);
        for (int i=-4;i<=4;i++) {
            b.plate(hazard,{x-1.54f*side,3.04f,i*1.82f},{.16f,.06f,.48f});
            b.pipe(black,{x-1.96f*side,1.45f,i*1.82f},{x-2.37f*side,1.45f,i*1.82f},.53f,10);
        }
        b.stack(navy,{x,3.01f,-7.42f},1.21f,.34f,.28f);
        b.stack(tinted(side<0?Material::SignalRed:Material::SignalGreen),{x,4.22f,-7.42f},.52f,.33f,.29f);
        b.pipe(ivory,{x,3.035f,-7.5f},{x-side*.81f,3.035f,-6.14f},.12f);
        b.pipe(ivory,{x,3.035f,-7.5f},{x+side*.81f,3.035f,-6.14f},.12f);
        for (float end:sides) {
            b.stack(navy,{x,2.91f,end*5.58f},.81f,.56f,.59f);
            b.stack(b.paint.lamp,{x,3.72f,end*5.58f},.14f,.61f,.61f);
            b.pipe(copper,{x,3,2.3f+end*2.35f},{x,8,2.3f},.42f);
        }
        b.plate(hazard,{x,5.51f,2.3f},{.74f,2.71f,.58f},.24f);
    }
    b.plate(hazard,{0,8.35f,2.3f},{8.9f,.73f,.98f},.18f);
    b.plate(navy,{0,8.17f,2.3f},{7.55f,.13f,1.01f});
    for(int i=-4;i<=4;++i)
        b.at(T({1.66f*i,9.095f,2.3f})*ry(.49f),[&]{
            b.plate(navy,{},{.38f,.03f,.87f});
        });
    hook.plate(b.paint.hull,{0,8.02f,2.3f},{1.38f,1.19f,1.32f},.33f);
    for (float s:sides) hook.pipe(black,{s*.81f,7,2.3f},{0,4.27f,2.3f},.08f);
    hook.cable(silver,{{0,4.36f,2.3f},{0,3.47f,2.3f},{.74f,3.35f,2.3f},{1,3.8f,2.3f}},.14f);
}

void battery(Kit& b, Kit& mount, Kit& gun, Structure type) {
    const bool small=type==Structure::Turret, rockets=type==Structure::Missile;
    float r=small?2.95f:3.85f;
    b.turntable(navy,-footingDepth,.69f,r,r,8);
    b.turntable(steel,.69f,2.95f,r,r*.65f,8);
    b.turntable(b.paint.hull,2.95f,3.4f,r*.67f,r*.67f);
    b.turntable(b.paint.lamp,3.4f,3.64f,r*.64f,r*.64f);
    b.turntable(black,3.64f,3.98f,r*.56f,r*.56f);
    mount.plate(b.paint.hull,{0,4.94f,0},{small?1.54f:1.88f,1.04f,1.86f},.39f);
    for (float side:sides) {
        mount.plate(b.paint.stripe,{1.09f*side,5.99f,0},{.21f,.03f,1.17f});
        if (type==Structure::FlameTurret) {
            // Pressurized fuel bottles, guarded lines and armored pilot nozzle.
            const Vec3 p{side*2.08f,4.29f,.5f};
            mount.stack(navy,p,2.13f,.77f,.76f);
            mount.stack(copper,p+up*.13f,1.84f,.79f,.79f,14);
            for (float y:{.42f,1.64f}) mount.stack(hazard,p+up*y,.22f,.81f,.81f);
            mount.stack(silver,p+up*2.1f,.27f,.76f,.34f);
            mount.stack(black,p+up*2.36f,.25f,.31f,.31f);
            mount.cable(black,{p+up*2.52f,p+up*2.89f,
                {side*1.35f,7.19f,.5f},{side*.94f,6.72f,.42f},{side*.94f,5.82f,.42f}},.139f);
            for(float z:{-.55f,-2.67f}) gun.pipe(copper,{side*.59f,0,z},{side*.59f,0,z-.9f},.18f);
        } else if (rockets) {
            const auto center=right*barrelTip(type,side).x;
            gun.plate(navy,center,{1.33f,1.32f,2.48f},.26f);
            gun.plate(b.paint.hull,center,{1.36f,1.36f,1.9f},.22f);
            for (float x:sides) for (float y:sides) {
                const Vec3 tip=barrelTip(type,side,x,y);
                const Vec3 p=tip-back*tip.z;
                gun.pipe(silver,p-back*2.54f,p+back*2.54f,.56f);
                gun.pipe(black,p-back*2.62f,p+back*2.61f,.46f);
                gun.pipe(hazard,tip,p-back*2.61f,.27f);
            }
        } else if (small) {
            const Vec3 tip=barrelTip(type,side), p=right*tip.x;
            gun.pipe(navy,p,p-back*3.8f,.34f);
            gun.pipe(silver,p-back*2.86f,p-back*3.56f,.46f);
            gun.pipe(black,tip,p-back*3.8f,.23f);
        }
    }
    if (type==Structure::FlameTurret) {
        const Vec3 tip=barrelTip(type,0);
        gun.pipe(steel,-back*.12f,tip+back*.81f,.64f,12);
        gun.pipe(navy,{},-back*1.71f,.81f,12);
        gun.pipe(hazard,-back*1.72f,-back*2.29f,.77f,12);
        gun.pipe(black,tip+back*1.16f,tip+back*.12f,.96f,12);
        for (float z:{.15f,.59f,1.04f}) gun.pipe(copper,tip+back*z,tip+back*(z+.1f),.99f,12);
        gun.pipe(tinted(Material::SignalAmber),tip+back*.16f,tip+back*.04f,.68f,12);
        gun.pipe(black,tip+back*.05f,tip,.45f,12);
    } else if (type==Structure::Cannon) {
        gun.pipe(steel,-back*.12f,-back*6.92f,.47f,12);
        gun.pipe(black,{},-back*2.36f,.84f,12);
        gun.pipe(hazard,-back*2.36f,-back*2.67f,.69f,12);
        gun.plate(navy,-back*6.56f,{.81f,.74f,1.17f},.31f);
        gun.pipe(black,-back*7.73f,barrelTip(type,0),.43f);
    }
    mount.plate(b.paint.lamp,{0,5.16f,1.87f},{.82f,.16f,.045f});
}

void researchLab(Kit& b,Kit& antenna) {
    // The four cooled data vaults occupy the outer corners of the 3x3 slab.
    for(float side:sides) for(float end:sides) b.at(T({side*9.75f,0,end*8.15f}),[&]{
        b.plate(navy,{0,3.2f,0},{2.4f,2.69f,4.21f},.58f);
        b.plate(b.paint.hull,{0,5.86f,0},{2.58f,.39f,4.38f},.38f);
        b.plate(b.paint.stripe,{0,3.68f,end*4.14f},{1.93f,1.66f,.22f},.19f);
        for(int i=-2;i<=2;++i)b.plate(b.paint.lamp,{i*.68f,3.76f,end*4.39f},{.16f,1.29f,.055f});
        for(int i=0;i<8;i++)b.plate(steel,{0,6.42f,-3.22f+i*.91f},{1.92f,.16f,.31f},.13f);
    });
    for(float side:sides) for(float s:sides) {
        const float x=side*9.75f+s*1.28f;
        b.pipe(copper,{x,4,-4.05f},{x,4,4.05f},.29f);
    }
    for(float s:sides)b.plate(steel,{s*6.19f,3.23f,0},{3.47f,1.85f,2.48f},.42f);
    // Chamfered central lab, two server galleries and a scanning roof arm.
    b.plate(navy,{0,3.8f,0},{6.66f,2.77f,6.45f},.84f);
    b.plate(b.paint.hull,{0,6.63f,0},{6.85f,.57f,6.71f},.53f);
    for(float side:sides){
        b.plate(ivory,{5.66f*side,4.14f,0},{1.57f,3.37f,5.62f},.49f);
        for(int k=0;k<6;k++) {
            const float z=-4.25f+1.66f*k;
            b.plate(steel,{side*5.87f,7.53f,z},{1.14f,.22f,.62f},.13f);
            b.plate(black,{side*7.24f,4.67f,z},{.09f,1.98f,.54f});
            b.plate(b.paint.lamp,{side*7.36f,5.36f,z},{.04f,1.02f,.23f});
        }
        b.plate(black,{0,4.57f,side*6.49f},{4.28f,1.24f,.13f});
        for(int k=-3;k<=3;k++)
            b.plate(b.paint.lamp,{k*1.14f,4.68f,side*6.64f},{.48f,.65f,.04f});
    }
    b.turntable(steel,7.2f,8.f,4.45f,3.88f,24);
    b.turntable(b.paint.lamp,8,8.48f,3.67f,3.67f,24);
    b.turntable(black,8.48f,9,3.79f,3.74f,24);
    b.turntable(b.paint.hull,9,10.92f,3.38f,2.46f,16);
    b.turntable(ivory,10.92f,11.38f,2.46f,1.48f,16);
    for(float side:sides) {
        antenna.pipe(steel,{3.96f*side,8.49f,0},{2.67f*side,12.11f,0},.26f);
        antenna.plate(hazard,{2.69f*side,12.23f,0},{.46f,.34f,.45f},.14f);
    }
    antenna.plate(b.paint.stripe,{0,12.27f,0},{2.47f,.24f,.35f},.14f);
    antenna.plate(b.paint.lamp,{0,12.56f,0},{2.14f,.12f,.2f});
}
void gridReactor(Kit& b,Kit& rotor) {
    // Paired hyperboloid towers share a turbine hall and exposed hot pipes.
    for(float side:sides) b.at(T({side*7.f,0,3.8f}),[&]{
        b.turntable(navy,1.f,3.74f,5.2f,4.76f,24);
        constexpr Vec2 flue[]{{4.8f,3.7f},{4.44f,5.83f},{3.47f,9.78f},{3.37f,12.3f},
                              {4.11f,15.9f},{3.52f,15.9f},{2.9f,12.3f}};
        b.color=ivory;b.lathe(flue,24);
        b.turntable(b.paint.hull,3.74f,6.12f,4.96f,4.48f,24);
        b.turntable(b.paint.hull,14.f,15.77f,3.86f,4.22f,24);
        b.turntable(black,14.7f,15.18f,3.38f,3.57f,24);
        b.turntable(b.paint.lamp,15.18f,15.21f,2.78f,2.78f,24);
        for(int j=0;j<12;j++) b.at(ry(j*pi/6),[&]{
            b.pipe(steel,{4.83f,3.97f,0},{3.48f,10.26f,0},.117f);
            b.plate(steel,{3.98f,15.84f,0},{.23f,.23f,.37f},.08f);
        });
    });
    b.plate(navy,{0,3.72f,-6.47f},{11.91f,2.84f,4.23f},.75f);
    b.plate(b.paint.hull,{0,6.63f,-6.51f},{12.21f,.54f,4.54f},.53f);
    for(int j=-4;j<=4;j++) {
        const float x=2.49f*j;
        b.plate(silver,{x,4.19f,-10.73f},{.81f,1.88f,.28f});
        b.plate(black,{x,7.23f,-6.61f},{.9f,.16f,2.64f});
        for(int k=0;k<4;k++)b.plate(steel,{x,7.47f,-8.51f+1.23f*k},{.88f,.18f,.31f});
    }
    for(float s:sides) for(float dx:{5.36f,8.15f})
        b.cable(copper,{{dx*s,5.f,1.f},{dx*s,8.41f,-.79f},{dx*s,8.51f,-5.f},{dx*s,5.31f,-5.f}},.38f);
    b.turntable(steel,1,7.1f,2.71f,2.38f);
    for(int i=0;i<5;i++)b.turntable(i%2?b.paint.lamp:steel,7.1f+i*.79f,7.89f+i*.79f,2.31f,2.23f);
    rotor.turntable(steel,11.04f,11.43f,.91f,.86f,16);
    for(int i=0;i<8;i++)rotor.at(ry(i*pi/4),[&]{rotor.plate(steel,{1.62f,11.2f,0},{.86f,.16f,.31f});});
}
void interferenceTower(Kit& b,Kit& spin) {
    b.turntable(navy,1.f,4.38f,5.84f,4.55f,8);
    b.turntable(b.paint.hull,4.38f,5.91f,4.61f,3.96f,8);
    b.turntable(steel,5.9f,13.87f,1.84f,1.19f);
    for(int i=0;i<4;i++) b.at(ry(i*pi/2),[&]{
        b.pipe(ivory,{5.28f,1.41f,0},{1.28f,9.68f,0},.37f);
        b.plate(black,{4.66f,3.41f,0},{.5f,.83f,1.67f});
        b.plate(hazard,{5.16f,3.41f,0},{.12f,.39f,1.46f});
    });
    for(int i=0;i<3;i++) spin.at(ry(i*2*pi/3),[&]{
        spin.pipe(steel,{0,11.91f,0},{0,11.91f,3.55f},.37f);
        spin.plate(b.paint.hull,{0,11.96f,3.71f},{2.65f,3.19f,.43f},.35f);
        spin.plate(navy,{0,11.96f,4.16f},{2.35f,2.91f,.08f});
        for(int k=-3;k<=3;k++)spin.plate(k%2?b.paint.lamp:ivory,{0,11.96f+k*.76f,4.26f},{2.02f,.17f,.04f});
    });
    spin.turntable(hazard,13.87f,16.14f,.31f,.17f);
}

// A battered wall with cut corners leaves room for the four diagonal braces.
// Both rings wind clockwise as seen from the ground.
void casemate(Kit& b,Color finish,float base,float top,float bottomWidth,float topWidth) {
    const auto ring=[](float y,float w) {
        const float k=.67f*w;
        return std::vector<Vec3>{{-k,y,-w},{-w,y,-k},{-w,y,k},{-k,y,w},
                                 {k,y,w},{w,y,k},{w,y,-k},{k,y,-w}};
    };
    b.color=finish;
    b.loft({ring(base,bottomWidth),ring(top,topWidth)},true,true,.35f);
}

void bunkerSite(Kit& base,Kit& cabin,bool field) {
    const auto [hull,stripe,lamp]=base.paint;
    const auto concrete=tinted(Material::Concrete,{.44f,.42f,.37f});
    const auto armor=field?steel:concrete;
    const float w=field?3.91f:7.65f;
    const float slit=field?3.25f:4.65f, lip=field?.42f:.61f;
    const float deck=field?4.66f:6.64f;

    // The small firing cell rides on the truck in transit. Its landing frame,
    // jacks and stair remain separate so only the cell travels on the bed.
    casemate(base,navy,.28f,.86f,w*1.12f,w*1.09f);
    casemate(base,armor,.85f,field?1.55f:2.26f,w*1.1f,w*1.045f);
    casemate(cabin,armor,field?1.54f:2.25f,slit-lip,w*1.047f,w*.96f);
    casemate(cabin,black,slit-lip-.01f,slit+lip+.01f,w*.89f,w*.89f);
    casemate(cabin,navy,slit+lip,slit+lip+.23f,w,w*1.02f);
    casemate(cabin,armor,slit+lip+.22f,deck,w*1.024f,w*.91f);
    for(int face=0;face<4;++face) {
        const auto side=ry(face*pi*.5f);
        cabin.at(side,[&]{
            for(float s:sides) {
                // Twin recessed ports with an armored divider and a drip rail.
                cabin.plate(steel,{s*w*.57f,slit,w*.906f},{w*.109f,lip+.04f,w*.06f},.12f);
                cabin.plate(steel,{s*w*.26f,slit-lip,w*.95f},{w*.21f,.09f,.21f});
                cabin.plate(lamp,{s*w*.26f,slit+lip-.12f,w*.891f},{w*.097f,.053f,.045f});
            }
            cabin.plate(steel,{0,slit,w*.91f},{w*.045f,lip+.03f,w*.047f},.08f);
            cabin.plate(hull,{0,deck-.41f,w*.966f},{w*.55f,.34f,.23f},.12f);
            cabin.plate(stripe,{w*.37f,deck-.4f,w*.97f+.21f},{w*.08f,.28f,.05f});
            if(face!=0) for(float s:sides) {
                // Removable ablative plates follow the slope of each wall.
                cabin.at(T({s*w*.287f,field?2.16f:3.1f,w*1.013f})*rx(-.32f),[&]{
                    const float height=field?.48f:.72f;
                    cabin.plate(navy,{},{.246f*w,height,.09f},.068f);
                    cabin.plate(field?hull:concrete,{0,0,.087f},{.228f*w,height*.77f,.074f},.05f);
                    for(float end:sides) cabin.plate(steel,{w*.19f*end,0,.17f},{.085f,height*.62f,.046f});
                });
            }
        });
        base.at(side*ry(pi*.25f),[&]{
            const float edge=1.18f*w;
            if(field) {
                const Vec3 foot{0,.32f,edge+.28f};
                base.stack(black,foot,.37f,.73f,.71f,8);
                base.stack(silver,foot+up*.37f,1.03f,.25f,.25f);
                base.stack(hazard,foot+up*1.3f,1.09f,.43f,.43f,8);
                base.stack(navy,foot+up*2.39f,.23f,.47f,.44f,8);
                base.plate(hull,{0,2.52f,edge-.05f},{.62f,.34f,.54f},.16f);
            } else {
                // Sloped, steel-capped concrete buttresses on the permanent site.
                base.at(T({0,2.66f,edge+.26f})*rx(-.24f),[&]{
                    base.plate(concrete,{},{1.45f,2.55f,.95f},.2f);
                    base.plate(hull,{0,.15f,.93f},{.91f,1.83f,.12f},.09f);
                    base.plate(stripe,{0,.84f,1.06f},{.86f,.29f,.07f});
                    for(float s:sides) base.plate(steel,{s*1.21f,0,.94f},{.13f,2.29f,.15f});
                });
            }
        });
    }

    // Recessed blast door with split leaves, a sill and a light over the lintel.
    const float threshold=field?4.19f:8.28f, door=field?1.12f:1.75f;
    base.plate(black,{0,door+.34f,threshold},{door,door,.24f},.16f);
    for(float s:sides) {
        base.plate(navy,{s*door*.414f,door+.34f,threshold+.24f},{door*.375f,door*.83f,.08f});
        for(int i=-1;i<=1;++i)
            base.plate(steel,{s*door*.4f,door*(1+i*.506f)+.34f,threshold+.32f},
                       {door*.28f,door*.204f,.07f},.052f);
        base.plate(hazard,{s*door*.77f,door+.34f,threshold+.33f},{.061f,door*.7f,.06f});
    }
    base.plate(lamp,{0,door*2+.25f,threshold+.26f},{door*.59f,.087f,.08f});
    base.plate(steel,{0,.4f,threshold+.43f},{door,.105f,field?.32f:.9f},.09f);

    // A raised, painted roof, armored access hatch and two recessed air filters.
    casemate(cabin,navy,deck-.01f,deck+.11f,w*.84f,w*.84f);
    casemate(cabin,hull,deck+.1f,deck+.26f,w*.808f,w*.762f);
    if(!field) {
        // A recessed ventilation gallery and an offset observation cupola
        // distinguish the concrete pillbox from the truck-mounted cabin.
        cabin.at(T(up*(deck+.26f)),[&]{
            const Vec3 hatch{-1.57f,0,.46f};
            cabin.stack(navy,hatch,.29f,3.54f,3.37f,10);
            cabin.stack(steel,hatch+up*.29f,.19f,3.38f,2.93f,10);
            cabin.stack(hull,hatch+up*.48f,.1f,2.88f,2.7f,10);
            for(float s:sides) {
                for(int i=0;i<2;++i) cabin.at(T(hatch+Vec3{s*.96f,.603f,i*1.26f-.5f})*ry(s*.55f),[&]{
                    cabin.plate(stripe,{},{.91f,.037f,.31f});
                });
                cabin.plate(steel,{-.54f,.24f,s*4.74f},{3.43f,.28f,.45f},.18f);
                for(float end:sides)
                    cabin.plate(stripe,{-.54f+end*2.83f,.53f,s*4.74f},{.24f,.05f,.34f});
            }
            cabin.plate(navy,{3.68f,.12f,0},{1.47f,.19f,3.99f},.12f);
            for(float s:sides) {
                const Vec3 vent{3.69f,.32f,s*1.89f};
                cabin.plate(black,vent,{1.14f,.061f,1.66f});
                for(int i=-3;i<=3;++i)
                    cabin.plate(steel,vent+Vec3{0,.13f,.46f*i},{1.08f,.087f,.087f});
                cabin.pipe(silver,{3.69f+s*1.34f,.36f,-3.3f},{3.69f+s*1.34f,.36f,3.3f},.132f);
            }
        });
        return;
    }
    cabin.at(T(up*(deck+.26f))*Mat4::scale({w,.72f,w}),[&]{
        const Vec3 cover{0,0,.11f};
        cabin.stack(navy,cover,.27f,.366f,.345f,12);
        cabin.stack(steel,cover+up*.27f,.18f,.31f,.29f,12);
        cabin.stack(hull,cover+up*.45f,.12f,.25f,.25f,12);
        for(float s:sides) {
            cabin.plate(stripe,{s*.545f,.02f,0},{.071f,.04f,.59f});
            cabin.plate(black,{s*.216f,.032f,-.5f},{.18f,.062f,.129f});
            for(int j=-2;j<=2;j++)
                cabin.plate(steel,{s*.216f+j*.067f,.103f,-.5f},{.015f,.05f,.115f});
            // The same white chevron identifies the packed and deployed module.
            cabin.at(T({s*.116f,.59f,.12f})*ry(s*.55f),[&]{
                cabin.plate(stripe,{},{.103f,.04f,.046f});
            });
        }
    });
}

#include "faction_sites.inc"
#include "defense_sites.inc"

Assembly structure(WorldData& world, int team, Structure type) {
    Kit b(team),moving(team);
    if(type==Structure::HQ) return {headquarters(world,team),{}};
    if(type!=Structure::Shipyard && type!=Structure::WireWall && type!=Structure::SandbagBunker) hardstand(b,type);
    if (type<Structure::Turret && type!=Structure::Shipyard) footing(b,spec(type).half);
    switch (type) {
        case Structure::Bunker: case Structure::SteelBunker:
            fixedBunker(b,type==Structure::SteelBunker); break;
        case Structure::SandbagBunker: sandbagBunker(b); break;
        case Structure::WireWall: wireBarricade(b,moving); break;
        case Structure::FieldBunker: bunkerSite(b,moving,true); break;
        case Structure::RelayPost: signalStation(b,moving); break;
        case Structure::Forge: walkerForge(b,moving); break;
        case Structure::SalvageYard: reclamationYard(b,moving); break;
        case Structure::Wall: {
            const auto concrete=tinted(Material::Concrete,{.34f,.36f,.38f});
            b.plate(concrete,{0,1.07f,0},{4.97f,1.04f,4.97f},.36f);
            moving.plate(concrete,{0,2.89f,0},{4.92f,1.16f,4.92f},.27f);
            for(float s:sides) {
                for(float t:sides) {
                    const Vec3 p{s*4.08f,0,t*4.08f};
                    b.plate(steel,p+up*2.08f,{.88f,2.f,.88f},.19f);
                    b.plate(b.paint.stripe,p+up*4.11f,{.78f,.15f,.78f},.09f);
                    moving.plate(steel,{s*2.72f,4.11f,t*2.72f},{.26f,.11f,.26f});
                }
                moving.plate(b.paint.hull,{s*4.82f,3.35f,0},{.15f,.36f,3.08f},.07f);
                moving.plate(b.paint.hull,{0,3.35f,s*4.82f},{3.08f,.36f,.15f},.07f);
                moving.plate(navy,{s*1.67f,4.05f,0},{.12f,.072f,4.26f});
            }
            break;
        }
        case Structure::Tech: researchLab(b,moving); break;
        case Structure::Jammer: interferenceTower(b,moving); break;
        case Structure::Reactor: gridReactor(b,moving); break;
        case Structure::Power: reactor(b,moving); break;
        case Structure::Refinery: refinery(b,moving); break;
        case Structure::Barracks: barracks(b); break;
        case Structure::Factory: workshop(b,moving); break;
        case Structure::Silo: silo(b,moving); break;
        case Structure::Radar: scanner(b,moving); break;
        case Structure::CounterBattery: launchDetector(b,moving); break;
        case Structure::Repair: pad(b,true); break;
        case Structure::Shipyard: shipyard(b,moving); break;
        case Structure::Helipad: pad(b,false); break;
        case Structure::Turret: case Structure::Cannon: case Structure::Missile: case Structure::FlameTurret:
        case Structure::RotaryBattery: case Structure::Flak: case Structure::LaserTower: {
            Kit gun(team);
            if(type==Structure::RotaryBattery) unionGuns(b,moving,gun);
            else if(type==Structure::Flak) caravanFlak(b,moving,gun);
            else if(type==Structure::LaserTower) laserEmplacement(b,moving,gun);
            else battery(b,moving,gun,type);
            return {b.appendTo(world),moving.appendTo(world),gun.appendTo(world)};
        }
        default: break;
    }
    return {b.appendTo(world),moving.appendTo(world)};
}

Assembly drill(WorldData& world, int owner) {
    Kit b(owner),moving(owner);
    // A clamped rotary table on a four-legged derrick. The generators
    // sit low enough to leave the crew a clear view of the auger.
    b.turntable(black,-1.84f,.34f,3.54f,3.54f,8);
    b.turntable(steel,.34f,.65f,3.54f,3.19f,8);
    b.turntable(b.paint.hull,.65f,1.21f,2.1f,1.92f,16);
    b.turntable(b.paint.lamp,1.21f,1.37f,1.96f,1.96f,16);
    b.turntable(black,1.37f,1.89f,1.7f,1.28f,16);
    for(int j=0;j<12;++j) b.at(ry(j*pi/6),[&]{
        b.plate(j%2?steel:hazard,{0,1.43f,1.78f},{.32f,.22f,.19f},.052f);
    });
    for(int j=0;j<4;++j) b.at(ry((j+.5f)*pi/2),[&]{
        b.plate(navy,{0,.52f,3.35f},{.73f,.72f,.81f},.16f);
        b.plate(hazard,{0,1.22f,3.35f},{.74f,.12f,.62f},.09f);
        b.pipe(b.paint.hull,{0,.77f,3.11f},{0,8.9f,1.62f},.34f);
        b.pipe(silver,{0,1.34f,3.53f},{0,4.35f,2.52f},.18f);
        b.pipe(steel,{0,1.39f,2.98f},{2.36f,4.99f,0},.145f);
        b.pipe(steel,{0,4.99f,2.36f},{2.98f,1.39f,0},.145f);
        b.pipe(steel,{0,4.99f,2.36f},{1.65f,8.83f,0},.135f);
        b.pipe(steel,{0,4.99f,2.36f},{2.36f,4.99f,0},.16f);
        b.pipe(b.paint.lamp,{0,5.08f,2.66f},{0,7.44f,2.25f},.118f);
        b.pipe(black,{0,8.83f,1.99f},{0,9.52f,1.99f},.145f);
        b.pipe(b.paint.lamp,{0,9.52f,1.99f},{0,9.84f,1.99f},.17f);
    });
    for(float side:sides) {
        b.plate(navy,{2.99f*side,1.56f,0},{.9f,1.07f,1.27f},.27f);
        b.plate(b.paint.hull,{3.f*side,2.66f,0},{.94f,.18f,1.32f},.14f);
        for(int k=-2;k<=2;++k)
            b.plate(silver,{3.92f*side,1.64f,.38f*k},{.08f,.65f,.091f});
        b.cable(copper,{{2.7f*side,2.52f,-.79f},{2.7f*side,3.25f,-.79f},
                        {1.97f*side,3.56f,-.64f},{1.37f*side,8.42f,-.56f}},.139f);
    }
    b.turntable(steel,7.68f,8.19f,1.92f,2.41f,8);
    b.turntable(b.paint.hull,8.19f,8.94f,2.41f,2.41f,8);
    b.turntable(b.paint.lamp,8.94f,9.11f,2.4f,2.4f,8);
    b.turntable(navy,9.11f,9.4f,2.36f,1.72f,8);
    b.turntable(steel,9.4f,10.48f,1.37f,.94f);
    // Reuse the radar's parabolic shell and horn at half scale. A shared
    // bearing keeps the auger and the small scanner in one moving draw.
    moving.at(T({0,6.52f,0})*Mat4::scale({.5f,.5f,.5f}),[&]{reflector(moving);});
    moving.turntable(black,1.61f,8.42f,.47f,.47f);
    // The screw rotates inside the braced tower.
    moving.color=owner==2?hazard:copper;
    for (int i=0;i<40;++i) {
        auto edge=[](int j,float r) {
            const float a=j*pi/8;
            return Vec3{r*std::cos(a),1.85f+j*.142f,r*std::sin(a)};
        };
        Vec3 a=edge(i,.43f),c=edge(i+1,1.12f),d=edge(i+1,.43f),e=edge(i,1.12f);
        moving.quad(a,e,c,d);
        moving.quad(d,c,e,a);
    }
    return {b.appendTo(world),moving.appendTo(world)};
}

void vein(WorldData& world, std::array<MeshRange,37>& veinMesh,bool rich) {
    Kit b(2);
    Rng rng(493);
    const uint32_t first=world.mesh.indexCount();
    for (int i=0;i<18;i++) {
        const auto gravel=metal(lerp(Vec3{.081f,.062f,.044f},Vec3{.32f,.22f,.12f},rng.unit()));
        b.stack(gravel,{rng.range(-4.4f,4.4f),-.17f,rng.range(-4.4f,4.4f)},
                rng.range(.23f,.38f),rng.range(.31f,.63f),.09f,5);
    }
    veinMesh[0]={first,b.mesh.indexCount()};
    // Traverse all 36 stratified samples in a coprime stride. Each clump
    // disappears as a unit. A third are growths with smaller prisms leaning
    // away from them, then come single shards and low nuggets. The tallest
    // reach the waist of a soldier, who stays visible between them.
    for (int i=0;i<36;i++) {
        const int j=i*13%36, kind=i%3;
        const auto jitter=[&](int k) {return 1.62f*(k-2.5f)+rng.range(-.62f,.62f);};
        const Vec3 root{jitter(j%6),0,jitter(j/6)};
        const auto gem=rich?gemColors[(j+j/4)%3]:Vec3{.80f,.36f,.030f};
        const float turn=rng.range(0,2*pi);
        const auto shard=[&](Vec3 pos,float h,float w,float heading,float lean) {
            // Dark at the foot, clear and lit from inside at the tip.
            b.at(T(pos)*ry(heading)*rz(lean),[&]{
                b.stack(tinted(Material::PaintedMetal,gem*.16f),-up*.15f,h*.28f+.15f,w*.92f,w,5);
                b.stack(tinted(Material::PaintedMetal,gem*.58f),up*(h*.28f),h*.34f,w,w*.74f,5);
                b.stack(tinted(Material::Neon,rich?gem:Vec3{.86f,.47f,.055f}),up*(h*.62f),h*.38f,w*.74f,.03f,5);
            });
        };
        if(kind==0) {
            const float h=rng.range(1.75f,2.75f), w=rng.range(.42f,.64f);
            b.stack(metal({.085f,.066f,.050f}),root-up*.20f,.31f+.3f*w,w*2.5f,w*1.3f,7);
            shard(root,h,w,turn,rng.range(.06f,.27f));
            for(int k=0;k<4;++k) {
                const float a=turn+1.f+k*1.5f+rng.range(-.35f,.35f), scale=rng.range(.30f,.64f);
                shard(root+Vec3{std::cos(a),0,-std::sin(a)}*(w*1.2f),h*scale,w*(.35f+.5f*scale),a,rng.range(-.62f,-.30f));
            }
        } else if(kind==1) {
            const float h=rng.range(.95f,1.6f), w=rng.range(.26f,.40f);
            b.stack(metal({.085f,.066f,.050f}),root-up*.20f,.24f+.3f*w,w*2.6f,w*1.3f,6);
            shard(root,h,w,turn,rng.range(.12f,.40f));
            const float a=turn+rng.range(2.f,4.f);
            shard(root+Vec3{std::cos(a),0,-std::sin(a)}*(w*1.4f),h*.55f,w*.72f,a,rng.range(-.55f,-.35f));
        } else {
            // Half-buried rock shot through with ore.
            const float w=rng.range(.34f,.62f);
            b.at(T(root)*ry(turn)*rz(rng.range(-.3f,.3f)),[&]{
                b.stack(metal({.105f,.080f,.058f}),-up*.22f,w*.5f+.22f,w*1.2f,w,6);
                b.stack(tinted(Material::PaintedMetal,gem*.50f),up*(w*.5f),w*.42f,w*.92f,w*.42f,5);
            });
        }
        veinMesh[i+1]={first,b.mesh.indexCount()};
    }
    b.appendTo(world);
}
} // namespace

Outpost buildOutpost(WorldData& world) {
    Outpost out;
    for (int team=0;team<2;++team)
        for (int i=0;i<int(Structure::Count);++i)
            out.structures[team][i]=structure(world,team,Structure(i));
    out.rotaryDrum=rotaryCluster(world);
    for (int i=0;i<3;i++) out.drills[i]=drill(world,i);
    vein(world,out.mineral,false);
    vein(world,out.prismatic,true);
    return out;
}
} // namespace tc::art


