// Built in the same local coordinates as the hardstand in outpost.cpp.
// Each site shares two draw ranges between its preview, portrait and battlefield.
const auto rolledIron=tinted(Material::GalvanizedSteel,{.16f,.18f,.19f});
const auto canopyGlass=tinted(Material::WindowGlass,{.024f,.083f,.13f});
const auto furnaceHeat=tinted(Material::Neon,{1,.166f,.022f});

// Standard. The rack room under the antenna has narrow strips of observation
// glass. The two sloping arrays rotate together on a braced tower.
void signalStation(Kit& b,Kit& array) {
    b.plate(navy,{0,1.66f,0},{6.43f,1.4f,6.12f},.6f);
    b.plate(b.paint.hull,{0,3.04f,0},{6.52f,.47f,6.25f},.39f);
    b.plate(canopyGlass,{0,4.14f,0},{6.02f,.68f,5.87f},.32f);
    b.plate(ivory,{0,5.06f,0},{6.37f,.28f,6.16f},.25f);
    b.plate(b.paint.hull,{0,5.36f,0},{5.97f,.11f,5.79f});
    for(float s:sides) {
        for(int i=-2;i<=2;++i) {
            b.plate(silver,{2.22f*i,4.14f,s*5.88f},{.093f,.68f,.12f});
            b.plate(silver,{6.04f*s,4.14f,2.16f*i},{.11f,.68f,.09f});
        }
        // Exposed electronics cabinets and an armored personnel door.
        for(int i=0;i<3;i++) {
            const float x=(2.25f+i*1.42f)*s;
            b.plate(steel,{x,1.61f,6.17f},{.62f,.98f,.15f},.08f);
            for(int j=0;j<3;j++)
                b.plate(black,{x,1.18f+.36f*j,6.34f},{.46f,.09f,.055f});
        }
        b.plate(b.paint.stripe,{s*.65f,1.49f,6.19f},{.6f,1.14f,.11f});
        b.plate(black,{s*5.76f,2.46f,0},{.84f,1.87f,1.46f},.26f);
        b.plate(b.paint.lamp,{s*6.66f,2.58f,0},{.07f,.11f,1.02f});
        // Cooling fans stay recessed behind the roof parapet.
        b.at(T({s*3.93f,5.48f,-3.96f})*Mat4::scale({.65f,.7f,.65f}),[&]{intake(b,{});});
        b.cable(black,{{s*4.74f,5.61f,3.52f},{s*2.85f,5.61f,1.44f},
                       {s*2.23f,7.23f,.58f},{s*.85f,10.48f,0}},.18f);
    }
    for(int i=0;i<3;i++) b.plate(steel,{0,.36f+i*.12f,7.82f-.47f*i},{1.58f,.12f,.235f});
    b.plate(b.paint.lamp,{0,2.87f,6.32f},{1.27f,.096f,.11f});
    b.turntable(black,5.4f,6.14f,3.52f,3.26f,16);
    b.turntable(silver,6.14f,6.46f,3.1f,2.92f,16);
    b.turntable(navy,6.45f,10.7f,1.06f,.8f);
    for(int i=0;i<4;i++) b.at(ry((i+.5f)*pi*.5f),[&]{
        b.pipe(b.paint.stripe,{0,6.21f,2.67f},{0,10.41f,1.07f},.32f,6);
        b.pipe(steel,{0,7.25f,2.25f},{1.72f,9.24f,0},.135f,5);
    });
    b.turntable(b.paint.hull,10.28f,11.12f,2.28f,2.04f);
    b.turntable(b.paint.lamp,11.12f,11.36f,1.78f,1.78f);
    array.turntable(rolledIron,11.36f,12.25f,2.05f,1.37f);
    array.turntable(steel,12.1f,16.57f,.83f,.41f);
    array.turntable(b.paint.stripe,16.56f,17.29f,.42f,.23f);
    array.turntable(tinted(Material::SignalRed),17.29f,17.66f,.22f,.19f);
    array.pipe(steel,{-6.2f,13.07f,0},{6.2f,13.07f,0},.39f);
    for(float s:sides) {
        array.pipe(silver,{s*.99f,11.86f,0},{s*5.97f,13.13f,0},.23f);
        array.at(T({s*3.98f,13.62f,.43f})*ry(-s*.23f)*rx(-.4f),[&]{
            array.plate(b.paint.stripe,{},{3.11f,1.91f,.38f},.21f);
            array.plate(navy,{0,0,.4f},{2.85f,1.74f,.09f});
            for(int i=-2;i<=2;i++) {
                for(float h:sides)
                    array.plate(metal({.043f,.132f,.23f}),{i*1.09f,h*.8f,.55f},{.47f,.71f,.07f});
                array.plate(i==0?b.paint.lamp:steel,{i*1.09f,0,.64f},{.4f,.085f,.029f});
                array.plate(b.paint.hull,{i*1.1f,0,-.52f},{.35f,1.72f,.18f},.11f);
            }
            array.plate(silver,{0,0,-.76f},{2.84f,.2f,.11f});
        });
    }
}

