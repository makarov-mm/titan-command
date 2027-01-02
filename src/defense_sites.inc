// A two-sided phased array sits over a concrete equipment vault. The
// assembly turns around the bearing at the centre of one build cell.
void launchDetector(Kit& base,Kit& head) {
    const auto [hull,stripe,lamp]=base.paint;
    const auto concrete=tinted(Material::Concrete,{.29f,.33f,.34f});
    base.plate(concrete,{0,.94f,0},{4.14f,.95f,3.98f},.69f);
    base.plate(navy,{0,1.98f,0},{4.28f,.22f,4.11f},.66f);
    base.plate(hull,{0,2.29f,0},{4.06f,.15f,3.94f},.57f);
    base.turntable(black,2.4f,3.36f,2.08f,1.77f);
    base.turntable(stripe,3.35f,3.58f,1.79f,1.78f);
    base.turntable(steel,3.57f,7.88f,1.45f,.85f);
    base.turntable(black,7.64f,8.02f,1.23f,1.33f);
    base.turntable(lamp,8.01f,8.14f,1.32f,1.32f);
    for(int i=0;i<4;i++) base.at(ry(i*pi*.5f),[&]{
        base.plate(hull,{0,1.03f,3.98f},{1.68f,.78f,.15f},.094f);
        for(int j=-2;j<=2;j++) base.plate(black,{0,1.04f+.23f*j,4.14f},{1.32f,.068f,.047f});
        base.plate(steel,{0,2.61f,3.15f},{1.37f,.19f,.44f},.14f);
        for(float s:sides) {
            base.stack(hazard,{s*2.56f,2.39f,3.17f},.42f,.17f,.17f,8);
            // Each diagonal is shared by two faces. Build it once per corner.
            if(s>0) {
                base.pipe(steel,{2.5f,2.41f,2.5f},{.72f,7.67f,.72f},.19f);
                base.pipe(hull,{2.5f,2.41f,2.5f},{1.97f,3.98f,1.97f},.26f);
            }
            base.pipe(black,{s*2.f,3.97f,2.f},{0,5.51f,1.17f},.09f);
        }
    });
    base.cable(copper,{{-3.54f,2.6f,1.83f},{-3.11f,3.37f,1.71f},{-1.42f,3.75f,.39f},
                       {-1.06f,7.39f,.39f},{0,7.92f,0}},.14f);
    head.turntable(hull,8.12f,8.63f,1.37f,1.01f);
    head.plate(navy,{0,9.98f,0},{3.99f,1.59f,.46f},.19f);
    for(float side:sides) {
        head.plate(hull,{3.91f*side,9.99f,0},{.23f,1.72f,.67f},.11f);
        head.stack(tinted(Material::SignalAmber),{side*3.89f,11.67f,0},.36f,.15f,.12f,8);
        head.plate(stripe,{0,9.98f+side*1.52f,0},{3.73f,.11f,.58f});
        for(int j=-3;j<=3;j++) for(int row=-1;row<=1;row++) {
            const Vec3 module{1.045f*j,9.98f+row*.91f,side*.54f};
            head.plate((j+row)%2?steel:metal({.095f,.156f,.228f}),module,{.49f,.423f,.098f},.047f);
            head.plate(silver,module+Vec3{0,.23f,side*.108f},{.34f,.038f,.024f});
        }
        head.plate(lamp,{0,8.42f,side*.61f},{1.32f,.059f,.064f});
    }
}

