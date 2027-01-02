// Specialist vehicles use the same material IDs and indexed parts as the
// rest of the fleet. Only pivots and instance transforms change during play.
void optics(Kit& b, Vec3 p, float w) {
    b.plate(black,p,{w,.31f,.16f},.12f);
    b.plate(b.paint.lamp,p-back*.17f,{w*.75f,.15f,.025f});
    b.plate(silver,p+up*.33f,{w+.08f,.055f,.19f});
}

void tracks(Kit& b) {
    for(float side:sides) {
        const float x=side*3.06f;
        b.plate(black,{x,1.12f,0},{.89f,1.13f,4.27f},.56f);
        for(int i=-3;i<=3;i++) {
            Vec3 hub{x+side*.78f,1.08f,i*1.12f};
            b.pipe(steel,hub,hub+right*(side*.16f),.54f,12);
            b.pipe(i%3?navy:b.paint.stripe,hub+right*(side*.16f),hub+right*(side*.21f),.31f);
        }
        for(float end:sides) for(int k=0;k<4;k++)
            b.plate(steel,{x,.59f+k*.39f,end*4.28f},{.9f,.095f,.095f});
        b.plate(b.paint.hull,{x,2.38f,0},{1.04f,.25f,4.48f},.19f);
        for(float z:{-1.82f,1.82f})
            deckWeld(b,{x-.81f,2.59f,z},{x+.81f,2.59f,z});
        // Hinged skirt doors with polished catches and dark joints.
        for(float z:{-3.78f,3.78f}) {
            b.plate(navy,{x,2.64f,z},{.57f,.059f,.24f},.09f);
            b.pipe(steel,{x-.40f,2.71f,z},{x+.40f,2.71f,z},.095f);
            for(float q:sides) b.plate(silver,{x+q*.31f,2.72f,z},{.063f,.11f,.141f});
        }
        for(int i=-2;i<=2;++i) {
            b.plate(i==1?b.paint.stripe:navy,{x+side*.89f,2.04f,i*1.56f},{.18f,.43f,.73f},.12f);
            b.plate(silver,{x+side*1.08f,2.17f,i*1.56f},{.04f,.063f,.37f});
        }
        optics(b,{x,2.31f,-4.41f},.51f);
    }
}

Assembly armored(WorldData& w,int team,bool siege,MeshRange& outrigger) {
    Kit b(team),top(team),gun(team);
    tracks(b);
    shell(b,navy,{{.62f,0,2.37f,3.55f},{2.18f,-.21f,2.95f,4.78f},{2.88f,0,2.83f,4.21f}});
    if(!siege) {
        shell(b,b.paint.hull,{{2.7f,.06f,2.82f,4.28f},{3.59f,.4f,2.61f,3.87f},{4.25f,1.12f,2.38f,3.02f}});
        optics(b,{0,3.56f,-3.44f},1.95f);
        for(float s:sides) {
            for(int j=0;j<4;++j)
                b.plate(black,{s*2.6f,3.54f,-1.47f+j*1.29f},{.11f,.23f,.47f},.085f);
            b.plate(b.paint.stripe,{s*1.81f,4.24f,1.05f},{.34f,.06f,2.44f});
            b.pipe(silver,{s*1.81f,3.69f,4.11f},{s*1.81f,1.32f,4.26f},.11f);
        }
        b.plate(navy,{0,2.6f,4.24f},{1.53f,1.24f,.11f},.09f);
        for(int k=0;k<5;++k)b.plate(steel,{0,1.81f+.38f*k,4.37f},{1.28f,.095f,.06f});
        top.turntable(black,0,.24f,1.28f,1.16f);
        top.turntable(steel,.23f,.52f,1.15f,1.f);
        top.plate(b.paint.hull,{0,.73f,0},{.84f,.37f,.92f},.21f);
        optics(top,{0,.76f,-.89f},.57f);
        top.pipe(black,{.61f,.9f,.5f},{.69f,2.84f,.77f},.046f);
        gun.plate(b.paint.stripe,{0,.07f,0},{1.18f,.09f,1.09f},.09f);
        gun.plate(ivory,{0,.17f,0},{.17f,.035f,.77f});
        for(float s:sides) gun.plate(ivory,{s*.47f,.17f,0},{.30f,.035f,.17f});
    } else {
        Kit arm(team);
        arm.pipe(black,{},{1.35f,-.49f,0},.36f);
        arm.pipe(silver,{1.14f,-.48f,0},{2.05f,-.9f,0},.26f);
        arm.plate(hazard,{2.04f,-.83f,0},{.56f,.29f,.49f},.17f);
        arm.pipe(steel,{2.04f,-.89f,0},{2.04f,-1.97f,0},.23f);
        arm.plate(black,{2.04f,-2.14f,0},{.81f,.24f,.78f},.14f);
        outrigger=arm.appendTo(w);
        b.turntable(steel,2.76f,3.36f,2.57f,2.49f,20);
        for(int j=0;j<6;++j)b.plate(black,{0,2.89f,2.54f+j*.26f},{1.79f,.075f,.083f});
        top.plate(navy,{0,-.17f,.47f},{2.4f,1.06f,2.42f},.54f);
        for(float s:sides) {
            top.plate(b.paint.hull,{s*1.91f,.16f,.12f},{1.f,1.15f,2.51f},.41f);
            top.plate(b.paint.stripe,{s*1.84f,1.26f,-.35f},{.39f,.095f,1.55f});
            top.pipe(steel,{s*2.78f,.05f,0},{s*3.06f,.05f,0},.79f,16);
            top.pipe(hazard,{s*3.05f,.05f,0},{s*3.12f,.05f,0},.47f,16);
            for(int k=0;k<4;++k)top.plate(black,{s*1.86f,1.32f,1.13f+.27f*k},{.67f,.06f,.08f});
            optics(top,{s*1.85f,.2f,-2.35f},.57f);
        }
        gun.plate(black,{0,0,-1.14f},{.98f,.95f,1.81f},.36f);
        gun.pipe(steel,{},-back*6.71f,.49f,16);
        gun.pipe(silver,-back*3.f,-back*4.7f,.6f,16);
        gun.pipe(b.paint.stripe,-back*4.76f,-back*5.12f,.58f,16);
        gun.plate(navy,-back*6.52f,{.88f,.72f,.81f},.23f);
        gun.pipe(black,-back*7.26f,-back*7.4f,.49f,14);
        for(int k=0;k<3;++k)gun.plate(steel,-back*(6.1f+.4f*k),{.91f,.76f,.071f},.06f);
    }
    return {b.appendTo(w),top.appendTo(w),gun.appendTo(w)};
}

