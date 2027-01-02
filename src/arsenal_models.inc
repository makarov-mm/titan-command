// Mobile faction equipment. Every frame references the same set of indexed
// parts. The same hinges also pose Workshop previews and destroyed vehicles.
namespace arsenalArt {
constexpr Vec3 railPin{0,4.35f,3.55f}, tailAxle{.63f,2.38f,8.85f};
const auto amber=tinted(Material::SignalAmber);
const auto dimGlass=tinted(Material::WindowGlass,{.045f,.126f,.173f});

MeshRange grenade(WorldData& world) {
    Kit b(0);
    b.stack(black,-up*.17f,.3f,.127f,.154f,8);
    b.stack(hazard,up*.1f,.08f,.16f,.12f,8);
    b.stack(steel,up*.18f,.12f,.08f,.06f,6);
    b.plate(silver,{.09f,.16f,-.04f},{.026f,.17f,.038f});
    return b.appendTo(world);
}

Assembly atlas(WorldData& world) {
    Kit bed(0),rails(0),missile(0);
    const auto [paint,trim,light]=bed.paint;
    tracks(bed);
    shell(bed,navy,{{.62f,0,2.41f,4.15f},{2.11f,0,2.89f,4.81f},{2.91f,0,2.86f,4.47f}});
    bed.plate(steel,{0,2.95f,0},{2.64f,.11f,4.34f},.08f);
    bed.plate(black,{0,1.64f,-4.76f},{2.34f,.48f,.21f},.17f);
    for(int i=-3;i<=3;i++) bed.plate(steel,{i*.59f,1.64f,-4.98f},{.12f,.35f,.036f});
    specialistArt::hinge(bed,railPin,2.34f,.52f);
    for(float side:sides) {
        const float x=side*2.7f;
        // Two low cab sections let the horizontal missile overhang the glacis.
        bed.plate(paint,{x,3.16f,-2.62f},{1.04f,.59f,1.61f},.24f);
        bed.plate(dimGlass,{x,4.04f,-2.78f},{.91f,.42f,1.36f},.29f);
        bed.plate(paint,{x,4.55f,-2.55f},{1.f,.19f,1.49f},.14f);
        bed.plate(trim,{x,4.76f,-3.39f},{.91f,.047f,.23f});
        bed.plate(steel,{x,4.04f,-4.13f},{.065f,.39f,.049f});
        bed.stack(amber,{x+side*.64f,4.76f,-1.64f},.21f,.164f,.12f);
        bed.plate(navy,{x,3.29f,.07f},{1.04f,.62f,.98f},.12f);
        for(int i=-2;i<=2;++i)
            bed.plate(steel,{x,3.94f,.03f+i*.32f},{.87f,.047f,.091f});
        bed.plate(paint,{x,3.18f,2.78f},{1.09f,.57f,1.46f},.15f);
        bed.plate(steel,{side*2.06f,3.81f,3.54f},{.41f,.76f,.83f},.124f);
        bed.stack(black,{x+side*.54f,3.69f,2.35f},1.13f,.29f,.29f,10);
        bed.stack(copper,{x+side*.54f,4.55f,2.35f},.17f,.31f,.31f,10);
        bed.plate(light,{x,3.19f,4.25f},{.48f,.129f,.042f});
        // Lattice guide rails rotate together, independently of the payload.
        const float r=side*1.04f;
        rails.plate(steel,{r,-.49f,-3.86f},{.17f,.13f,4.27f});
        rails.plate(paint,{r,.01f,-3.86f},{.19f,.17f,4.27f});
        for(int i=0;i<8;i++) {
            const float edge=-i*.97f;
            rails.pipe(i%4?navy:hazard,{r,-.49f,edge},{r,0,edge-.5f},.117f,6);
            rails.pipe(navy,{r,0,edge-.5f},{r,-.49f,edge-.97f},.102f,6);
        }
        rails.plate(hazard,{r,.03f,-7.61f},{.21f,.22f,.231f});
        for(float z:{-.39f,-3.52f,-6.84f})
            rails.pipe(steel,{r,0,z},{r*.72f,.67f,z},.18f);
    }
    for(int i=0;i<=6;++i)
        rails.plate(black,{0,-.17f,-1.27f*i},{1.06f,.19f,.12f});
    rails.plate(steel,{0,.84f,.34f},{1.36f,1.25f,.19f},.16f);
    rails.plate(copper,{0,1.91f,.32f},{1.39f,.19f,.26f},.14f);
    // Axis along local -Z. Fins, nozzle, stencil bands and the tapered nose
    // all leave the rail as one part when the launcher fires.
    missile.at(T({0,1.16f,0})*rx(-pi*.5f),[&]{
        missile.turntable(black,-.15f,.46f,.65f,.38f,16);
        missile.turntable(steel,.42f,1.2f,.77f,.97f,16);
        missile.turntable(trim,1.14f,7.53f,.97f,.92f,16);
        missile.turntable(paint,3.11f,5.51f,.98f,.97f,16);
        missile.turntable(black,1.19f,1.51f,.99f,.99f,16);
        missile.turntable(hazard,5.54f,5.92f,.97f,.97f,16);
        missile.turntable(steel,7.39f,7.74f,.95f,.91f,16);
        missile.turntable(copper,7.74f,9.43f,.91f,.49f,16);
        missile.turntable(hazard,9.43f,10.43f,.49f,.048f,16);
        for(int i=0;i<4;i++) missile.at(ry(i*pi*.5f+pi*.25f),[&]{
            missile.at(T({1.09f,1.41f,0})*rz(.47f),[&]{
                missile.plate(paint,{},{.31f,.94f,.074f},.052f);
            });
            missile.plate(navy,{.971f,4.18f,0},{.033f,.63f,.124f});
        });
    });
    return {bed.appendTo(world),rails.appendTo(world),missile.appendTo(world)};
}

Assembly surveyor(WorldData& world) {
    Kit truck(0),mast(0),dish(0);
    const auto [paint,trim,light]=truck.paint;
    workCab(truck,0,true);
    const auto pack=specialistArt::canvas;
    for(float s:sides) {
        truck.plate(paint,{s*2.34f,4.21f,1.57f},{.92f,.64f,2.32f},.18f);
        truck.plate(steel,{s*2.37f,4.84f,.18f},{.78f,.094f,.82f},.076f);
        for(int j=-2;j<=2;j++)
            truck.plate(black,{s*2.37f,4.96f,.18f+.3f*j},{.62f,.046f,.081f});
        truck.plate(pack,{s*2.37f,5.03f,2.51f},{.824f,.3f,1.16f},.18f);
        for(float k:sides)
            truck.plate(navy,{s*2.37f,5.08f,2.51f+k*.6f},{.86f,.29f,.098f});
        truck.pipe(silver,{s*.89f,4.04f,4.26f},{s*.89f,1.69f,4.26f},.094f);
    }
    for(int j=0;j<4;j++) truck.plate(steel,{0,1.89f+j*.61f,4.26f},{.94f,.089f,.11f});
    truck.stack(navy,{0,3.6f,1.42f},1.34f,1.38f,1.03f);
    truck.stack(trim,{0,4.81f,1.42f},.28f,1.12f,1.06f);
    // This section telescopes along local Y, while the antenna and its
    // quadrupod retain their real dimensions and rotate on the top bearing.
    mast.turntable(steel,0,1,.41f,.37f);
    for(float s:sides) {
        mast.pipe(black,{s*.59f,0,0},{s*.59f,1,0},.072f);
        mast.pipe(silver,{0,0,s*.49f},{0,1,s*.49f},.11f);
    }
    dish.turntable(black,-.91f,-.43f,.77f,.68f);
    dish.turntable(light,-.62f,-.47f,.81f,.81f);
    dish.turntable(paint,-.46f,.12f,.68f,1.06f);
    // Shallow, faceted parabolic reflector faces +Y in transit.
    for(int i=0;i<16;++i) dish.at(ry(2*pi*i/16),[&]{
        const Vec3 hub{0,.06f,.44f},ring{0,.29f,1.86f},edge{0,1.09f,3.26f};
        dish.pipe(steel,hub,ring,.103f,6);
        dish.pipe(steel,ring,edge,.1f,6);
        for(int j=1;j<=6;++j) {
            const float r=.52f*j, h=.05f+r*r*.093f;
            const auto bar=j==6?(i%4?paint:trim):silver;
            // Stop the inner corners short of the adjacent 22.5-degree sector.
            const float depth=j==6?.15f:.09f;
            dish.plate(bar,{0,h,r},{(r-depth)*.198f,j==6?.122f:.064f,depth});
        }
        if(!(i%4)) dish.pipe(copper,edge,{0,2.75f,0},.083f,6);
    });
    dish.turntable(steel,.09f,.29f,.71f,.58f);
    dish.turntable(navy,2.49f,2.88f,.28f,.42f);
    dish.turntable(hazard,2.88f,3.17f,.42f,.31f);
    dish.turntable(light,3.17f,3.44f,.24f,.21f);
    return {truck.appendTo(world),mast.appendTo(world),dish.appendTo(world)};
}

// Mobile bearing finder. The telescoping mast carries a broad crossarm
// with paired dipoles. Its outline stays distinct from the Surveyor dish.
Assembly listener(WorldData& world) {
    Kit bed(0),mast(0),head(0);
    const auto [paint,trim,light]=bed.paint;
    workCab(bed,0,true);
    for(float s:sides) {
        const float x=2.41f*s;
        bed.plate(steel,{x,4.16f,1.73f},{1.12f,.62f,2.24f},.16f);
        bed.plate(paint,{x,4.95f,1.73f},{1.17f,.23f,2.28f},.15f);
        bed.plate(trim,{x,5.18f,2.85f},{1.08f,.062f,.27f});
        bed.plate(black,{x,5.2f,.96f},{.79f,.065f,1.03f});
        for(int j=0;j<6;++j) bed.plate(steel,{x,5.27f,.14f+.335f*j},{.76f,.048f,.061f});
        for(int j=0;j<3;++j) {
            bed.plate(navy,{s*3.53f,4.21f,.31f+1.43f*j},{.066f,.46f,.58f},.04f);
            bed.plate(silver,{s*3.62f,4.36f,.31f+1.43f*j},{.027f,.051f,.24f});
        }
        bed.pipe(copper,{s*1.61f,3.97f,3.72f},{s*.54f,5.61f,1.92f},.17f);
        bed.plate(light,{x,4.15f,3.99f},{.51f,.13f,.069f});
    }
    bed.stack(black,{0,3.62f,1.78f},1.53f,1.33f,.98f);
    bed.stack(hazard,{0,5.12f,1.78f},.29f,1.08f,1.08f);
    bed.stack(steel,{0,5.4f,1.78f},.31f,.93f,.86f);
    // The jack extends in three tapered stages, with a guide and cable.
    for(int i=0;i<3;i++) {
        const float bottom=i/3.f,r=.54f-.127f*i;
        mast.turntable(i==1?steel:silver,bottom,bottom+.34f,r,r,8);
        mast.turntable(i==1?trim:navy,bottom+.299f,bottom+.334f,r+.065f,r+.065f,8);
    }
    mast.pipe(black,{-.68f,0,0},{-.36f,1,0},.072f);
    mast.pipe(copper,{.64f,0,0},{.34f,1,0},.069f);
    head.turntable(black,-.23f,.16f,.74f,.63f);
    head.turntable(light,.14f,.31f,.68f,.68f);
    head.plate(paint,{0,.64f,0},{3.58f,.33f,.37f},.16f);
    head.plate(trim,{0,.66f,0},{1.43f,.36f,.4f},.16f);
    for(int i=-3;i<=3;i++) {
        const float x=i*1.06f,h=2.42f-.32f*std::abs(i);
        head.pipe(steel,{x,.99f,-.87f},{x,.99f,.87f},.091f,6);
        for(float s:sides) {
            head.stack(navy,{x,.79f,s*.78f},.55f,.15f,.112f,8);
            head.stack(silver,{x,1.31f,s*.78f},h-.84f,.091f,.081f,6);
            head.stack(i?trim:amber,{x,h+.45f,s*.78f},.25f,.118f,.118f,6);
        }
    }
    return {bed.appendTo(world),mast.appendTo(world),head.appendTo(world)};
}

Assembly landingGear(WorldData& world) {
    Kit sleeve(0),jack(0),foot(0);
    sleeve.plate(steel,{.48f,0,0},{.53f,.215f,.265f},.12f);
    sleeve.plate(black,{.81f,0,0},{.086f,.26f,.3f});
    sleeve.stack(hazard,{.99f,-.41f,0},.79f,.325f,.325f,8);
    sleeve.stack(navy,{.99f,.39f,0},.17f,.29f,.22f,8);
    jack.turntable(silver,-1.f,0,.205f,.205f,8);
    foot.plate(black,{0,.17f,0},{.77f,.17f,.62f},.12f);
    foot.stack(steel,up*.29f,.27f,.47f,.36f);
    for(float s:sides) foot.plate(copper,{s*.53f,.35f,0},{.113f,.048f,.52f});
    return {sleeve.appendTo(world),jack.appendTo(world),foot.appendTo(world)};
}

void platforms(Frame& frame,const Unit& u,titan::Ground arena,const ArsenalParts& a,float clock,Vec4 tint) {
    const bool rocket=u.role==Role::AtlasLauncher;
    const auto& rig=rocket?a.atlas:u.role==Role::Listener?a.listener:a.surveyor;
    const auto body=groundFrame(u.pos,u.baseYaw,arena);
    const float open=smoothstep(.22f,1.f,u.deployment);
    emit(frame,rig.body,body,tint);
    // Extend the lateral beams before planting the feet, and pin each
    // hydraulic leg to the actual terrain. Reverse the sequence to move.
    const float slide=smoothstep(0.f,.25f,u.deployment);
    const float down=smoothstep(.15f,.47f,u.deployment);
    for(float side:sides) for(float end:sides) {
        const auto pivot=body*T({side*(rocket?3.13f:3.26f),rocket?2.75f:3.14f,end*(rocket?2.92f:1.55f)})*
                         ry(side>0?0.f:pi);
        const float span=1.08f+1.57f*slide;
        const Vec3 point=transformPoint(pivot,{span*.99f,0,0});
        const float height=lerp(.98f,std::max(.7f,point.y-groundHeight(arena,point)),down);
        const auto joint=T(point)*ry(-u.baseYaw);
        emit(frame,a.gear.body,pivot*Mat4::scale({span,1,1}),tint);
        emit(frame,a.gear.moving,joint*Mat4::scale({1,height,1}),tint);
        emit(frame,a.gear.barrel,joint*T(-up*height),tint);
    }
    if(rocket) {
        const auto rail=body*T(railPin)*rx(pi*.5f*open);
        emit(frame,rig.moving,rail,tint);
        if(u.rearmTicks<=0) emit(frame,rig.barrel,rail,tint);
        for(float side:sides) {
            const Vec3 p=transformPoint(body,{side*1.52f,3.06f,1.96f});
            const Vec3 q=transformPoint(rail,{side*1.07f,-.26f,-4.88f});
            const Vec3 z=q-p;
            const auto y=normalize(cross(z,transformVector(body,right)),up);
            emit(frame,a.ram,Mat4::fromBasis(cross(y,normalize(z)),y,z,p),tint);
        }
    } else if(u.role==Role::Listener) {
        const float rise=.56f+8.66f*open;
        const auto pole=body*T({0,5.71f,1.78f});
        const float swing=smoothstep(.57f,1.f,u.deployment);
        const auto swivel=pole*T(up*rise)*ry(.87f*std::sin(clock*1.64f)*swing);
        emit(frame,rig.moving,pole*Mat4::scale({1,rise,1}),tint);
        // Fold the crossarm back onto the stowage boxes only after the
        // mast has cleared the cab, and keep it level on the way up.
        emit(frame,rig.barrel,swivel*rx((1.f-open)*pi*.41f),tint);
    } else {
        const float rise=1.06f+4.41f*open;
        const auto pole=body*T({0,5.08f,1.42f});
        const auto swivel=pole*T(up*rise)*ry(clock*1.67f);
        emit(frame,rig.moving,pole*Mat4::scale({1,rise,1}),tint);
        emit(frame,rig.barrel,swivel*T(-up*.24f)*rx(-open*1.19f)*T(up*.24f),tint);
    }
}

Assembly deckBattery(WorldData& world,bool rotary) {
    Kit mount(0),cradle(0),tube(0);
    const auto [paint,trim,light]=mount.paint;
    mount.turntable(black,0,.21f,1.52f,1.38f,16);
    mount.turntable(steel,.21f,.31f,1.35f,1.28f,16);
    if(rotary) {
        // Armored ammunition drums flank a centrally stabilized pair of
        // counter-rotating six-barrel guns on the standard foredeck pintle.
        for(float s:sides) {
            mount.plate(navy,{s*1.29f,.82f,.02f},{.43f,.73f,1.1f},.25f);
            mount.plate(paint,{s*1.47f,.86f,-.18f},{.29f,.56f,1.06f},.18f);
            mount.pipe(steel,{s*1.59f,.61f,0},{s*1.92f,.61f,0},.45f,12);
            mount.pipe(copper,{s*1.91f,.61f,0},{s*1.96f,.61f,0},.27f,12);
            mount.plate(trim,{s*1.29f,1.55f,-.36f},{.34f,.057f,.23f});
            for(int i=0;i<4;i++) mount.plate(silver,{s*1.13f,.71f,.89f+.16f*i},{.31f,.23f,.071f});
        }
        mount.plate(black,{0,1.09f,.89f},{.89f,.4f,.55f},.18f);
        mount.plate(paint,{0,1.65f,.73f},{.74f,.25f,.55f},.19f);
        mount.plate(light,{0,1.62f,.16f},{.47f,.096f,.041f});
        cradle.plate(steel,{0,0,.07f},{1.31f,.46f,.58f},.17f);
        tube.pipe(navy,{},-back*1.36f,.425f,12);
        for(int i=0;i<6;i++) {
            const float a=2*pi*i/6;
            const Vec3 p{.276f*std::sin(a),.276f*std::cos(a),0};
            tube.pipe(silver,p-back*1.33f,p-back*gunLength,.108f,7);
            tube.pipe(black,p-back*gunLength,p-back*(gunLength+.014f),.071f,7);
        }
        for(float z:{1.23f,2.13f,2.95f}) tube.pipe(z<1.5f?hazard:navy,-back*z,-back*(z+.171f),.429f,12);
    } else {
        // A single exposed breech, slanted split shield and perforated
        // muzzle brake distinguish the light deck mount from the twin cannon.
        mount.plate(navy,{0,.52f,.62f},{1.18f,.31f,.76f},.17f);
        for(float side:sides) {
            mount.at(T({side*.99f,.9f,-.49f})*rx(.32f)*ry(-side*.28f),[&]{
                mount.plate(paint,{},{.61f,.99f,.186f},.14f);
                mount.plate(trim,{0,.62f,-.179f},{.58f,.114f,.041f});
            });
            mount.plate(steel,{side*.71f,.56f,0},{.18f,.53f,.55f});
            mount.plate(specialistArt::canvas,{side*1.19f,.99f,.72f},{.44f,.56f,.71f},.12f);
            mount.plate(black,{side*1.19f,1.56f,.72f},{.081f,.037f,.64f});
        }
        cradle.plate(black,{0,0,.51f},{.53f,.41f,.89f},.15f);
        cradle.plate(hazard,{0,.46f,.39f},{.42f,.081f,.24f});
        tube.pipe(navy,{},-back*1.48f,.36f,12);
        tube.pipe(silver,-back*1.41f,-back*2.7f,.256f,12);
        tube.pipe(copper,-back*2.41f,-back*2.64f,.34f,12);
        tube.plate(steel,-back*2.96f,{.4f,.32f,.32f},.08f);
        for(int i=0;i<3;i++) tube.plate(black,-back*(2.76f+.192f*i),{.41f,.155f,.044f});
        tube.pipe(black,-back*gunLength,-back*(gunLength+.032f),.24f,10);
    }
    return {mount.appendTo(world),cradle.appendTo(world),tube.appendTo(world)};
}

void shipGun(Frame& frame,const GunboatPose& pose,const Unit& u,const ArsenalParts& a,
             bool rotary,float time,Vec4 tint) {
    const auto& gun=rotary?a.rotary:a.flak;
    emit(frame,gun.body,pose.mount,tint);
    emit(frame,gun.moving,pose.barrels,tint);
    if(rotary) {
        const float spin=u.recoil>0?time*32.f:0.f;
        for(float s:sides) emit(frame,gun.barrel,pose.barrels*T(right*(s*gunSpacing))*rz(s*spin),tint);
    } else emit(frame,gun.barrel,pose.barrels,tint);
}

Assembly helicopter(WorldData& world,MeshRange& panniers) {
    Kit body(0),mainRotor(0),tailRotor(0),armor(0);
    const auto [paint,trim,light]=body.paint;
    // Tandem cockpit with a continuous glazed canopy, skid gear and a
    // raised tail. Mission pods sit on the same fittings as Warden stores.
    shell(body,navy,{{-.61f,-.21f,.81f,2.77f},{.43f,-.11f,1.3f,3.98f},{1.59f,-.46f,1.31f,4.14f}});
    shell(body,paint,{{.97f,-.41f,1.54f,4.18f},{1.97f,-.26f,1.41f,4.01f},{2.54f,.53f,1.13f,2.15f}});
    shell(body,dimGlass,{{1.55f,-2.62f,1.33f,2.36f},{2.23f,-2.42f,1.24f,2.08f},
                         {3.17f,-1.89f,.91f,1.26f}});
    body.plate(paint,{0,3.17f,-1.74f},{.87f,.1f,1.14f},.097f);
    body.plate(trim,{0,3.28f,-2.13f},{.51f,.043f,.19f});
    body.pipe(steel,{0,1.58f,-4.98f},{0,2.26f,-4.47f},.075f);
    body.pipe(steel,{0,2.26f,-4.47f},{0,3.17f,-3.12f},.077f);
    optics(body,{0,1.24f,-4.51f},.66f);
    body.color=paint;
    body.cylinder({0,1.38f,2.89f},{0,2.23f,9.21f},.89f,.27f,12);
    body.pipe(trim,{0,2.04f,7.86f},{0,2.1f,8.28f},.422f,10);
    body.at(T({0,2.93f,8.94f})*rx(.31f),[&]{
        body.plate(paint,{},{.153f,1.55f,.48f},.135f);
        body.plate(trim,{0,1.08f,0},{.17f,.19f,.44f});
    });
    body.pipe(steel,tailAxle-right*.97f,tailAxle,.215f);
    body.plate(paint,{0,2.21f,7.38f},{2.03f,.148f,.536f},.12f);
    body.plate(steel,{0,1.19f,-.19f},{3.11f,.17f,1.03f},.159f);
    body.turntable(navy,2.15f,3.42f,.89f,.57f,12);
    body.turntable(silver,3.42f,4.18f,.24f,.24f,10);
    for(float side:sides) {
        body.pipe(steel,{side*1.35f,1.59f,-2.59f},{side*.93f,3.19f,-1.89f},.111f);
        body.pipe(silver,{side*1.33f,1.56f,-4.05f},{side*.82f,3.18f,-2.86f},.064f);
        body.pipe(paint,{side*1.03f,2.44f,-.23f},{side*1.03f,2.44f,2.45f},.67f,12);
        body.pipe(black,{side*1.03f,2.44f,2.39f},{side*1.03f,2.44f,3.17f},.53f,12);
        body.pipe(copper,{side*1.03f,2.44f,2.67f},{side*1.03f,2.44f,2.94f},.584f,12);
        body.plate(paint,{side*2.85f,1.24f,-.19f},{.52f,.29f,1.02f},.16f);
        body.plate(light,{side*3.36f,1.36f,-.13f},{.045f,.084f,.51f});
        for(float end:sides)
            body.pipe(steel,{side*.86f,.31f,end*1.92f},{side*1.46f,-1.34f,end*1.92f},.115f);
        body.cable(black,{{side*1.46f,-1.04f,-3.62f},{side*1.46f,-1.34f,-2.85f},
                           {side*1.46f,-1.34f,2.86f}},.127f);
        armor.pipe(navy,{side*2.62f,1.83f,-1.57f},{side*2.62f,1.83f,1.68f},.47f,12);
        armor.pipe(trim,{side*2.62f,1.83f,-1.4f},{side*2.62f,1.83f,-.96f},.48f,12);
        armor.plate(paint,{side*1.51f,1.1f,1.67f},{.44f,.83f,1.49f},.16f);
        for(int i=0;i<5;++i) armor.plate(steel,{side*1.94f,1.23f,.58f+.48f*i},{.052f,.46f,.092f});
    }
    mainRotor.turntable(steel,-.22f,.17f,.46f,.49f);
    mainRotor.turntable(hazard,.17f,.28f,.47f,.29f);
    for(int i=0;i<4;i++) mainRotor.at(ry(i*pi*.5f)*rz(.16f),[&]{
        mainRotor.pipe(silver,{0,0,.24f},{0,0,1.58f},.134f);
        mainRotor.plate(navy,{0,0,4.38f},{.31f,.076f,3.19f},.074f);
        mainRotor.plate(trim,{0,.079f,4.45f},{.082f,.025f,3.14f});
        mainRotor.plate(hazard,{0,0,7.52f},{.312f,.121f,.24f});
    });
    for(int i=0;i<3;i++) tailRotor.at(rx(i*2*pi/3),[&]{
        tailRotor.plate(steel,{0,.83f,0},{.081f,.85f,.144f},.075f);
        tailRotor.plate(hazard,{0,1.59f,0},{.09f,.116f,.16f});
    });
    tailRotor.pipe(trim,-right*.18f,right*.19f,.26f);
    panniers=armor.appendTo(world);
    return {body.appendTo(world),mainRotor.appendTo(world),tailRotor.appendTo(world)};
}

void outfit(WorldData& world,ArsenalParts& a) {
    a.atlas=atlas(world);
    a.surveyor=surveyor(world);
    a.listener=listener(world);
    a.gear=landingGear(world);
    a.rotary=deckBattery(world,true);
    a.flak=deckBattery(world,false);
    a.heli=helicopter(world,a.panniers);
    a.grenade=grenade(world);
    Kit ram(0);
    ram.pipe(black,{},back*.49f,.199f);
    ram.pipe(copper,back*.42f,back*.53f,.217f);
    ram.pipe(silver,back*.52f,back,.119f);
    a.ram=ram.appendTo(world);
}
} // namespace arsenalArt
