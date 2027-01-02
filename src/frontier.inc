// The Line tank, mine tender and mobile HQ share a track gauge, but each
// turret or deployable module has its own pivot and wreckage bounds.
void pressurePlate(Kit& b,Vec3 p) {
    b.stack(black,p,.22f,1.08f,1.03f,10);
    b.stack(steel,p+up*.22f,.33f,1.03f,.76f,10);
    b.stack(hazard,p+up*.55f,.08f,.75f,.75f,10);
    b.stack(navy,p+up*.63f,.08f,.54f,.54f,10);
    b.stack(b.paint.lamp,p+up*.71f,.08f,.23f,.23f,8);
}

Assembly fieldTank(WorldData& world,int team,Role role) {
    Kit b(team),top(team),mount(team);
    const auto [hull,stripe,lamp]=b.paint;
    shell(b,navy,{{.43f,0,2.4f,3.8f},{1.55f,.04f,2.96f,4.55f},{2.36f,.04f,2.87f,4.44f}});
    shell(b,hull,{{2.24f,.04f,2.89f,4.44f},{2.89f,.45f,2.46f,3.8f}});
    for(float side:sides) {
        b.plate(stripe,{side*3.13f,2.66f,-2.61f},{.88f,.055f,.53f});
        b.pipe(silver,{side*2.85f,2.69f,.76f},{side*2.85f,2.69f,3.87f},.12f);
    }
    if(role==Role::Crucible || role==Role::Tempest) {
        const bool furnace=role==Role::Crucible;
        const auto glow=tinted(Material::Neon,furnace?Vec3{1,.19f,.008f}:Vec3{.31f,.29f,1});
        b.stack(steel,{0,2.77f,0},.68f,2.42f,2.19f,12);
        top.plate(navy,{0,-.8f,.3f},{2.04f,.6f,1.96f},.33f);
        for(float s:sides) {
            const float x=s*2.08f;
            top.plate(hull,{x,-.18f,.31f},{.58f,1.06f,1.74f},.32f);
            top.plate(stripe,{x,.87f,.21f},{.25f,.07f,1.35f});
            top.pipe(steel,{x,0,0},{s*2.74f,0,0},.6f);
            top.pipe(lamp,{s*2.74f,0,0},{s*2.82f,0,0},.32f);
            if(furnace) {
                // Heat-shielded feed tanks and glowing slits between the jackets.
                b.stack(copper,{s*1.12f,2.8f,3.04f},1.95f,.89f,.85f,10);
                for(int i=0;i<3;++i)
                    b.stack(i==1?glow:black,{s*1.12f,3.f+i*.7f,3.04f},.18f,.93f,.93f,10);
                b.stack(steel,{s*1.12f,4.7f,3.04f},.22f,.84f,.57f,10);
            } else {
                // Twin high-voltage rails, stepped ceramic insulators and return leads.
                const float a=s*1.03f;
                mount.pipe(copper,{a,0,1.6f},{a,0,-3.6f},.3f);
                for(int i=0;i<7;++i) {
                    const float z=.77f-i*.61f;
                    mount.pipe(i%2?glow:ivory,{a,0,z},{a,0,z-.27f},.62f);
                }
                mount.pipe(steel,{a,0,-3.56f},{s*.55f,0,-4.36f},.34f);
                mount.pipe(glow,{s*.55f,0,-4.36f},{s*.52f,0,-4.48f},.32f);
                b.stack(black,{a,2.84f,3.1f},1.1f,.68f,.65f);
                for(int i=0;i<4;++i)
                    b.stack(i==3?glow:silver,{a,3.94f+i*.32f,3.1f},.16f,.74f,.74f);
            }
        }
        if(furnace) {
            mount.pipe(black,{0,0,1.3f},{0,0,-3.74f},1.32f,12);
            for(int i=0;i<4;++i) {
                const float z=-i*.93f;
                mount.pipe(i==3?steel:hull,{0,0,z},{0,0,z-.68f},1.49f,12);
                mount.pipe(glow,{0,0,z-.68f},{0,0,z-.82f},1.36f,12);
            }
            mount.pipe(copper,{0,0,-3.65f},{0,0,-3.9f},1.5f,12);
            mount.pipe(black,{0,0,-3.9f},{0,0,-3.94f},1.23f,12);
            mount.pipe(glow,{0,0,-3.94f},{0,0,-3.97f},.91f,12);
        } else {
            mount.plate(hull,{0,0,1.4f},{1.58f,.87f,.54f},.18f);
            mount.pipe(glow,{0,0,.92f},{0,0,-2.16f},.17f);
        }
    } else if(role==Role::Resonator) {
        // A forked cradle supports three widening transducer rings. The
        // copper driver and its ceramic throat are visible down the bore.
        b.stack(black,{0,2.77f,0},.69f,2.52f,2.14f,12);
        b.stack(stripe,{0,3.38f,0},.14f,2.14f,2.14f,12);
        for(float side:sides) {
            for(int i=0;i<5;++i)
                b.plate(steel,{side*1.52f,3.01f,2.2f+.38f*i},{.87f,.11f,.12f});
            top.plate(hull,{side*1.94f,-.41f,.59f},{.58f,1.08f,2.05f},.33f);
            top.plate(stripe,{side*1.94f,.65f,.58f},{.3f,.08f,1.47f});
            top.pipe(black,{side*1.15f,0,0},{side*2.67f,0,0},.69f,12);
            top.pipe(lamp,{side*2.67f,0,0},{side*2.76f,0,0},.43f,10);
            top.pipe(copper,{side*1.55f,.13f,1.61f},{side*.73f,.13f,2.74f},.19f);
        }
        top.plate(navy,{0,-.52f,1.42f},{1.63f,.82f,1.55f},.27f);
        optics(top,{0,.45f,2.13f},.78f);
        mount.pipe(steel,{0,0,1.46f},{0,0,-1.62f},1.26f,12);
        mount.pipe(black,{0,0,-1.6f},{0,0,-2.14f},.92f,12);
        mount.pipe(lamp,{0,0,-2.14f},{0,0,-2.43f},.63f,12);
        for(int i=0;i<3;++i) {
            const float r=1.38f+i*.54f,z=-1.24f-i*1.42f;
            for(int j=0;j<12;++j) {
                const auto point=[&](int k) {
                    const float a=2*pi*k/12;
                    return Vec3{r*std::cos(a),r*std::sin(a),z};
                };
                const auto p=point(j),q=point(j+1);
                mount.pipe(i==2?hull:copper,p,q,.23f,6);
                mount.pipe(i==2?lamp:silver,lerp(p,q,.04f)-back*.22f,lerp(p,q,.96f)-back*.22f,.093f,6);
                if(j%3==0 && i) mount.pipe(navy,p,{p.x*(r-.54f)/r,p.y*(r-.54f)/r,z+1.42f},.16f);
            }
        }
    } else if(role==Role::Tank) {
        for(int i=0;i<5;++i) b.plate(steel,{0,2.94f,2.45f+.33f*i},{1.56f,.08f,.11f});
        b.stack(black,{0,2.81f,-.21f},.27f,2.18f,2.18f,12);
        shell(top,hull,{{-.56f,0,1.98f,1.83f},{.22f,.06f,2.31f,2.08f},{.99f,.29f,1.73f,1.67f}});
        top.plate(stripe,{0,.93f,.15f},{.48f,.08f,1.55f});
        top.stack(navy,{-.94f,.99f,.62f},.23f,.71f,.62f,10);
        top.stack(steel,{-.94f,1.21f,.62f},.11f,.59f,.51f,10);
        top.pipe(black,{-1.14f,1.35f,.62f},{-.74f,1.35f,.62f},.074f);
        for(float side:sides) {
            // Weld the lifting eyes to the shoulder of the cast turret.
            const float x=side*1.58f;
            deckWeld(top,{x,.95f,-.55f},{x,.95f,.18f});
            top.cable(steel,{{x,1.f,-.45f},{x,1.27f,-.39f},{x,1.27f,-.08f},{x,1.f,-.02f}},.074f);
        }
        optics(top,{.94f,1.17f,-.47f},.46f);
        top.pipe(black,{-1.39f,.21f,1.52f},{-1.39f,2.4f,1.86f},.061f);
        mount.plate(steel,{0,0,-1.7f},{.84f,.52f,.71f},.24f);
        mount.pipe(black,{0,0,-2.25f},{0,0,-5.64f},.24f,10);
        mount.pipe(silver,{0,0,-2.36f},{0,0,-3.22f},.32f,10);
        mount.plate(navy,{0,0,-5.21f},{.34f,.32f,.41f},.12f);
        mount.plate(stripe,{0,0,-5.07f},{.35f,.33f,.08f});
    } else if(role==Role::Minelayer) {
        b.plate(hull,{0,3.49f,-2.16f},{2.22f,.96f,1.26f},.48f);
        optics(b,{0,3.71f,-3.38f},1.53f);
        b.plate(hazard,{0,4.42f,-2.16f},{1.25f,.095f,.46f});
        for(float side:sides) {
            for(int j=0;j<2;++j) pressurePlate(top,{side*1.14f,.02f,.27f+j*2.21f});
            top.plate(stripe,{side*2.48f,.45f,1.55f},{.21f,.54f,2.62f},.12f);
            mount.plate(hazard,{side*1.38f,0,1},{.12f,.29f,1.09f});
        }
        for(int j=0;j<6;++j) mount.pipe(steel,{-1.3f,0,j*.37f},{1.3f,0,j*.37f},.15f);
    } else {
        // Low cab, outriggers, folded gantries, and an elevated survey dish.
        for(float s:sides) {
            b.plate(steel,{s*3.08f,2.94f,0},{.91f,.23f,5.35f},.16f);
            for(float z:sides) {
                b.stack(black,{s*3.08f,.61f,z*5.25f},.45f,.99f,.94f);
                b.stack(hazard,{s*3.08f,1.06f,z*5.25f},2.31f,.62f,.74f);
                b.stack(steel,{s*3.08f,3.37f,z*5.25f},.63f,.72f,.62f);
            }
            b.plate(hull,{s*2.88f,4.72f,1.08f},{.95f,1.51f,3.86f},.36f);
            for(int k=0;k<4;++k) {
                b.plate(stripe,{s*2.88f,6.21f,-1.7f+1.82f*k},{.87f,.11f,.29f},.07f);
                b.plate(navy,{s*3.81f,4.71f,-1.7f+1.82f*k},{.09f,1.05f,.69f},.07f);
            }
            b.pipe(copper,{s*1.74f,5.38f,-1.68f},{s*1.74f,5.38f,4.46f},.22f);
        }
        b.plate(navy,{0,3.4f,0},{2.22f,1.83f,5.2f},.29f);
        b.plate(hull,{0,4.36f,-4.04f},{2.44f,1.54f,1.87f},.49f);
        optics(b,{0,4.74f,-5.87f},1.84f);
        b.plate(stripe,{0,5.91f,-4.16f},{.51f,.08f,1.4f});
        b.stack(steel,{0,5.21f,1.37f},1.33f,1.53f,1.07f,12);
        top.pipe(hull,{-1.53f,.72f,0},{1.53f,.72f,0},.69f,8);
        optics(top,{0,.73f,-.6f},1.18f);
        mount.pipe(navy,{0,0,0},{0,2.42f,0},.13f);
        mount.plate(lamp,{0,2.45f,0},{.21f,.23f,.21f},.09f);
    }
    return {b.appendTo(world),top.appendTo(world),mount.appendTo(world)};
}