Assembly maritime(WorldData& w,int team,bool sub) {
    Kit b(team),mast(team),detail(team);
    if(sub) {
        // Narrow pressure hull with tapered bow, stern planes and a shrouded propulsor.
        b.at(rx(pi*.5f)*Mat4::scale({1,1,.69f}),[&]{
            const Vec2 hull[]{{.07f,-8.25f},{1.08f,-7.95f},{1.82f,-7.22f},{2.18f,-5.24f},
                {2.26f,-2.14f},{2.08f,3.13f},{1.39f,5.86f},{.68f,7.14f},{.56f,7.7f}};
            b.color=navy;b.lathe(hull,24);
            for(float z:{-5.01f,-4.51f,3.06f}) b.turntable(b.paint.stripe,z,z+.23f,2.21f,2.22f,24);
        });
        b.plate(b.paint.hull,{0,1.35f,-.08f},{1.04f,.31f,4.39f},.24f);
        b.plate(steel,{0,2.25f,.37f},{.74f,1.19f,1.48f},.53f);
        b.plate(b.paint.stripe,{0,3.18f,.36f},{.76f,.27f,1.36f},.21f);
        b.plate(black,{0,3.47f,.36f},{.69f,.12f,1.19f},.12f);
        b.plate(steel,{0,1.05f,6.42f},{.16f,1.45f,.68f},.12f);
        for(float s:sides){
            b.plate(steel,{s*2.11f,.21f,6.31f},{1.33f,.14f,.57f},.14f);
            b.plate(b.paint.hull,{s*1.56f,2.41f,0},{.96f,.12f,.64f},.11f);
            for(int k=0;k<3;++k)b.plate(black,{s*.47f,1.69f,-3.67f+.72f*k},{.28f,.04f,.28f});
            detail.pipe(b.paint.lamp,{s*.51f,0,0},{s*.51f,.13f,0},.15f);
        }
        mast.pipe(black,{},{0,1.59f,0},.12f);
        optics(mast,{0,1.54f,0},.46f);
    } else {
        shell(b,navy,{{-.93f,0,2.95f,6.4f},{.64f,0,4.18f,7.72f},{1.23f,0,4.01f,7.54f}});
        b.plate(steel,{0,1.29f,0},{3.82f,.16f,6.92f});
        for(int j=-7;j<=7;++j)b.plate(black,{0,1.47f,.77f*j},{2.24f,.04f,.066f});
        for(float s:sides) {
            b.plate(b.paint.hull,{s*3.15f,2.12f,0},{.86f,.91f,6.85f},.28f);
            for(int j=0;j<6;j++) b.plate(navy,{s*3.17f,3.02f,j*1.96f-4.9f},{.72f,.12f,.79f},.09f);
            for(int j=0;j<5;++j)b.plate(black,{s*4.03f,1.55f,j*2.71f-5.31f},{.16f,.65f,.38f},.15f);
            b.plate(hazard,{s*2.09f,1.51f,0},{.11f,.06f,5.28f});
        }
        b.plate(b.paint.stripe,{0,3.09f,5.01f},{3.31f,1.57f,1.58f},.36f);
        b.plate(ivory,{0,4.76f,5.01f},{3.46f,.19f,1.73f},.17f);
        optics(b,{0,4.08f,3.46f},2.65f);
        b.pipe(steel,{0,4.93f,5.03f},{0,6.4f,5.03f},.19f);
        mast.plate(ivory,{},{1.54f,.17f,.34f},.13f);
        detail.plate(navy,{0,1.23f,0},{2.46f,1.25f,.22f},.14f);
        for(int k=0;k<4;k++)detail.plate(hazard,{0,.36f+.57f*k,-.23f},{2.21f,.09f,.04f});
    }
    return {b.appendTo(w),mast.appendTo(w),detail.appendTo(w)};
}