// The standard concrete shell and Union exoskeleton share their floor plan.
// Keep the full set of ports, ventilators and hatches on a one-cell site.
void fixedBunker(Kit& b,bool reinforced) {
    b.at(T(up*.1f)*Mat4::scale({.465f,.68f,.465f}),[&]{bunkerSite(b,b,false);});
    if(!reinforced) return;

    const auto [hull,stripe,lamp]=b.paint;
    // A continuous octagonal steel collar above the gun ports and a second
    // ring under the embrasures. The thicker corner plates carry the roof.
    casemate(b,steel,3.83f,4.32f,3.93f,3.78f);
    casemate(b,navy,2.52f,2.79f,4.14f,4.f);
    casemate(b,steel,4.55f,4.87f,3.64f,3.52f);
    for(int face=0;face<4;++face) b.at(ry(face*pi*.5f),[&]{
        b.plate(hull,{0,4.11f,3.89f},{2.45f,.22f,.13f},.07f);
        b.plate(stripe,{0,4.11f,4.025f},{.8f,.065f,.025f});
        b.plate(steel,{0,4.96f,2.59f},{2.62f,.18f,.22f},.08f);
        for(float s:sides) {
            b.plate(navy,{s*2.35f,2.32f,3.78f},{.32f,2.06f,.49f},.11f);
            b.plate(silver,{s*2.35f,2.32f,4.25f},{.21f,2.01f,.075f},.055f);
            b.plate(hull,{s*2.35f,1.26f,4.31f},{.27f,.63f,.08f},.05f);
            for(float y:{.65f,2.61f,4.12f})
                b.pipe(black,{s*2.35f,y,4.32f},{s*2.35f,y,4.46f},.115f,6);
            // Adjacent faces share one corner cap.
            if(s>0) b.plate(navy,{2.48f,4.98f,2.48f},{.37f,.24f,.37f},.11f);
            b.stack(silver,{s*2.26f,5.19f,2.48f},.12f,.135f,.135f,6);
            if(face) b.at(T({0,1.52f,4.13f+s*.033f})*rz(s*.411f),[&]{
                b.plate(steel,{},{2.32f,.16f,.115f},.05f);
                b.plate(silver,{0,0,.115f},{2.22f,.067f,.024f});
            });
        }
        if(!face) b.plate(lamp,{0,2.69f,4.14f},{.63f,.074f,.06f});
        // Buttress gusset and sloping rails on the diagonal corners.
        b.at(ry(.25f*pi)*T({0,2.51f,5.01f})*rx(-.19f),[&]{
            b.plate(navy,{},{.9f,2.26f,.33f},.15f);
            b.plate(hull,{0,0,.32f},{.71f,2.12f,.1f},.07f);
            for(float s:sides) b.plate(steel,{s*.56f,0,.43f},{.084f,2.02f,.086f});
            for(int i=-1;i<=1;++i) b.plate(stripe,{0,i*.33f,.43f},{.41f,.085f,.046f});
        });
    });
}

