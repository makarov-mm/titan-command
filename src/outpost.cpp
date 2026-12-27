#include "outpost.hpp"

#include "core/random.hpp"
#include "mech/foundry.hpp"
#include "world/materials.hpp"

namespace tc::art {
namespace {
// A site rests at the simulation's centre height. Carry the skirt through
// the full relief of both landscapes so the downhill edge never floats.
constexpr float footingDepth=16.f;

void foundation(Kit& b, float x, float z, float top, float bevel) {
    b.plate(navy,{0,(top-footingDepth)*.5f,0},{x,(top+footingDepth)*.5f,z},bevel);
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

// The apron beyond z = -9 is flush with the playable deck. The blast doors
// and gantry feet stay within the 28 by 18 metre collision footprint.
void launchBay(Kit& b) {
    const auto [hull, stripe, lamp] = b.paint;
    b.plate(navy, {0, -.09f, -13.27f}, {7.64f, .15f, 4.75f}, .12f);
    for (int i = 0; i < 5; ++i)
        b.plate(steel, {0, .068f, -9.93f - i*1.76f}, {6.1f, .018f, .845f});
    for (float side : sides) {
        b.plate(hazard, {side*5.1f, .094f, -13.5f}, {.095f, .012f, 4.3f});
        for (int i = 0; i < 4; ++i)
            b.plate(lamp, {side*6.79f, .07f, -10.51f - 2*i}, {.19f, .03f, .66f});
        b.plate(hull, {side*6.84f, 5.12f, -7.87f}, {.93f, 5.1f, 1.11f}, .4f);
        b.plate(lamp, {side*6.69f, 5.29f, -8.97f}, {.2f, 3.81f, .03f});
        for (int i = 0; i < 6; ++i)
            b.plate(i == 3 ? steel : navy, {side*2.91f, 1.14f + i*1.59f, -7.08f},
                    {2.8f, .76f, .26f}, .17f);
        b.plate(stripe, {side*5.56f, 5, -7.36f}, {.14f, 4.64f, .03f});
        b.plate(lamp, {side*.38f, 5, -7.36f}, {.072f, 1.44f, .03f});
    }
    for (int i = 0; i < 3; ++i) {
        const Vec3 tip{0, .111f, -12.02f - 2.22f*i}, tail = tip + back*.67f;
        const Vec3 a{2.57f, 0, 1.34f}, c{-a.x, 0, a.z};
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

void refinery(Kit& b) {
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
            b.plate(stripe,{0,9.11f,z},{8.27f,.71f,.75f},.29f);
            for (int i=-4;i<=4;i++) b.plate(steel,{1.56f*i,9.12f,z+.76f},{.41f,.35f,.06f});
        }
        b.plate(hazard,{s*3.85f,.95f,0},{.17f,.025f,6.24f});
        b.pipe(steel,{s*2.2f,5.15f,-2.1f},{s*2.2f,10.48f,-2.1f},.43f);
        press.pipe(copper,{s*2.2f,4.28f,-2.1f},{s*2.2f,7.46f,-2.1f},.66f);
    }
    b.plate(hull,{0,9.63f,-2.1f},{4.04f,.64f,3.46f},.41f);
    intake(b,{0,10.27f,-2.1f});
    press.plate(steel,{0,4.81f,-2.1f},{3.57f,.68f,2.48f},.31f);
    press.plate(lamp,{0,4.06f,-2.1f},{3.13f,.13f,2.21f});
    b.plate(hull,{0,3.06f,4.67f},{4.93f,2.47f,2.02f},.4f);
    b.plate(black,{0,3.87f,6.69f},{4.23f,1.08f,.1f});
    for (int i=-2;i<=2;++i) b.plate(lamp,{1.63f*i,3.89f,6.81f},{.56f,.29f,.05f});
}

void silo(Kit& b) {
    tank(b,{0,.7f,0},3.49f,8.35f,b.paint.hull);
    for (int j=0;j<12;++j) b.at(ry(j*pi/6),[&]{
        b.plate(j%3==0?b.paint.stripe:steel,{0,4.93f,3.49f},{.17f,3.55f,.19f});
        if (j%3==0) b.plate(b.paint.lamp,{0,5.54f,3.72f},{.075f,1.51f,.05f});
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
    b.at(T(back*5.61f),[&]{foundation(b,8.91f,3.27f,.92f,.27f);});
    b.plate(steel,{0,1.01f,5.64f},{8.76f,.145f,3.12f});
    b.at(T(back*2.12f+up*.48f)*rx(-.235f),[&]{
        b.plate(navy,{0,0,0},{5.21f,.31f,3.91f});
        for (int i=-3;i<=3;i++)
            b.plate(steel,{0,.36f,i*1.06f},{5.17f,.07f,.17f});
    });
    for (float side:sides) {
        const float x=6.83f*side;
        b.at(T(right*x),[&]{foundation(b,1.93f,8.89f,1.03f,.25f);});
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

void battery(Kit& b, Kit& mount, Structure type) {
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
        if (rockets) {
            mount.at(T({side*1.91f,5.86f,-.25f})*rx(.52f),[&]{
                mount.plate(navy,{},{1.33f,1.32f,2.48f},.26f);
                mount.plate(b.paint.hull,{},{1.36f,1.36f,1.9f},.22f);
                for (float x : sides) for(float y : sides) {
                    const Vec3 p{x*.57f,y*.57f,0};
                    mount.pipe(silver,p-back*2.54f,p+back*2.54f,.56f);
                    mount.pipe(black,p-back*2.62f,p+back*2.61f,.46f);
                    mount.pipe(hazard,p-back*2.66f,p-back*2.61f,.27f);
                }
            });
        } else if (small) {
            const Vec3 p{side*1.04f,5,-1.34f};
            mount.pipe(navy,p,p-back*3.8f,.34f);
            mount.pipe(silver,p-back*2.86f,p-back*3.56f,.46f);
            mount.pipe(black,p-back*3.87f,p-back*3.8f,.23f);
        }
    }
    if (type==Structure::Cannon) mount.at(T({0,5.1f,-1.33f})*rx(.14f),[&]{
        mount.pipe(steel,{},-back*6.92f,.47f,12);
        mount.pipe(black,{},-back*2.36f,.84f,12);
        mount.pipe(hazard,-back*2.36f,-back*2.67f,.69f,12);
        mount.plate(navy,-back*6.56f,{.81f,.74f,1.17f},.31f);
        mount.pipe(black,-back*7.73f,-back*7.81f,.43f);
    });
    mount.plate(b.paint.lamp,{0,5.16f,1.87f},{.82f,.16f,.045f});
}

Assembly structure(WorldData& world, int team, Structure type) {
    Kit b(team),moving(team);
    if(type==Structure::HQ) return {headquarters(world,team),{}};
    if (type<Structure::Turret && type!=Structure::Shipyard) footing(b,spec(type).half);
    switch (type) {
        case Structure::Power: reactor(b,moving); break;
        case Structure::Refinery: refinery(b); break;
        case Structure::Barracks: barracks(b); break;
        case Structure::Factory: workshop(b,moving); break;
        case Structure::Silo: silo(b); break;
        case Structure::Radar: scanner(b,moving); break;
        case Structure::Repair: pad(b,true); break;
        case Structure::Shipyard: shipyard(b,moving); break;
        case Structure::Helipad: pad(b,false); break;
        case Structure::Turret: case Structure::Cannon: case Structure::Missile:
            battery(b,moving,type);
            break;
        default: break;
    }
    return {b.appendTo(world),moving.appendTo(world)};
}

Assembly drill(WorldData& world, int owner) {
    Kit b(owner),moving(owner);
    b.turntable(navy,-1.84f,.47f,2,2);
    b.turntable(steel,.47f,1.13f,2,1.68f);
    b.turntable(b.paint.lamp,1.13f,1.41f,1.71f,1.71f);
    b.turntable(black,1.41f,1.87f,1.71f,1.29f);
    for (int i=0;i<4;i++) b.at(ry(i*pi/2),[&]{
        b.pipe(b.paint.hull,{0,.58f,1.75f},{0,7.53f,1.16f},.29f);
        b.pipe(steel,{0,.84f,1.74f},{1.52f,4.13f,0},.113f);
        b.pipe(silver,{0,4.13f,1.52f},{1.13f,7.53f,0},.113f);
        b.pipe(b.paint.lamp,{0,4.68f,1.54f},{0,6.5f,1.43f},.088f);
    });
    b.turntable(b.paint.hull,7.23f,7.95f,1.75f,1.55f,8);
    b.turntable(b.paint.lamp,7.95f,8.29f,1.51f,1.51f);
    moving.turntable(black,1.61f,8.42f,.47f,.47f);
    moving.turntable(steel,8.39f,8.68f,1.16f,.85f);
    moving.plate(b.paint.stripe,{0,8.76f,0},{1.37f,.14f,.31f},.1f);
    // The screw rotates inside the braced tower.
    moving.color=owner==2?hazard:copper;
    for (int i=0;i<40;++i) {
        auto edge=[](int j,float r) {
            const float a=j*pi/8;
            return Vec3{r*std::cos(a),1.85f+j*.124f,r*std::sin(a)};
        };
        Vec3 a=edge(i,.43f),c=edge(i+1,1.12f),d=edge(i+1,.43f),e=edge(i,1.12f);
        moving.quad(a,e,c,d);
        moving.quad(d,c,e,a);
    }
    return {b.appendTo(world),moving.appendTo(world)};
}

MeshRange vein(WorldData& world, int quantity) {
    Kit b(2);
    Rng rng(493);
    // The same rock bed remains as ore is removed. Only
    // exposed upper clusters disappear when a harvester fills its hopper.
    for (int i=0;i<19;++i) {
        const float theta=i*2.4f, distance=1.09f*std::sqrt(float(i));
        const float h=rng.range(1.64f,4.23f)*(1.32f-distance*.12f);
        const float r=rng.range(.48f,1.27f);
        Vec3 base{distance*std::cos(theta),-.45f,distance*std::sin(theta)};
        b.stack(steel,base,1.14f,r*1.67f,r,6);
        if (i>=quantity) continue;
        b.at(T(base)*ry(-theta)*rz(-.28f),[&]{
            b.stack(metal({.72f,.28f,.012f}),{},h*.88f,r,r*.78f,5);
            b.stack(hazard,up*(h*.87f),h*.32f,r*.8f,r*.61f,5);
            b.stack(tinted(Material::Neon,{.64f,.31f,.021f}),up*(h*1.18f),h*.36f,r*.61f,.035f,5);
        });
    }
    return b.appendTo(world);
}
} // namespace

Outpost buildOutpost(WorldData& world) {
    Outpost out;
    for (int team=0;team<2;++team)
        for (int i=0;i<int(Structure::Count);++i)
            out.structures[team][i]=structure(world,team,Structure(i));
    for (int i=0;i<3;i++) {
        out.drills[i]=drill(world,i);
        out.mineral[i]=vein(world,i==0?0:i==1?7:19);
    }
    return out;
}
} // namespace tc::art