void drawFieldTank(Frame& frame,const Unit& u,const Assembly& a,titan::Ground arena,
                   const Mat4& chassis,float clock,Vec4 tint) {
    // Tracks follow the terrain. The sprung hull pitches over a crest
    // and settles after recoil, including the gun and its mounting.
    const float rolling=smoothstep(.35f,6.f,length(u.velocity));
    const auto fore=transformVector(chassis,back*(3.1f*modelScale(u)));
    const float bump=rolling*std::clamp(.5f*(groundHeight(arena,u.pos+fore)+
        groundHeight(arena,u.pos-fore))-u.pos.y,-.35f,.35f);
    const float stroke=.048f*rolling*std::sin(u.phase*2.f);
    const auto base=chassis*T(up*(stroke+.43f*bump-.085f*u.recoil))*
        rx(.22f*stroke+.035f*u.recoil)*rz(rolling*.013f*std::sin(u.phase+u.id));
    emit(frame,a.body,base,tint);
    if(specialistTank(u.role)) {
        const auto cradle=base*T(up*4.8f)*ry(u.baseYaw-u.yaw);
        emit(frame,a.moving,cradle,tint);
        emit(frame,a.barrel,cradle*rx(u.role==Role::Crucible?pi*.25f:u.pitch)*T(back*(u.recoil*.52f)),tint);
    } else if(u.role==Role::Tank) {
        auto aim=base*T({0,3.65f,-.21f})*ry(u.baseYaw-u.yaw);
        emit(frame,a.moving,aim,tint);
        emit(frame,a.barrel,aim*rx(u.pitch)*T(back*(u.recoil*.73f)),tint);
    } else if(u.role==Role::Minelayer) {
        emit(frame,a.moving,base*T(up*2.95f),tint);
        emit(frame,a.barrel,base*T({0,2.91f,3.65f})*rx(.67f),tint);
    } else {
        emit(frame,a.moving,base*T({0,6.54f,1.37f})*ry(clock*1.4f),tint);
        emit(frame,a.barrel,base*T({1.84f,5.73f,-2.98f}),tint);
    }
}