void sandbagBunker(Kit& b) {
    const auto [hull,stripe,lamp]=b.paint;
    const auto dirt=tinted(Material::ConcreteDark,{.19f,.15f,.093f});
    const auto timber=tinted(Material::Concrete,{.29f,.166f,.088f});
    const auto tarp=tinted(Material::Concrete,{.153f,.184f,.108f});
    foundation(b,4.45f,4.45f,.23f,.22f);
    casemate(b,dirt,.22f,.47f,4.39f,4.22f);
    casemate(b,black,.36f,3.36f,3.54f,3.23f);
    // Stagger the ends of the bags on alternating courses so the corners
    // overlap. A narrow continuous black gap reads as the firing slit.
    for(int face=0;face<4;++face) b.at(ry(face*pi*.5f),[&]{
        for(int layer=0;layer<=5;++layer) {
            const bool top=layer>=4;
            const float length=3.68f-.094f*layer;
            const int count=(layer+face)%2?4:5;
            const float shift=2*length/count;
            for(int j=0;j<count;++j) {
                const float x=-length+shift*(j+.5f);
                if(face==0 && std::abs(x)<.97f && !top) continue;
                const float y=.721f+.499f*layer+(top?.61f:0);
                const float noise=std::sin(15.f*j+4.8f*layer+9.2f*face);
                const auto burlap=tinted(Material::Concrete,Vec3{.50f,.377f,.211f}*(.87f+.13f*noise));
                b.at(T({x,y,length+.035f*noise})*ry(.045f*noise)*rz(.041f*noise),[&]{
                    // Compressed contact patches, broad belly, gathered ends.
                    const auto course=[&](float h,float k) {
                        const float xh=shift*.511f*k, zh=.621f*k;
                        return std::vector<Vec3>{{-.7f*xh,h,-zh},{-xh,h,-.58f*zh},
                            {-xh,h,.58f*zh},{-.7f*xh,h,zh},{.7f*xh,h,zh},
                            {xh,h,.58f*zh},{xh,h,-.58f*zh},{.7f*xh,h,-zh}};
                    };
                    b.color=burlap;
                    b.loft({course(-.28f,.83f),course(.038f,1),course(.282f,.81f)},true,true,1.51f);
                    if(layer==3 || layer==5)
                        b.plate(dirt,{shift*.25f,.245f,.09f},{.026f,.036f,.398f});
                });
            }
        }
        for(float side:sides) {
            const Vec3 post{side*2.24f,2.05f,3.75f};
            b.plate(timber,post,{.137f,1.66f,.134f},.05f);
            b.plate(hull,post+up*1.14f,{.169f,.3f,.166f},.047f);
            b.plate(lamp,post+up*1.39f,{.161f,.041f,.17f});
        }
        if(!face) {
            b.plate(timber,{0,2.46f,3.86f},{1.81f,.15f,.25f},.07f);
            for(float s:sides) b.plate(timber,{s*1.03f,1.39f,3.84f},{.147f,1.08f,.24f});
            b.plate(dirt,{0,.39f,3.77f},{.9f,.143f,.68f});
        }
    });
    // Painted recognition strips are sewn to the low field awning.
    b.plate(tarp,{0,3.63f,0},{2.81f,.23f,2.82f},.17f);
    for(float side:sides) {
        b.at(T({side*1.29f,3.978f,0})*rz(-side*.147f),[&]{
            b.plate(tarp,{},{1.36f,.15f,2.86f},.112f);
            b.plate(hull,{0,.153f,0},{.5f,.031f,2.72f});
            b.plate(stripe,{.35f*side,.193f,0},{.094f,.021f,2.68f});
        });
        for(float end:sides) {
            const Vec3 tie{end*2.39f,3.98f,side*2.53f};
            b.pipe(dirt,tie,tie+Vec3{end*.52f,-.2f,side*.54f},.065f,5);
            b.stack(steel,tie-up*.06f,.112f,.12f,.12f,7);
        }
        b.pipe(timber,{0,3.27f,side*3.13f},{0,4.32f,side*3.13f},.139f,7);
    }
    b.pipe(timber,{0,4.23f,-3.15f},{0,4.23f,3.15f},.132f,7);
}

void wireBarricade(Kit& b,Kit& wire) {
    const auto timber=tinted(Material::Concrete,{.235f,.139f,.084f});
    const auto rust=tinted(Material::GalvanizedSteel,{.45f,.225f,.114f});
    foundation(b,4.45f,4.45f,.29f,.22f);
    b.plate(tinted(Material::ConcreteDark,{.235f,.178f,.12f}),{0,.74f,0},{4.24f,.57f,4.24f},.29f);
    // Two rusted ties hold the opposing plank faces together under the
    // weight of the earth. Rubble breaks up the otherwise flat fill.
    for(float side:sides) {
        b.plate(rust,{side*2.14f,1.35f,0},{.137f,.079f,4.12f});
        for(int i=0;i<8;i++) {
            const auto soil=tinted(Material::ConcreteDark,Vec3{.19f,.15f,.114f}*(1+.31f*std::sin(7.f*i+side)));
            const Vec3 p{side*(1.07f+.62f*std::cos(i*9.1f)),1.28f,i*.87f-3.1f};
            const float size=.43f+.17f*std::cos(i*9.6f+side);
            b.stack(soil,p,size*.51f,size,size*.47f,5);
        }
    }
    for(int face=0;face<4;++face) {
        const auto side=ry(face*pi*.5f);
        b.at(side,[&]{
            for(int j=0;j<3;++j) b.plate(j==1?timber:rust,{0,.51f+.49f*j,4.14f},{3.92f,.23f,.083f});
            b.plate(b.paint.hull,{0,1.24f,4.24f},{1.25f,.34f,.07f});
            b.plate(b.paint.stripe,{0,1.25f,4.32f},{.54f,.094f,.043f});
            // One post per corner. The upper wire and stanchions give way
            // under damage independently of the lower timber revetment.
            b.plate(timber,{-3.95f,1.06f,3.95f},{.22f,1.f,.22f},.061f);
        });
        wire.at(side,[&]{
            wire.plate(steel,{-3.95f,2.41f,3.95f},{.113f,.92f,.122f});
            wire.plate(b.paint.hull,{-3.95f,3.15f,3.95f},{.17f,.22f,.17f},.065f);
            wire.pipe(navy,{-3.95f,2.28f,3.95f},{3.95f,2.28f,3.95f},.091f,5);
            // Counterwound galvanized wire, with cross-cut barbs where the
            // strands meet. Small triangular sections keep long walls cheap.
            for(float turn:sides) {
                std::array<Vec3,33> coil;
                for(int j=0;j<=32;++j) {
                    const float a=j*.25f*pi;
                    coil[j]={-3.95f+j*(7.9f/32),2.52f+.59f*std::cos(a),3.84f+turn*.47f*std::sin(a)};
                }
                wire.color=turn>0?silver:steel;
                wire.tube(coil,.064f,3);
                for(int j=4;j<32;j+=4) {
                    const Vec3 barb{turn*.19f,.238f,.071f};
                    wire.pipe(silver,coil[j]-barb,coil[j]+barb,.055f,4);
                }
            }
        });
    }
}