// Foundry Union. The open press throat exposes the upper and lower dies.
// A separate moving mesh slides inside the crosshead's two hydraulic sleeves.
void walkerForge(Kit& b,Kit& ram) {
    b.plate(rolledIron,{0,1.04f,0},{6.64f,.77f,7.32f},.41f);
    b.plate(navy,{0,4.42f,-4.76f},{6.56f,2.77f,2.73f},.42f);
    b.plate(b.paint.hull,{0,7.27f,-4.76f},{6.62f,.4f,2.78f},.24f);
    b.plate(black,{0,4.92f,-2.03f},{3.74f,2.18f,.15f});
    b.plate(furnaceHeat,{0,4.66f,-1.86f},{3.29f,1.7f,.06f});
    for(int i=-3;i<=3;i++)
        b.plate(rolledIron,{i*.87f,4.7f,-1.68f},{.16f,1.77f,.15f});
    // Rough refractory bricks and iron bands around the two flue collars.
    for(const auto top:forgeFlues) {
        const auto side=top.x<0?-1.f:1.f;
        const Vec3 foot{top.x,7.45f,top.z};
        b.stack(steel,foot,1.13f,1.61f,1.43f);
        b.stack(metal({.26f,.094f,.04f}),foot+up,top.y-8.74f,1.36f,.88f);
        b.stack(b.paint.stripe,top-up*2.17f,.81f,1.2f,1.15f);
        b.stack(copper,top-up*1.36f,.91f,1.15f,1.09f);
        b.stack(black,top-up*.47f,.46f,1.33f,1.29f);
        b.stack(rolledIron,top-up*.17f,.18f,1.28f,1.28f);
        b.stack(black,top,.048f,1.09f,1.08f);
        b.cable(rolledIron,{foot+up*2.1f,foot+Vec3{-1.85f*side,2.1f,0},
                            foot+Vec3{-2.46f*side,1.51f,0},foot-right*(2.46f*side)},.37f);
    }
    b.plate(black,{0,1.99f,1.11f},{3.33f,.34f,2.33f},.21f);
    b.plate(steel,{0,2.46f,1.11f},{2.84f,.22f,2.01f},.18f);
    b.plate(furnaceHeat,{0,2.86f,1.1f},{2.5f,.19f,1.54f},.09f);
    // Roller conveyor carries a pair of freshly bent walker shoes.
    for(int i=0;i<6;i++) {
        const float z=3.82f+i*.73f;
        b.pipe(i%2?steel:rolledIron,{-2.67f,2.01f,z},{2.67f,2.01f,z},.34f);
    }
    for(float s:sides) {
        b.plate(b.paint.hull,{s*2.78f,1.27f,5.83f},{.21f,1.f,2.59f},.12f);
        b.at(T({s*1.18f,2.35f,5.74f}),[&]{
            b.plate(copper,{0,.2f,0},{.91f,.22f,1.45f},.16f);
            b.plate(rolledIron,{0,.51f,0},{.73f,.27f,1.34f},.17f);
            b.pipe(copper,{-.58f,.81f,.19f},{.58f,.81f,.19f},.56f,10);
            b.pipe(black,{-.62f,.81f,.19f},{.62f,.81f,.19f},.29f,10);
        });
        const float x=s*5.12f;
        b.plate(black,{x,5.99f,1.12f},{1.36f,4.49f,1.98f},.42f);
        for(float end:sides) {
            Vec3 post{x,6.3f,1.12f+end*1.71f};
            b.plate(b.paint.hull,post,{1.54f,4.42f,.39f},.25f);
            b.plate(copper,post+back*(end*.41f),{.41f,3.98f,.15f});
            for(float height:{-3.52f,3.53f})
                b.plate(silver,post+up*height,{1.61f,.22f,.48f});
        }
        b.cable(copper,{{s*6.62f,10.89f,.21f},{s*7.12f,10.28f,.21f},
                         {s*7.12f,3.23f,.21f},{s*5.12f,2.23f,.21f}},.29f);
        b.plate(rolledIron,{x,2.22f,4.9f},{1.35f,.83f,1.59f},.2f);
        b.plate(hazard,{x,3.04f,5.52f},{1.28f,.12f,.89f});
        for(int i=-1;i<=1;i++) b.at(T({x+.75f*i,3.18f,5.53f})*ry(-.4f),[&]{
            b.plate(black,{},{.17f,.034f,.73f});
        });
        const Vec3 piston{1.86f*s,0,1.12f};
        b.stack(steel,piston+up*9.41f,4.34f,1.19f,1.16f);
        b.stack(copper,piston+up*13.23f,.58f,1.24f,1.21f);
        b.stack(black,piston+up*13.8f,.14f,.83f,.83f);
        ram.stack(silver,piston+up*8.46f,3.78f,.76f,.76f);
    }
    b.plate(b.paint.hull,{0,11.31f,1.12f},{6.71f,1.16f,2.52f},.46f);
    for(float s:sides) {
        b.plate(rolledIron,{0,11.23f,1.12f+s*2.51f},{5.97f,.46f,.11f});
        b.plate(b.paint.stripe,{0,11.24f,1.12f+s*2.64f},{3.75f,.15f,.05f});
        b.plate(b.paint.stripe,{5.34f*s,12.49f,1.12f},{.53f,.07f,1.86f});
    }
    ram.plate(black,{0,7.48f,1.12f},{3.49f,1.11f,1.93f},.29f);
    ram.plate(hazard,{0,7.91f,1.12f},{3.53f,.36f,1.99f},.11f);
    ram.plate(steel,{0,5.88f,1.12f},{2.66f,.74f,1.63f},.3f);
}