Assembly airTransport(WorldData& w,int team,bool recovery) {
    Kit b(team),rotor(team),base(team);
    const auto paint=b.paint.hull;
    if(recovery) {
        b.plate(steel,{0,1.64f,.35f},{1.66f,1.01f,6.52f},.69f);
        b.plate(paint,{0,1.46f,-5.27f},{2.07f,1.7f,2.38f},.94f);
        optics(b,{0,1.58f,-7.55f},1.35f);
        for(float s:sides) {
            b.plate(b.paint.stripe,{0,2.14f,s*4.29f},{6.62f,.74f,1.03f},.52f);
            b.plate(black,{s*1.76f,1.51f,.21f},{.93f,1.24f,2.35f},.57f);
            for(int j=0;j<7;++j)
                b.plate(silver,{s*1.81f,2.73f,-1.45f+j*.52f},{.63f,.08f,.1f});
            b.pipe(copper,{s*1.64f,.84f,1.09f},{s*1.64f,.84f,3.54f},.55f,12);
            for(float z:sides){
                Vec3 lift{s*3.1f,1.47f,z*3.04f};
                b.pipe(steel,lift,lift-up*1.75f,.36f);
                b.plate(hazard,lift-up*1.62f,{.59f,.27f,.62f},.18f);
                b.pipe(black,lift+up*.82f,lift+back*(z*1.38f),.27f);
            }
        }
        // Ducted lift fans. Recessed blades leave the team-colored ring visible.
        for(int i=0;i<24;i++)base.at(ry(2*pi*i/24),[&]{
            base.plate(i%6==0?hazard:paint,{0,0,3.11f},{.43f,.48f,.22f},.08f);
            base.plate(black,{0,-.47f,3.11f},{.43f,.16f,.24f},.06f);
            if(i%6==0)base.pipe(steel,{0,-.42f,0},{0,-.42f,3.13f},.13f);
        });
    } else {
        shell(b,navy,{{-.81f,.5f,1.72f,5.04f},{.41f,-.2f,2.53f,6.62f},{2.79f,0,2.71f,6.41f},{4.14f,.38f,1.95f,5.79f}});
        b.plate(paint,{0,3.89f,.45f},{2.26f,.58f,5.62f},.52f);
        b.plate(b.paint.stripe,{0,1.51f,-5.42f},{2.08f,1.61f,1.71f},.83f);
        optics(b,{0,1.95f,-7.09f},1.51f);
        for(float s:sides) {
            b.plate(paint,{s*2.35f,1.44f,.13f},{.47f,1.63f,4.14f},.39f);
            for(int j=0;j<6;++j)b.plate(black,{s*2.83f,2.19f,-2.99f+j*1.17f},{.065f,.46f,.41f});
            b.pipe(steel,{s*2.26f,3.76f,1.09f},{s*2.26f,3.76f,5.09f},.79f,14);
            b.pipe(black,{s*2.26f,3.76f,4.98f},{s*2.26f,3.76f,5.21f},.57f,14);
            b.pipe(navy,{s*2.61f,-.74f,-4.f},{s*2.61f,-.74f,4.f},.21f);
            for(float z:sides)b.pipe(silver,{s*2.61f,-.74f,z*2.7f},{s*1.71f,.64f,z*2.7f},.18f);
        }
        b.plate(navy,{0,1.51f,6.37f},{1.85f,1.32f,.11f});
        for(int j=0;j<5;++j)b.plate(steel,{0,.61f+j*.45f,6.53f},{1.62f,.09f,.055f});
        base.turntable(navy,-1.69f,-.27f,1.21f,.54f);
        base.turntable(hazard,-.45f,.13f,.61f,.48f);
    }
    rotor.turntable(b.paint.stripe,-.43f,.48f,.67f,.55f,14);
    const int blades=recovery?7:4;
    const float r=recovery?2.89f:5.86f;
    for(int i=0;i<blades;i++)rotor.at(ry(i*2*pi/blades)*rx(.046f),[&]{
        rotor.plate(black,{0,0,r*.54f},{.27f,.091f,r*.44f},.08f);
        rotor.plate(hazard,{0,.035f,r-.31f},{.28f,.089f,.18f});
        rotor.pipe(silver,{0,.11f,.19f},{0,.11f,1.29f},.11f);
    });
    return {b.appendTo(w),rotor.appendTo(w),base.appendTo(w)};
}