// The two six-barrel drums rotate independently inside non-rotating muzzle
// guards. Collars are recessed so the bores remain visible from the front.
MeshRange rotaryCluster(WorldData& world) {
    Kit b(0);
    const float z=barrelTip(Structure::RotaryBattery,1).z;
    b.pipe(black,-back*.63f,back*(z+.28f),.131f,7);
    for(int i=0;i<6;++i) {
        const float angle=pi*i/3;
        const Vec3 axis{.287f*std::cos(angle),.287f*std::sin(angle),0};
        b.pipe(i%2?steel:silver,axis-back*.79f,axis+back*(z+.052f),.119f,7);
        b.pipe(black,axis+back*(z+.054f),axis+back*(z+.024f),.079f,7);
    }
    for(float t:{-1.42f,-2.66f,z+.26f})
        b.pipe(navy,back*t,back*(t-.135f),.467f,12);
    b.plate(hazard,{.455f,0,-2.723f},{.021f,.1f,.061f});
    return b.appendTo(world);
}

void unionGuns(Kit& b,Kit& mount,Kit& gun) {
    constexpr auto type=Structure::RotaryBattery;
    const auto [hull,stripe,lamp]=b.paint;
    const Vec3 axle=batteryPivot(type);
    casemate(b,navy,.28f,1.14f,3.98f,3.85f);
    casemate(b,steel,1.13f,2.77f,3.82f,2.98f);
    for(int i=0;i<4;i++) b.at(ry(.5f*pi*i),[&]{
        b.at(T({0,1.92f,3.47f})*rx(-.47f),[&]{
            b.plate(hull,{},{1.78f,.81f,.15f},.12f);
            for(int j=-2;j<3;++j) b.plate(navy,{j*.51f,0,.159f},{.18f,.54f,.065f},.05f);
        });
    });
    b.turntable(black,2.75f,3.27f,3.07f,3.07f,16);
    b.turntable(hull,2.93f,3.14f,3.13f,3.13f,16);
    b.turntable(lamp,3.25f,3.42f,2.5f,2.5f,16);
    mount.turntable(navy,3.4f,3.74f,2.68f,2.56f);
    mount.plate(hull,axle+Vec3{0,-.27f,.32f},{.94f,1.44f,1.61f},.21f);
    mount.plate(navy,axle+Vec3{0,1.15f,-.41f},{.83f,.34f,.81f},.16f);
    mount.plate(lamp,axle+Vec3{0,1.16f,-1.23f},{.56f,.117f,.053f});
    mount.pipe(steel,axle-right*2.52f,axle+right*2.52f,.37f,12);
    for(float s:sides) {
        const auto tip=barrelTip(type,s);
        const Vec3 p=right*tip.x;
        const Vec3 mag=p+Vec3{s*1.14f,4.52f,.61f};
        mount.plate(steel,mag,{.37f,1.04f,1.21f},.18f);
        mount.plate(hull,mag+right*(s*.335f),{.118f,.81f,1.02f},.082f);
        mount.plate(stripe,mag+up*1.032f,{.3f,.058f,.43f});
        for(int i=0;i<6;++i)
            mount.pipe(copper,mag+Vec3{-s*.21f,.54f,.21f*i-.72f},
                       mag+Vec3{-s*.57f,.82f,.21f*i-.72f},.091f,6);
        gun.plate(navy,p+back*.09f,{.734f,.765f,1.12f},.145f);
        gun.plate(hull,p+up*.041f,{.751f,.81f,.74f},.178f);
        gun.pipe(steel,p-back*.76f,p-back*1.31f,.638f,12);
        gun.pipe(hazard,p-back*1.12f,p-back*1.22f,.66f,12);
        gun.pipe(silver,p+back*1.21f,p+back*1.38f,.573f,12);
        gun.pipe(black,p+back*1.38f,p+back*1.41f,.43f,12);
        gun.plate(stripe,p+up*.859f,{.187f,.045f,.51f});
        gun.plate(navy,p+Vec3{0,-.57f,-2.09f},{.125f,.094f,1.39f});
        // The annular front cap is the same plane used for muzzle flashes.
        gun.color=steel;
        for(int i=0;i<16;++i) {
            const float a=i*pi/8, e=(i+1)*pi/8;
            const Vec3 x{std::cos(a),std::sin(a),0},y{std::cos(e),std::sin(e),0};
            gun.quad(tip+x*.49f,tip+y*.49f,tip+y*.56f,tip+x*.56f);
            gun.quad(tip+x*.56f,tip+y*.56f,tip+y*.56f+back*.14f,tip+x*.56f+back*.14f);
        }
    }
}

