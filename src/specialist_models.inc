// Faction blueprints retain Titan's articulated upper hull and twin arms.
// Each undercarriage ends at the original 1.13 m slew ring on the pelvis.
// The optics, mortar and service boom use the common roof trunnion.
namespace specialistArt {
using Walker=SpecialistParts::Walker;
const auto rubber=metal({.027f,.032f,.037f});
const auto ochre=metal({.68f,.34f,.074f});
const auto enamel=metal({.78f,.76f,.63f});
const auto canvas=metal({.32f,.38f,.26f});
const auto lens=tinted(Material::Neon,{.16f,.92f,.76f});

void hinge(Kit& b,Vec3 p,float half,float r) {
    b.pipe(black,p-right*half,p+right*half,r,10);
    for(float side:sides) {
        const auto cap=p+right*(half*side);
        b.pipe(steel,cap,cap+right*(side*.09f),r*.82f);
        b.pipe(b.paint.stripe,cap+right*(side*.09f),cap+right*(side*.16f),r*.45f,6);
    }
}

Walker makeWalker(WorldData& world,bool siege) {
    Kit beam(0),upper(0),lower(0),sole(0);
    const auto [paint,trim,light]=beam.paint;
    const auto accent=siege?copper:trim;
    beam.turntable(black,.37f,.94f,1.79f,2.1f);
    beam.turntable(steel,.94f,1.25f,2.1f,1.92f);
    if(siege) {
        // Four independent rockers sit outside a long cast-iron torque box.
        shell(beam,navy,{{-1.10f,0,1.64f,2.52f},{-.46f,0,2.08f,3.54f},{.5f,0,2.03f,3.1f}});
        for(float end:sides) {
            beam.plate(paint,{0,.2f,end*2.83f},{1.68f,.64f,.68f},.23f);
            beam.plate(trim,{0,.77f,end*2.87f},{1.24f,.09f,.19f});
            for(int i=-2;i<=2;++i)
                beam.plate(steel,{i*.53f,-.48f,end*3.23f},{.19f,.36f,.25f},.07f);
            for(float side:sides) {
                const Vec3 pin{side*2.13f,0,end*2.17f};
                hinge(beam,pin,1.01f,.77f);
                beam.plate(paint,pin+up*.48f,{.88f,.39f,.94f},.19f);
                beam.plate(ochre,pin+up*.86f,{.22f,.055f,.73f});
                beam.cable(copper,{pin,pin+back*(-end*1.04f),{side*2.22f,0,0}},.14f);
            }
        }
    } else {
        shell(beam,paint,{{-.84f,.12f,.96f,1.08f},{.04f,0,1.75f,1.9f},{.71f,0,1.42f,1.57f}});
        for(float s:sides) {
            hinge(beam,right*(s*1.74f),.65f,.52f);
            beam.plate(trim,{1.71f*s,.38f,-.21f},{.65f,.18f,.81f},.13f);
            beam.plate(light,{s*.81f,.23f,-1.62f},{.35f,.078f,.09f});
        }
    }

    // Links run down local -Y. Paired hydraulic struts flank the load-bearing
    // bone so the open center is still readable as the leg swings past.
    const float w=siege?.75f:.44f;
    upper.plate(steel,{0,-1.46f,0},{w*.68f,1.45f,w*.7f},.19f);
    upper.plate(paint,{0,-1.04f,-.2f},{w,.90f,w*.87f},.25f);
    upper.plate(accent,{0,-1.42f,-.24f},{w+.035f,.12f,w*.89f},.09f);
    hinge(upper,-up*mech::Femur,w+.08f,w*.99f);
    for(float s:sides) {
        const Vec3 a{s*w*.77f,-.27f,w*.58f}, end{s*w*.77f,-mech::Femur,0};
        upper.pipe(steel,a,lerp(a,end,.49f),w*.39f);
        upper.pipe(silver,lerp(a,end,.49f),end,w*.215f);
        upper.pipe(copper,lerp(a,end,.46f),lerp(a,end,.54f),w*.43f);
        if(siege) {
            upper.plate(navy,{s*.71f,-.76f,-.27f},{.17f,.58f,.58f},.11f);
            upper.plate(ochre,{s*.88f,-.72f,-.29f},{.05f,.24f,.24f});
        }
    }
    const float k=mech::Tibia;
    lower.pipe(black,{},-up*k,w*.72f);
    lower.pipe(steel,{0,-.63f,.04f},{0,-1.84f,0},w*.86f);
    lower.pipe(silver,{0,-1.82f,0},{0,-k+.04f,0},w*.54f);
    for(float s:sides) {
        const Vec3 a{s*w*.74f,-.25f,0}, end{s*w*.62f,-k,-.23f};
        lower.pipe(navy,lerp(a,end,.03f),end,w*.25f,6);
        lower.pipe(copper,a,lerp(a,end,.62f),w*.32f,6);
    }
    lower.plate(paint,{0,-1.33f,-w*.77f},{w*1.08f,1.02f,.29f},.16f);
    for(int j=0;j<3;++j) lower.plate(j?black:light,{0,-.77f-j*.28f,-w*.77f-.29f},{w*.71f,.059f,.043f});
    if(siege) {
        lower.plate(steel,{0,-.48f,.64f},{.82f,.47f,.44f},.18f);
        lower.plate(paint,{0,-.54f,.99f},{.75f,.49f,.31f},.14f);
    }
    hinge(sole,up*mech::Ankle,w+.13f,w*.82f);
    const float width=siege?1.32f:.81f;
    sole.plate(rubber,{0,.21f,0},{width,.21f,1.16f},.11f);
    sole.plate(navy,{0,.52f,0},{width,.31f,1.15f},.19f);
    for(float side:sides) {
        const float x=side*width*.58f;
        sole.plate(paint,{x,.43f,-1.07f},{width*.36f,.38f,siege?.66f:.78f},.17f);
        sole.plate(steel,{x,.22f,-1.57f},{width*.38f,.18f,.31f},.10f);
        sole.plate(accent,{x,.79f,-1.24f},{width*.25f,.052f,.13f});
        sole.plate(steel,{x,.35f,1.04f},{width*.3f,.31f,.42f},.14f);
    }
    if(siege) {
        sole.plate(steel,{0,.89f,1.16f},{.72f,.41f,.43f},.13f);
        sole.plate(hazard,{0,1.26f,1.17f},{.53f,.09f,.31f});
    }
    return {beam.appendTo(world),upper.appendTo(world),lower.appendTo(world),sole.appendTo(world)};
}

MeshRange groundSpike(WorldData& world) {
    Kit b(0);
    b.stack(steel,{},1.13f,.29f,.33f,8);
    b.stack(hazard,up*.86f,.33f,.44f,.42f,8);
    b.plate(black,{0,.08f,0},{.91f,.16f,.54f},.11f);
    for(int i=-1;i<=1;i++) b.plate(ochre,{i*.53f,.21f,.31f},{.14f,.22f,.36f},.08f);
    return b.appendTo(world);
}

// The Kestrel follows the stock ankle contacts. Rampart offsets two pairs
// longitudinally, swaps their swing phases and plants a wider stance when
// bracing. Solve each knee in the outward direction with rigid link lengths.
void walk(Frame& frame,const Unit& u,titan::Ground arena,const RigPose& pose,const Walker& parts,
          MeshRange anchor,Vec4 tint) {
    const bool siege=u.design.drive==5;
    const float lock=siege?smoothstep(0.f,1.f,u.deployment):0.f;
    const auto& beam=pose.parts[mech::Pelvis];
    emit(frame,parts.spine,beam,tint);
    for(int i=0;i<(siege?4:2);++i) {
        const float side=i%2?1.f:-1.f;
        const float end=i<2?-1.f:1.f;
        const auto& input=pose.parts[mech::ShoeL+(i%2)];
        const Vec3 joint=siege?Vec3{2.13f*side,0,2.17f*end}:right*(mech::HipOffset*side);
        const Vec3 hip=transformPoint(beam,joint);
        Mat4 sole=input;
        Vec3 pole=transformVector(beam,{side*.31f,0,1});
        if(siege) {
            // Derive the gait from solved feet without repeating the torso or
            // arm solve. Only the supporting pair carries the pitch impulse.
            const auto& step=pose.parts[mech::ShoeL+((i%2)^(i/2))];
            const Vec3 contact=transformPoint(step,{});
            const float lift=std::max(0.f,contact.y-groundHeight(arena,contact));
            const Vec3 axis=normalize(Vec3{beam.col[2].x,0,beam.col[2].z},back);
            const Vec3 across=cross(up,axis);
            const Vec3 delta=contact-u.pos;
            const float advance=std::clamp(dot(axis,delta),-1.36f,1.36f);
            Vec3 p=u.pos+axis*(end*(2.94f+.66f*lock)+advance*(1-lock))+across*(side*(3.28f+.94f*lock));
            p.y=groundHeight(arena,p)+lift*(1-lock);
            const Vec3 y=groundNormal(arena,p), x=normalize(cross(y,axis),right);
            sole=Mat4::fromBasis(x,y,cross(x,y),p)*ry(side*.12f);
            pole=across*side+axis*(.64f*end);
            emit(frame,anchor,sole*T({0,.91f-.88f*lock,1.46f+.47f*lock}),tint);
        }
        const Vec3 ankle=transformPoint(sole,up*mech::Ankle);
        const Vec3 axis=normalize(ankle-hip,-up);
        const Vec3 fold=normalize(rejectFrom(pole,axis),back);
        const float d=std::clamp(length(ankle-hip),.3f,mech::Tibia+mech::Femur-.001f);
        const float along=.5f*(d+(sq(mech::Femur)-sq(mech::Tibia))/d);
        const Vec3 knee=hip+axis*along+fold*std::sqrt(std::max(0.f,sq(mech::Femur)-sq(along)));
        const Vec3 pin=normalize(cross(fold,axis),right);
        emit(frame,parts.thigh,mech::linkFrame(hip,knee,pin),tint);
        emit(frame,parts.shin,mech::linkFrame(knee,ankle,pin),tint);
        emit(frame,parts.foot,sole,tint);
    }
}

MeshRange utilityChassis(WorldData& world) {
    Kit b(0);
    const auto [paint,trim,light]=b.paint;
    shell(b,navy,{{.81f,.25f,1.96f,4.31f},{1.37f,0,2.51f,5.08f},{2.84f,0,2.51f,4.93f},
                  {3.43f,.03f,2.19f,4.46f}});
    b.turntable(steel,3.19f,3.47f,2.f,1.85f);
    b.pipe(steel,{-3.12f,1.25f,-3.39f},{3.12f,1.25f,-3.39f},.41f);
    b.plate(steel,{0,1.42f,-5.01f},{2.61f,.39f,.35f},.16f);
    b.plate(paint,{0,2.79f,-4.32f},{2.2f,.58f,.78f},.23f);
    // Louvered access cover between the two steering mudguards.
    b.plate(steel,{0,3.44f,-3.39f},{1.61f,.072f,.97f},.048f);
    b.plate(black,{0,3.52f,-3.39f},{1.26f,.052f,.76f});
    for(int i=-2;i<=2;++i) b.at(T({0,3.61f,-3.39f+i*.29f})*rx(-.32f),[&]{
        b.plate(i==2?trim:paint,{},{1.21f,.048f,.088f});
    });
    for(int i=-3;i<=3;++i) b.plate(black,{i*.31f,2.64f,-5.095f},{.083f,.32f,.048f});
    for(float side:sides) {
        const float x=3.12f*side;
        b.plate(paint,{x,2.99f,-3.43f},{.99f,.37f,1.63f},.21f);
        optics(b,{x,2.9f,-5.06f},.61f);
        b.plate(ochre,{x,3.37f,-3.82f},{.56f,.051f,.31f});
        b.pipe(hazard,{side*1.93f,1.3f,-5.32f},{side*1.93f,.89f,-5.57f},.131f);
        // Tapered rear bogie, exposed guide wheels and a segmented mud skirt.
        b.plate(rubber,{x,1.23f,1.94f},{.92f,1.225f,3.37f},.76f);
        for(int i=0;i<5;++i) {
            const Vec3 hub{x+side*.88f,i==0 || i==4?1.26f:1.04f,-.41f+i*1.17f};
            b.pipe(steel,hub,hub+right*(.14f*side),.57f,10);
            b.pipe(i%2?paint:ochre,hub+right*(.14f*side),hub+right*(.24f*side),.32f);
        }
        for(int i=0;i<4;i++) {
            const Vec3 p{x,2.61f,-.52f+i*1.59f};
            b.plate(i==1?trim:paint,p,{1.14f,.39f,.76f},.16f);
            b.plate(silver,p+right*(1.13f*side),{.049f,.073f,.37f});
            b.plate(black,p+up*.37f,{.59f,.054f,.52f});
        }
        for(int j=0;j<4;j++) b.plate(steel,{x,.72f+j*.36f,5.29f},{.88f,.076f,.10f});
        b.plate(canvas,{x,3.36f,3.26f},{.81f,.46f,1.33f},.24f);
        for(float end:sides) b.plate(rubber,{x,3.37f,3.26f+.63f*end},{.85f,.5f,.113f},.075f);
        b.plate(light,{x,2.52f,5.06f},{.66f,.114f,.081f});
        deckWeld(b,{1.46f*side,3.44f,-4.18f},{1.46f*side,3.44f,-2.61f});
    }
    return b.appendTo(world);
}

Assembly scanner(WorldData& world) {
    Kit base(0),head(0),camera(0);
    const auto [paint,trim,light]=head.paint;
    // A low offset designator on a single-sided yoke. The long objective
    // and the square radiator form one optical bench, with no paired lenses.
    base.turntable(navy,-1.27f,-.41f,1.56f,1.23f);
    base.turntable(trim,-.41f,-.27f,1.24f,1.22f);
    base.turntable(black,-.27f,.12f,1.15f,1.09f);
    head.turntable(paint,.1f,.42f,1.18f,1.36f);
    head.plate(navy,{-.94f,.7f,.28f},{.93f,.34f,.87f},.16f);
    head.plate(paint,{-1.58f,1.07f,.05f},{.39f,.94f,.77f},.21f);
    hinge(head,{-1.57f,1.41f,0},.52f,.56f);
    head.cable(black,{{-.37f,.26f,.96f},{-1.6f,.63f,1.41f},{-1.83f,1.48f,.64f}},.1f);
    head.stack(steel,{-1.71f,1.88f,.38f},.4f,.23f,.16f);
    head.pipe(black,{-1.71f,2.25f,.38f},{-1.71f,3.54f,.72f},.079f);
    head.pipe(light,{-1.71f,3.54f,.72f},{-1.71f,3.81f,.79f},.081f);

    camera.plate(steel,{.18f,0,.28f},{1.37f,.61f,1.18f},.25f);
    camera.plate(paint,{.26f,.33f,.54f},{1.53f,.48f,1.11f},.21f);
    camera.plate(trim,{.28f,.8f,.92f},{1.37f,.055f,.19f});
    for(int i=0;i<5;++i)
        camera.plate(navy,{.4f,.84f,i*.18f-.3f},{.87f,.035f,.055f});
    // A ribbed laser housing with a recessed rectangular slit. The high
    // asymmetric glare shield keeps the emitter visible from game height.
    camera.plate(navy,{.68f,.05f,-1.27f},{1.04f,.61f,1.08f},.22f);
    camera.plate(black,{.68f,.11f,-2.36f},{.94f,.38f,.072f},.059f);
    camera.plate(lens,{.68f,.12f,-2.44f},{.76f,.14f,.041f});
    camera.plate(ivory,{.22f,.14f,-2.49f},{.21f,.07f,.017f});
    camera.plate(trim,{.68f,.59f,-1.61f},{1.11f,.141f,1.07f},.13f);
    camera.plate(paint,{.67f,.72f,-1.55f},{.89f,.073f,.84f},.069f);
    for(int i=0;i<5;i++)
        camera.plate(i==0?copper:steel,{1.71f,.04f,-.63f-.31f*i},{.095f,.41f,.08f});
    camera.plate(black,{-.84f,.07f,-.93f},{.43f,.51f,.54f},.13f);
    for(int i=-1;i<=1;i++)
        camera.plate(copper,{-.85f,.08f+.25f*i,-1.47f},{.34f,.052f,.047f});
    return {base.appendTo(world),head.appendTo(world),camera.appendTo(world)};
}

Assembly siegeMortar(WorldData& world) {
    Kit bed(0),cradle(0),tube(0);
    const auto [paint,trim,light]=bed.paint;
    bed.turntable(black,-1.41f,-.88f,1.89f,1.65f);
    for(float s:sides) {
        hinge(bed,right*(1.69f*s),.42f,.74f);
        bed.plate(steel,{s*1.73f,-.62f,0},{.39f,.69f,1.14f},.24f);
        // Armoured side magazines, with exposed brass shell rims at the back.
        bed.plate(navy,{s*2.35f,-.13f,.09f},{.69f,.99f,1.83f},.25f);
        bed.plate(paint,{s*2.35f,.48f,.05f},{.76f,.59f,1.82f},.21f);
        bed.plate(trim,{s*2.35f,1.07f,-.78f},{.66f,.049f,.25f});
        for(int j=0;j<3;j++) {
            const auto c=Vec3{s*2.34f,.45f-j*.57f,1.81f};
            bed.pipe(copper,c,c+back*.21f,.259f);
            bed.pipe(steel,c+back*.21f,c+back*.26f,.11f);
            bed.plate(black,{s*2.34f,1.06f,.04f+j*.43f},{.45f,.069f,.086f});
        }
        bed.plate(light,{s*2.35f,.37f,-1.76f},{.43f,.081f,.059f});
        const float x=1.09f*s;
        cradle.pipe(black,{x,0,.61f},{x,0,-2.36f},.24f);
        cradle.pipe(silver,{x,0,-2.36f},{x,0,-3.29f},.152f);
        cradle.pipe(copper,{x,0,-2.18f},{x,0,-2.42f},.29f);
    }
    cradle.plate(steel,{0,0,.03f},{1.13f,.94f,1.23f},.29f);
    cradle.plate(paint,{0,.71f,-.62f},{1.11f,.41f,1.23f},.16f);
    // End the core inside the sleeve, behind the recessed bore.
    tube.pipe(navy,{0,0,-.83f},-back*6.10f,.69f,14);
    for(int j=0;j<4;j++) {
        const auto p=back*(-1.74f-j*.6f);
        tube.pipe(j==2?copper:steel,p,p-back*.31f,.92f,12);
    }
    tube.pipe(paint,-back*3.86f,-back*5.73f,.83f,12);
    tube.pipe(trim,-back*5.34f,-back*5.67f,.85f,12);
    // Revolve a continuous lip and inner wall. Two capped cylinders ending
    // at ShellTip used to put overlapping discs across the muzzle.
    tube.at(rx(-pi*.5f),[&]{
        constexpr float mouth=-mech::ShellTip.z;
        constexpr Vec2 sleeve[]={{.67f,6.01f},{.94f,6.01f},{1.01f,6.08f},
                                 {1.01f,mouth-.08f},{.93f,mouth},{.79f,mouth},{.73f,mouth-.06f}};
        constexpr Vec2 bore[]={{.73f,mouth-.06f},{.73f,6.20f},{0,6.20f}};
        tube.color=steel;
        tube.lathe(sleeve,16);
        tube.color=black;
        tube.lathe(bore,16);
    });
    for(float s:sides) for(int j=0;j<3;j++)
        tube.plate(black,{s*.962f,0,-6.29f-j*.37f},{.063f,.18f,.094f});
    return {bed.appendTo(world),cradle.appendTo(world),tube.appendTo(world)};
}

constexpr Vec3 pin{0,.97f,.92f}, pulley{0,0,-6.8f};
constexpr float span=4.1f;
void serviceCrane(WorldData& world,SpecialistParts& parts) {
    Kit pedestal(0),jib(0),tip(0),hook(0),line(0),shelter(0),stand(0);
    const auto [paint,trim,light]=jib.paint;
    pedestal.turntable(navy,-1.34f,-.5f,1.63f,1.35f);
    pedestal.plate(steel,{0,-.33f,.34f},{1.63f,.41f,1.53f},.23f);
    hinge(pedestal,pin,1.06f,.54f);
    pedestal.plate(canvas,{0,.17f,1.84f},{1.55f,.49f,.65f},.21f);
    for(float side:sides) {
        pedestal.plate(paint,{side*1.04f,.47f,.92f},{.34f,.78f,.73f},.14f);
        pedestal.plate(paint,{side*2.15f,-.53f,.12f},{.81f,.55f,1.51f},.21f);
        pedestal.plate(hazard,{side*2.18f,.06f,-.87f},{.61f,.07f,.25f});
        pedestal.stack(black,{side*2.21f,0,.81f},.21f,.31f,.31f);
        pedestal.stack(light,{side*2.21f,.21f,.81f},.26f,.26f,.21f);
        pedestal.pipe(rubber,{side*1.16f,.12f,1.74f},{side*1.16f,.79f,2.1f},.12f);
        // Trussed boom, twin drums and a telescoping fly section.
        const float x=side*.51f;
        jib.pipe(steel,{x,-.33f,.15f},{x,-.33f,-4.99f},.169f);
        jib.pipe(ochre,{x,.32f,.15f},{x,.32f,-4.99f},.186f);
        for(int i=0;i<6;i++) {
            const float top=i%2?.32f:-.32f;
            jib.pipe(hazard,{x,top,-i*.81f},{x,-top,-(i+1)*.81f},.112f,6);
        }
        jib.pipe(rubber,{x,.21f,.7f},{x,.37f,-4.87f},.067f);
    }
    jib.plate(hazard,{0,0,-.41f},{.67f,.54f,.42f},.11f);
    jib.plate(steel,{0,0,-4.69f},{.71f,.49f,.46f},.13f);
    jib.pipe(black,-right*.73f+back*.67f,right*.73f+back*.67f,.52f,10);
    for(int i=-2;i<=2;++i) {
        const auto p=Vec3{i*.21f,0,.67f};
        jib.pipe(copper,p-right*.08f,p+right*.08f,.54f,10);
    }
    tip.plate(silver,{0,0,-4.43f},{.36f,.279f,2.32f},.079f);
    tip.plate(hazard,pulley,{.46f,.43f,.58f},.14f);
    hinge(tip,pulley,.52f,.34f);
    line.pipe(rubber,{},-up,.066f);
    hook.plate(hazard,{},{.34f,.42f,.31f},.12f);
    hook.plate(black,{0,.04f,0},{.36f,.11f,.32f});
    hook.cable(silver,{{0,-.28f,0},{0,-.58f,0},{.28f,-.71f,0},{.31f,-1.09f,0},
                       {0,-1.27f,0},{-.31f,-1.05f,0},{-.35f,-.89f,0}},.112f);
    // A pleated canopy slides out from each shoulder. Stretch only its
    // horizontal span and the hydraulic post, keeping the toe on the terrain.
    shelter.plate(canvas,{span*.5f,0,0},{span*.5f-.02f,.081f,1.49f});
    for(int i=0;i<6;i++) {
        const float x=(i+.5f)*span/6;
        shelter.plate(i==4?trim:canvas,{x,.082f,0},{span/12,.086f,1.47f},.058f);
    }
    for(float end:sides)
        shelter.pipe(silver,{.03f,-.116f,end*1.49f},{span,-.116f,end*1.49f},.096f);
    shelter.plate(navy,{span,-.11f,0},{.14f,.22f,1.62f});
    const auto green=tinted(Material::Neon,{.17f,.94f,.42f});
    shelter.plate(green,{span*.5f,.189f,0},{.21f,.031f,1.09f});
    shelter.plate(green,{span*.5f,.19f,0},{1.13f,.032f,.21f});
    stand.pipe(steel,{},-up*.66f,.195f);
    stand.pipe(ochre,-up*.53f,-up*.64f,.226f);
    stand.pipe(silver,-up*.63f,-up,.129f);
    stand.plate(rubber,-up,{.51f,.023f,.52f});
    stand.plate(light,-up*.13f,{.25f,.024f,.25f});
    parts.hoist={pedestal.appendTo(world),jib.appendTo(world),tip.appendTo(world)};
    parts.hook=hook.appendTo(world);
    parts.line=line.appendTo(world);
    parts.canopy=shelter.appendTo(world);
    parts.stand=stand.appendTo(world);
}

void outfit(WorldData& world,SpecialistParts& parts) {
    parts.kestrel=makeWalker(world,false);
    parts.rampart=makeWalker(world,true);
    parts.anchor=groundSpike(world);
    parts.halfTrack=utilityChassis(world);
    parts.optic=scanner(world);
    parts.mortar=siegeMortar(world);
    serviceCrane(world,parts);
}

void roof(Frame& frame,const Unit& u,titan::Ground arena,const RigPose& pose,const SpecialistParts& parts,
          float clock,Vec4 tint) {
    const auto socket=pose.parts[mech::Chest]*T(mech::RackPivot);
    if(u.design.roof==3) {
        const auto& optic=parts.optic;
        const float scan=u.target>=0?0.f:.87f*std::sin(clock*1.36f);
        const auto yoke=socket*ry(scan);
        emit(frame,optic.body,socket,tint);
        emit(frame,optic.moving,yoke,tint);
        emit(frame,optic.barrel,yoke*T(up*1.41f)*rx(u.target>=0?u.pitch:.11f*std::cos(clock*2.72f)),tint);
    } else if(u.design.roof==4) {
        emit(frame,parts.mortar.body,socket,tint);
        emit(frame,parts.mortar.moving,pose.parts[mech::Breech],tint);
        emit(frame,parts.mortar.barrel,pose.parts[mech::Tube],tint);
    } else if(u.design.roof==5) {
        const float open=smoothstep(.04f,.73f,u.deployment);
        const auto boom=socket*T(pin)*rx(.11f+.55f*open);
        const auto extension=boom*T(back*(1.84f*(1.f-open)));
        emit(frame,parts.hoist.body,socket,tint);
        emit(frame,parts.hoist.moving,boom,tint);
        emit(frame,parts.hoist.barrel,extension,tint);
        const auto top=transformPoint(extension,pulley);
        const auto pivot=T(top)*ry(-u.yaw)*rx(.036f*std::sin(clock*2.7f));
        const float cable=.52f+open*(3.46f+.47f*std::sin(clock*1.8f));
        emit(frame,parts.line,pivot*Mat4::scale({1,cable,1}),tint);
        emit(frame,parts.hook,pivot*T(-up*cable),tint);
        const float down=smoothstep(.63f,1.f,u.deployment);
        for(float side:sides) {
            const auto fold=socket*ry(side<0?pi:0.f)*T({2.78f,-.18f,0});
            const float slide=.094f+.906f*open;
            emit(frame,parts.canopy,fold*Mat4::scale({slide,1,1}),tint);
            if(down>0) {
                const auto p=transformPoint(fold,{span*slide,0,0});
                const float length=std::max(.45f,p.y-groundHeight(arena,p));
                const auto post=T(p)*ry(-u.yaw)*Mat4::scale({1,lerp(.38f,length,down),1});
                emit(frame,parts.stand,post,tint);
            }
        }
    }
}
} // namespace specialistArt