void drawExpedition(Frame& frame,const Unit& u,const Assembly& a,MeshRange stabilizer,
                    Vec4 tint,titan::Ground arena,float clock,float gait,float seconds) {
    const bool boat=u.role==Role::LandingCraft || u.role==Role::Submarine;
    const bool airUnit=u.role==Role::Carrier || u.role==Role::Dropship;
    Mat4 base=boat || airUnit ? T(u.pos)*ry(-u.baseYaw) : groundFrame(u.pos,u.baseYaw,arena);
    if(boat) {
        const bool sub=u.role==Role::Submarine;
        const float depth=sub?1.12f*(1.f-smoothstep(0.f,.67f,float(u.revealedUntil)/tickRate-seconds)):0.f;
        base=base*T(up*(.11f*std::sin(clock*2.3f)-depth))*rz(.031f*std::sin(clock*1.57f));
        emit(frame,a.body,base,tint);
        if(sub) {
            emit(frame,a.moving,base*T({0,3.37f,.37f})*ry(clock*.45f),tint);
            emit(frame,a.barrel,base*T({0,1.65f,-2.62f}),tint);
        } else {
            emit(frame,a.moving,base*T({0,6.41f,5.03f})*ry(clock*2.9f),tint);
            emit(frame,a.barrel,base*T({0,1.35f,-6.85f})*rx(-.19f),tint);
        }
    } else if(airUnit) {
        base=base*T(up*(.22f*std::sin(clock*2.4f)))*rx(-gait*.083f);
        emit(frame,a.body,base,tint);
        const auto lift=[&](Vec3 p,float direction) {
            const Mat4 pivot=base*T(p);
            emit(frame,a.barrel,pivot,tint);
            emit(frame,a.moving,pivot*ry(direction*clock*17.f),tint,false);
        };
        if(u.role==Role::Carrier) {
            for(float s:sides) for(float z:sides)lift({s*6.66f,2.85f,z*4.29f},z*s);
        } else {
            lift({0,5.58f,-5.21f},1);
            lift({0,6.02f,5.21f},-1);
        }
    } else {
        emit(frame,a.body,base,tint);
        if(u.role==Role::APC) {
            emit(frame,a.moving,base*T({0,4.19f,-1.26f})*ry(.38f*std::sin(clock)),tint);
            emit(frame,a.barrel,base*T({0,4.21f,1.76f}),tint);
        } else {
            const float p=smoothstep(0.f,1.f,u.deployment);
            for(float s:sides)for(float z:sides)
                emit(frame,stabilizer,base*T({s*2.19f,2.69f-.34f*p,z*2.67f})*
                     ry(s>0?0.f:pi)*rz((1-p)*1.59f),tint);
            const auto turret=T(u.pos+up*(4.2f+p*.83f))*ry(-u.yaw);
            emit(frame,a.moving,turret,tint);
            emit(frame,a.barrel,turret*rx(.032f+p*.21f)*T(back*(u.heavyRecoil*1.01f))*
                 Mat4::scale({1,1,.94f+p*.14f}),tint);
        }
    }
}