void caravanFlak(Kit& b,Kit& mount,Kit& gun) {
    constexpr auto type=Structure::Flak;
    const Vec3 axle=batteryPivot(type), tip=barrelTip(type,0);
    const auto [hull,stripe,lamp]=b.paint;
    // A field pedestal braced with four trail spades and concrete ballast.
    b.turntable(steel,.28f,1.1f,2.54f,2.11f,8);
    b.turntable(navy,1.05f,2.36f,1.77f,1.31f);
    for(int i=0;i<4;++i) b.at(ry((i+.5f)*pi*.5f),[&]{
        b.plate(steel,{0,.61f,3.72f},{.67f,.281f,.68f},.13f);
        b.at(T({0,1.26f,2.34f})*rx(.48f),[&]{
            b.plate(hull,{},{.39f,.259f,1.79f},.09f);
            b.plate(stripe,{0,.26f,.64f},{.363f,.052f,.161f});
        });
        b.stack(black,{0,.87f,3.76f},.146f,.26f,.26f,6);
    });
    b.turntable(hull,2.27f,2.69f,2.07f,2.07f);
    b.turntable(lamp,2.69f,2.82f,1.93f,1.93f);
    mount.turntable(navy,2.82f,3.02f,2.43f,2.32f);
    for(float s:sides) {
        mount.plate(steel,{s*.91f,3.76f,-.27f},{.23f,.914f,.63f},.13f);
        mount.pipe(black,axle+right*(s*.58f),axle+right*(s*1.42f),.41f,12);
        mount.pipe(silver,axle+right*(s*1.41f),axle+right*(s*1.55f),.304f,8);
        // Flat, folded shields leave the open breech accessible from behind.
        mount.at(T({s*1.62f,4.18f,-1.23f})*ry(s*-.34f)*rx(.16f),[&]{
            mount.plate(hull,{},{.861f,1.08f,.127f},.114f);
            mount.plate(stripe,{s*.51f,.21f,-.144f},{.109f,.851f,.036f});
            mount.plate(steel,{0,.98f,0},{.84f,.136f,.156f});
        });
    }
    mount.plate(steel,{-1.62f,3.31f,.81f},{.61f,.48f,.78f},.09f);
    for(int j=0;j<4;++j) {
        const Vec3 round{-1.97f+.25f*j,3.6f,.87f};
        mount.stack(copper,round,.78f,.119f,.119f,7);
        mount.stack(black,round+up*.78f,.22f,.119f,.052f,7);
    }
    gun.plate(steel,{0,0,.23f},{.55f,.49f,1.28f},.11f);
    gun.plate(navy,{0,0,1.24f},{.62f,.54f,.381f},.13f);
    gun.pipe(black,-back*.71f,-back*3.13f,.241f,12);
    gun.pipe(silver,-back*.96f,-back*1.91f,.331f,10);
    gun.pipe(hazard,-back*1.54f,-back*1.76f,.341f,10);
    gun.pipe(steel,-back*2.95f,tip+back*.033f,.369f,12);
    for(int i=0;i<3;i++) gun.pipe(black,tip+back*(.2f+.235f*i),tip+back*(.085f+.235f*i),.38f,12);
    gun.pipe(black,tip+back*.04f,tip,.22f,12);
    gun.pipe(copper,{0,-.33f,-.91f},{0,-.33f,-2.46f},.123f,8);
}

