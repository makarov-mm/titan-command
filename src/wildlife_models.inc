// Anatomy uses the same shared mesh atlas as military units. Local -Z is
// forward. Pivots sit at the neck, shoulder, hip and base of the tail.
namespace {
Color coat(Vec3 rgb) { return tinted(Material::Concrete,rgb); }
void muscle(Kit& b,Color color,Vec3 center,Vec3 radius,float pitch=0,float roll=0) {
    static constexpr Vec2 profile[]={{0,-1},{.59f,-.81f},{.95f,-.31f},{.95f,.31f},{.59f,.81f},{0,1}};
    b.color=color;
    b.at(T(center)*rx(pitch)*rz(roll)*Mat4::scale(radius),[&]{b.lathe(profile,9,.95f);});
}
void taper(Kit& b,Color color,Vec3 a,Vec3 z,float start,float end) {
    b.color=color;
    b.cylinder(a,z,start,end,7);
}
float shoulderHeight(AnimalKind k) {
    using enum AnimalKind;
    return k==Deer || k==Gazelle?2.16f:k==Boar?1.26f:1.55f;
}
void cetacean(Kit& b,Kit& tail) {
    const auto ink=coat({.017f,.027f,.035f}),snow=coat({.92f,.97f,1.f});
    muscle(b,ink,{0,.05f,-.65f},{1.67f,1.31f,4.4f});
    muscle(b,ink,{0,.07f,-3.38f},{1.2f,1.04f,1.84f});
    muscle(b,snow,{0,-.55f,-2.36f},{1.15f,.67f,2.88f},.12f);
    muscle(b,coat({.33f,.39f,.41f}),{0,1.09f,.62f},{1.03f,.20f,.75f});
    for(float side:sides) {
        muscle(b,snow,{side*1.03f,.59f,-3.37f},{.35f,.2f,.74f},.23f,-side*.38f);
        muscle(b,snow,{side*1.22f,.13f,1.64f},{.3f,.33f,1.19f},.19f);
        b.at(T({side*1.61f,.07f,-1.13f})*ry(side*.56f),[&]{
            muscle(b,ink,{side*.71f,0,0},{1.26f,.19f,.6f},0,-side*.09f);
        });
        tail.at(ry(side*.33f),[&]{
            muscle(tail,ink,{side*.86f,0,2.85f},{1.41f,.19f,.64f},0,-side*.12f);
        });
    }
    b.at(T({0,.94f,-.58f})*Mat4::scale({.25f,1,1}),[&]{
        taper(b,ink,{0,0,0},{0,1.54f,.28f},1.f,.48f);
        taper(b,ink,{0,1.54f,.28f},{0,2.81f,.81f},.51f,.041f);
    });
    taper(tail,ink,{0,0,-.64f},{0,.09f,2.98f},.91f,.35f);
}
}

