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
    tracks(b);
    shell(b,navy,{{.43f,0,2.4f,3.8f},{1.55f,.04f,2.96f,4.55f},{2.36f,.04f,2.87f,4.44f}});
    shell(b,hull,{{2.24f,.04f,2.89f,4.44f},{2.89f,.45f,2.46f,3.8f}});
    for(float side:sides) {
        b.plate(stripe,{side*3.13f,2.66f,-2.61f},{.88f,.055f,.53f});
        b.pipe(silver,{side*2.85f,2.69f,.76f},{side*2.85f,2.69f,3.87f},.12f);
    }
    if(role==Role::Tank) {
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

void drawFieldTank(Frame& frame,const Unit& u,const Assembly& a,Arena arena,float clock,Vec4 tint) {
    // Tracks follow the terrain. The sprung hull pitches over a crest
    // and settles after recoil, including the gun and its mounting.
    const auto tracks=groundFrame(u.pos,u.baseYaw,arena);
    const float rolling=smoothstep(.35f,6.f,length(u.velocity));
    const auto fore=transformVector(tracks,back*3.1f);
    const float bump=rolling*std::clamp(.5f*(groundHeight(arena,u.pos+fore)+
        groundHeight(arena,u.pos-fore))-u.pos.y,-.35f,.35f);
    const float stroke=.048f*rolling*std::sin(u.phase*2.f);
    const auto base=tracks*T(up*(stroke+.43f*bump-.085f*u.recoil))*
        rx(.22f*stroke+.035f*u.recoil)*rz(rolling*.013f*std::sin(u.phase+u.id));
    emit(frame,a.body,base,tint);
    if(u.role==Role::Tank) {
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