// Caravan. A slewing lattice crane feeds two independently colored scrap
// bins. The magnet and load clear the bin rims through the full swing.
void reclamationYard(Kit& b,Kit& crane) {
    const auto rust=metal({.39f,.104f,.029f});
    const auto fabric=tinted(Material::Concrete,{.44f,.327f,.164f});
    const auto straps=metal({.095f,.064f,.037f});
    b.plate(rolledIron,{0,.54f,0},{6.58f,.26f,7.53f},.23f);
    b.plate(black,{0,1.9f,-5.54f},{6.32f,1.24f,2.2f},.29f);
    b.plate(b.paint.hull,{0,3.35f,-5.54f},{6.41f,.39f,2.31f},.18f);
    // Folded canvas cover with contrasting seams on a steel frame.
    for(float side:sides) {
        b.at(T({0,4.27f,-5.54f+side*1.35f})*rx(.35f*side),[&]{
            b.plate(fabric,{},{6.52f+side*.012f,.14f,1.45f});
            for(int i=-2;i<=2;++i) b.plate(i?straps:b.paint.stripe,{i*2.85f,.16f,0},
                                               {i?.088f:.29f,.062f,1.47f});
        });
        for(int i=-1;i<=1;i++) {
            const float x=3.96f*i;
            b.plate(steel,{x,1.94f,-5.54f+side*2.2f},{1.82f,.96f,.12f});
            for(int j=-1;j<=1;j++) b.plate(rolledIron,{x,1.87f+j*.52f,-5.54f+side*2.34f},
                                                        {1.61f,.083f,.06f});
        }
        // Strapped coils of hydraulic hose, next to the wheel bearings.
        for(int i=0;i<2;++i) {
            Vec3 p{side*5.25f,1.84f,-1.62f+1.6f*i};
            b.pipe(copper,p-back*.65f,p+back*.65f,1.06f,12);
            for(float end:sides) {
                b.pipe(steel,p+back*(end*.59f),p+back*(end*.71f),1.2f,12);
                b.pipe(black,p+back*(end*.71f),p+back*(end*.77f),.41f);
            }
        }
        const float x=side*3.57f;
        b.plate(black,{x,.94f,5.25f},{2.92f,.24f,2.37f});
        for(float end:sides) {
            b.plate(b.paint.hull,{x,1.96f,5.25f+end*2.28f},{3.03f,1.16f,.19f});
            b.plate(steel,{x+end*2.9f,1.96f,5.25f},{.16f,1.19f,2.12f});
            for(int i=-2;i<=2;++i)
                b.plate(rolledIron,{x+i*1.23f,1.96f,5.25f+end*2.52f},{.097f,1.13f,.088f});
        }
        b.plate(b.paint.stripe,{x,3.17f,7.57f},{3.08f,.1f,.26f});
        for(int i=0;i<7;i++) {
            const Vec3 p{x-2.15f+.71f*i,2.47f+.31f*(i%3),5.24f+.46f*(i%2)};
            b.at(T(p)*ry(.16f*(i%3-1))*rz(.22f*(i%4-2)),[&]{
                if(side>0) {
                    b.plate(i%2?steel:silver,{},{.38f,.46f,1.22f},.12f);
                    b.plate(navy,{0,.47f,0},{.21f,.067f,.85f});
                } else {
                    b.pipe(i%2?rust:copper,{0,0,-1.25f},{0,0,1.25f},.5f);
                    b.pipe(black,{0,0,1.25f},{0,0,1.29f},.31f);
                }
            });
        }
    }
    b.turntable(black,.76f,1.38f,3.42f,3.23f,16);
    b.turntable(steel,1.38f,4.21f,2.64f,1.75f,12);
    b.turntable(b.paint.hull,4.21f,4.92f,2.47f,2.46f,16);
    for(int i=0;i<8;i++) b.at(ry(i*pi/4),[&]{
        b.pipe(hazard,{0,1.32f,2.78f},{0,4.27f,1.97f},.22f,6);
    });
    crane.turntable(rolledIron,4.92f,5.46f,2.09f,2.16f,16);
    crane.plate(black,{0,5.91f,-.79f},{2.33f,.54f,3.51f},.29f);
    crane.plate(b.paint.hull,{0,7.29f,-2.61f},{2.2f,1.14f,1.6f},.32f);
    for(int i=0;i<5;i++)
        crane.plate(steel,{0,8.48f,-3.69f+.51f*i},{1.76f,.09f,.13f});
    crane.plate(hazard,{1.44f,6.83f,.77f},{.96f,.5f,1.37f},.19f);
    crane.plate(canopyGlass,{1.44f,8.16f,.77f},{.85f,.86f,1.21f},.16f);
    crane.plate(b.paint.stripe,{1.44f,9.12f,.77f},{.95f,.14f,1.37f});
    crane.plate(b.paint.lamp,{1.44f,9.04f,2.18f},{.61f,.13f,.073f});
    // Two triangular trusses carry the sheaves. The offset cabin leaves
    // enough space for the operator to see the suspended coupling.
    crane.at(T({-.48f,6.8f,.44f})*rx(-.67f),[&]{
        for(float side:sides) {
            const float x=.92f*side;
            for(float edge:sides)
                crane.pipe(hazard,{x,edge*.76f,0},{x,edge*.76f,7.88f},.21f,6);
            for(int i=0;i<5;i++) {
                const float y=i%2?.76f:-.76f;
                crane.pipe(rolledIron,{x,y,1.57f*i},{x,-y,1.57f*(i+1)},.16f,5);
            }
        }
        for(int i=0;i<6;i++) crane.pipe(copper,{-.92f,.76f,1.57f*i},{.92f,.76f,1.57f*i},.13f,5);
    });
    const Vec3 tip{-.48f,11.69f,6.62f};
    crane.pipe(black,tip-right*1.24f,tip+right*1.24f,.66f);
    for(float side:sides) {
        crane.pipe(steel,tip+right*(1.01f*side),tip+right*(1.34f*side),.51f);
        const auto apex=Vec3{-.48f+side*.86f,13.16f,-.66f};
        crane.pipe(hazard,{-.48f+side*.86f,8.22f,-2.91f},apex,.17f);
        crane.pipe(hazard,{-.48f+side*.86f,8.21f,.79f},apex,.19f);
        crane.pipe(rolledIron,apex,tip+right*(side*.89f),.088f);
        crane.pipe(black,tip+right*(side*.56f),tip+Vec3{side*.38f,-5.63f,0},.081f,6);
    }
    crane.plate(b.paint.hull,{-.48f,13.21f,-.66f},{1.16f,.25f,.31f},.11f);
    crane.at(T({tip.x,0,tip.z}),[&]{
        crane.turntable(steel,4.74f,5.11f,1.55f,1.54f);
        crane.turntable(hazard,5.11f,5.99f,1.55f,.76f);
        crane.turntable(black,5.99f,6.44f,.78f,.48f);
        for(int i=-1;i<=1;i++)
            crane.plate(i?rust:silver,{.62f*i,4.56f,.071f*i},{.26f,.19f,1.12f});
    });
}