void laserEmplacement(Kit& b,Kit& mount,Kit& gun) {
    constexpr auto type=Structure::LaserTower;
    const auto [hull,stripe,lamp]=b.paint;
    const auto beam=tinted(Material::Neon,{.12f,.72f,1.f});
    const Vec3 axle=batteryPivot(type), tip=barrelTip(type,0);
    b.turntable(black,.27f,.71f,3.92f,3.84f,16);
    b.turntable(steel,.69f,1.23f,3.79f,3.19f,16);
    b.turntable(hull,1.21f,4.31f,2.44f,1.69f,12);
    // Ceramic capacitor stacks flank the raised optical bench.
    for(int i=0;i<4;++i) b.at(ry(pi*.5f*i),[&]{
        const Vec3 pin=back*2.75f;
        b.stack(navy,pin+up*.87f,3.29f,.776f,.591f,10);
        for(int n=0;n<5;++n) b.stack(n%2?silver:stripe,pin+up*(1.59f+.46f*n),.221f,.798f,.761f,10);
        b.stack(steel,pin+up*3.97f,.38f,.721f,.47f,10);
        b.stack(beam,pin+up*4.32f,.11f,.428f,.397f,10);
        b.cable(copper,{pin+up*4.43f,pin+up*4.64f,{0,4.64f,1.86f},{0,4.2f,1.52f}},.127f);
    });
    b.turntable(navy,4.29f,4.99f,1.96f,1.96f,16);
    b.turntable(beam,4.54f,4.86f,2.034f,2.034f,16);
    mount.turntable(steel,4.97f,5.29f,2.19f,2.19f,16);
    for(float s:sides) {
        mount.plate(hull,{s*1.58f,5.99f,-.22f},{.396f,1.13f,.794f},.23f);
        mount.pipe(navy,axle+right*(s*.91f),axle+right*(s*2.09f),.62f,16);
        mount.pipe(silver,axle+right*(s*2.07f),axle+right*(s*2.24f),.482f,16);
        mount.pipe(lamp,axle+right*(s*2.24f),axle+right*(s*2.32f),.35f,12);
    }
    gun.plate(navy,{0,0,.42f},{1.09f,.89f,1.41f},.318f);
    gun.plate(hull,{0,0,.66f},{1.105f,.918f,.72f},.249f);
    gun.plate(stripe,{0,.913f,.68f},{.23f,.051f,.617f});
    gun.pipe(beam,-back*.81f,tip+back*.13f,.456f,16);
    for(int i=0;i<4;++i) gun.at(rz(i*pi*.5f),[&]{
        gun.plate(stripe,{0,.727f,-1.75f},{.314f,.116f,1.031f},.083f);
        gun.plate(beam,{0,.855f,-1.72f},{.074f,.031f,.67f});
        gun.plate(steel,{0,.52f,1.84f},{.33f,.127f,.061f});
    });
    gun.pipe(navy,tip+back*.57f,tip+back*.16f,.841f,16);
    gun.pipe(silver,tip+back*.16f,tip+back*.08f,.743f,16);
    gun.pipe(black,tip+back*.08f,tip+back*.047f,.661f,16);
    gun.pipe(beam,tip+back*.05f,tip,.457f,16);
    gun.pipe(beam,back*1.81f,back*1.88f,.442f,12);
}