void Models::buildWildlife(WorldData& world) {
    using enum AnimalKind;
    for(int i=0;i<int(AnimalKind::Count);++i) {
        const auto kind=AnimalKind(i);
        auto& m=fauna[i];
        Kit body(2),head(2),tail(2);
        if(kind==Orca) {
            cetacean(body,tail);
            m.body=body.appendTo(world);
            m.tail=tail.appendTo(world);
            continue;
        }
        const bool stag=kind==Deer,antelope=kind==Gazelle,hooved=stag||antelope;
        const bool bear=kind==Bear || kind==PolarBear;
        const Vec3 tint=kind==PolarBear?Vec3{.93f,.87f,.73f}:kind==Bear?Vec3{.238f,.102f,.035f}:
                        kind==Boar?Vec3{.25f,.19f,.135f}:stag?Vec3{.58f,.237f,.071f}:
                        antelope?Vec3{.79f,.46f,.185f}:Vec3{.075f,.058f,.058f};
        const auto fur=coat(tint),ridge=coat(tint*.55f),deep=coat({.022f,.016f,.011f});
        const auto light=coat({.92f,.82f,.62f}),muzzle=coat(bear?Vec3{.64f,.47f,.31f}:tint*.81f);
        const float h=shoulderHeight(kind),w=hooved?.585f:bear?.92f:.78f;
        const float height=hooved?.74f:bear?1.08f:.94f;
        muscle(body,fur,{0,h,.08f},{w,height,1.83f});
        muscle(body,fur,{0,h+.08f,1.02f},{w,height*.94f,.99f});
        muscle(body,fur,{0,h+.16f,-.99f},{w*1.06f,height*1.03f,.99f});
        if(hooved) {
            muscle(body,light,{0,h-.23f,.16f},{w*.95f,.56f,1.44f});
            muscle(body,light,{0,h+.11f,1.73f},{.4f,.46f,.35f});
            muscle(head,fur,{0,.69f,-.52f},{.39f,1.11f,.44f},-.58f);
            muscle(head,light,{0,.67f,-.82f},{.29f,.92f,.27f},-.62f);
        } else if(kind==Tapir) {
            muscle(body,light,{0,h+.04f,.59f},{w*1.07f,height*1.05f,.98f});
        } else {
            muscle(body,kind==PolarBear?fur:ridge,{0,h+height*.83f,-.5f},{w*.74f,.42f,1.04f},.15f);
        }
        const Vec3 pivot{0,hooved?1.45f:bear?.43f:.19f,hooved?-1.07f:-.74f};
        const float r=hooved?.39f:bear?.65f:.58f;
        head.at(T(pivot),[&] {
            muscle(head,fur,{},{r,r*1.05f,r*1.25f});
            muscle(head,muzzle,{0,-.15f,-r},{.74f*r,.65f*r,r},-.32f);
            muscle(head,deep,{0,-.24f,-r*1.88f},{.54f*r,.34f*r,.33f*r});
            if(kind==Tapir) taper(head,fur,{0,-.22f,-.92f},{0,-.79f,-1.33f},.24f,.13f);
            for(float side:sides) {
                muscle(head,deep,{side*r*.83f,.07f,-r*.55f},{.084f,.092f,.094f});
                muscle(head,fur,{side*r*.81f,r*.96f,.03f},{.174f,hooved?.38f:.22f,.154f},0,-side*.64f);
                muscle(head,ridge,{side*r*.86f,r*1.03f,-.06f},{.111f,hooved?.25f:.14f,.112f},0,-side*.64f);
                if(kind==Boar) taper(head,light,{side*.24f,-.33f,-.81f},{side*.51f,.09f,-1.02f},.1f,.01f);
                if(!hooved) continue;
                const Color horn=stag?light:deep;
                taper(head,horn,{side*.16f,.24f,0},{side*.61f,.92f,.37f},.109f,.074f);
                taper(head,horn,{side*.61f,.92f,.37f},{side*(stag?1.f:.46f),1.69f,.5f},.078f,.018f);
                if(stag) for(float t:{0.f,.44f}) {
                    taper(head,horn,{side*(.56f+.4f*t),.83f+t*.76f,.34f+t*.16f},
                          {side*(.68f+.48f*t),1.33f+t*.87f,-.16f+t*.33f},.065f,.012f);
                }
            }
        });
        if(antelope) for(float side:sides) muscle(body,ridge,{side*.528f,h-.18f,0},{.083f,.105f,1.24f});
        if(kind==Boar) for(int j=0;j<7;++j)
            taper(body,ridge,{0,h+.5f,-1.26f+j*.24f},{0,h+1.57f-j*.055f,-.93f+j*.24f},.145f,.01f);
        muscle(tail,hooved?light:ridge,{0,-.14f,.33f},{.18f,.18f,bear?.22f:.46f},.54f);
        for(int j=0;j<2;++j) {
            Kit limb(2);
            const float thick=hooved?.144f:bear?.34f:.23f;
            const Vec3 knee{0,-h*.5f,j?.22f:-.12f},foot{0,-h+.18f,0};
            muscle(limb,fur,{0,-.16f,0},{thick*1.29f,height*.73f,thick*1.5f});
            taper(limb,fur,{},knee,thick*1.33f,thick*.82f);
            taper(limb,kind==PolarBear?fur:ridge,knee,foot,thick*.85f,thick*.71f);
            muscle(limb,bear?fur:deep,foot+Vec3{0,0,-.12f},{thick,.18f,thick*1.48f});
            m.leg[j]=limb.appendTo(world);
        }
        m.body=body.appendTo(world);
        m.head=head.appendTo(world);
        m.tail=tail.appendTo(world);
    }
}

void Models::drawAnimal(Frame& frame,const Animal& a,Ground terrain,int ticks) const {
    const auto& m=fauna[int(a.kind)];
    const float clock=float(ticks)/tickRate;
    const float age=a.hp>0?0.f:float(ticks-a.deathTick)/tickRate;
    const float fall=smoothstep(0.f,a.aquatic()?1.7f:.57f,age);
    const float fade=smoothstep(3.f,6.2f,age);
    if(fade>=1) return;
    const Vec4 tint{3,-fade,-1,.16f};
    const auto draw=[&](MeshRange mesh,const Mat4& basis){emit(frame,mesh,basis,tint,fade<.55f);};
    if(a.aquatic()) {
        const float wave=std::sin(a.stride),dive=.34f*std::sin(clock*.91f+a.home.x);
        const auto pose=T(a.pos+up*(.21f+dive-1.6f*fade))*ry(-a.yaw)*rx(.075f*wave)*rz(2.94f*fall);
        draw(m.body,pose);
        draw(m.tail,pose*T(back*2.35f)*rx(wave*.37f));
        return;
    }
    const float h=shoulderHeight(a.kind),s=a.stats().scale;
    const bool hooved=a.kind==AnimalKind::Gazelle || a.kind==AnimalKind::Deer;
    const float w=hooved?.36f:a.predator()?.56f:.45f;
    const float step=std::sin(a.stride),pace=saturate(a.speed/7.f);
    const float bite=a.predator()?saturate((a.biteReady-ticks)*1.f/tickRate):0;
    const float lunge=std::sin(pi*saturate((bite-.65f)/.35f));
    const auto basis=groundFrame(a.pos,a.yaw,terrain)*Mat4::scale({s,s,s});
    const auto body=basis*T({0,h+std::abs(step)*.16f*pace-(h-w*1.8f)*fall,-lunge*.37f})*
                    rz(fall*1.49f)*rx(-lunge*.2f)*T(-up*h);
    draw(m.body,body);
    const float graze=hooved && a.speed==0?.62f+.55f*std::sin(clock*1.3f+a.home.z):0;
    draw(m.head,body*T({0,h+.22f,-1.24f})*ry(.12f*std::sin(a.stride+clock))*
                rx(.08f*step-graze-lunge*.41f));
    draw(m.tail,body*T({0,h+.13f,1.62f})*ry(.43f*std::sin(clock*4.4f+a.home.x)));
    for(float side:sides) for(int j=0;j<2;++j) {
        const float swing=step*side*(j?1:-1)*saturate(a.speed*.22f);
        draw(m.leg[j],body*T({w*side,h,j?.98f:-1.06f})*rx(swing*.67f+fall*(j?.32f:-.42f)));
    }
}
