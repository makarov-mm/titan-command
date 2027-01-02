// One solid plot in the navigation mesh. Slabs break away from the top
// down, but the cellar, lift core and collapsed masonry still occupy it.
void rubblePile(Yard& b,Rng& rng,Vec3 center,Vec2 spread,float scale,int count) {
    const auto base=b.transform;
    for(int k=0;k<count;++k) {
        const float u=rng.range(-1,1),v=rng.range(-1,1);
        const float y=std::max(0.f,1.f-u*u-v*v);
        const float size=scale*rng.range(.31f,1.3f);
        const auto rotation=toMat4(Quat::axisAngle(right,rng.range(-.68f,.61f)),{});
        const float axis=rng.range(0,pi);
        auto p=center+Vec3{u*spread.x,scale*.93f*y,v*spread.y};
        b.transform=base*yaw(p,axis)*rotation;
        const Vec3 tint=rng.chance(.28f)?Vec3{.25f,.117f,.074f}:Vec3{.29f,.25f,.199f};
        b.paint(tint*rng.range(.37f,1.4f),M::Concrete);
        b.box({},{size,.33f*size,.68f*size});
    }
    b.transform=base;
}

// Residential rows and high-rises use separate wings. The main wing always
// reaches the ballistic roof. Shorter wings can collapse to the podium and
// expose the fire wall between units, without changing the street footprint.
void cityWings(Yard& b,Ground ground,const Cover& c,int id,int damage,bool tower) {
    const auto arena=ground.arena;
    Rng plan(hash32(id,int(arena),8703));
    const bool across=c.half.x>=c.half.z;
    const auto base=yaw({c.center.x,0,c.center.z},(across?0.f:.5f)*pi+plan.index(2)*pi);
    const float x=std::max(c.half.x,c.half.z)-.93f,z=std::min(c.half.x,c.half.z)-1.04f;
    const auto [podium,rise,top,floors]=blockLevels(ground,c,damage);
    const bool office=tower && plan.chance(arena==Arena::Concrete?.87f:.58f);
    const bool brick=!tower && plan.chance(arena==Arena::Industrial?.88f:.46f);
    const Vec3 stone=arena==Arena::Polar || arena==Arena::Icebreaker?Vec3{.63f,.67f,.69f}:
        arena==Arena::Pripyat?Vec3{.423f,.426f,.349f}:arena==Arena::Giza?Vec3{.71f,.55f,.342f}:
        arena==Arena::Flooded?Vec3{.39f,.48f,.415f}:arena==Arena::Concrete?Vec3{.47f,.49f,.53f}:
        arena==Arena::Archipelago?Vec3{.84f,.794f,.67f}:Vec3{.63f,.58f,.47f};
    const Vec3 wall=(brick?Vec3{.46f,.19f,.113f}:lerp(stone,steel,plan.range(.04f,.59f)))*(1-.18f*damage);
    const Vec3 accents[]{navy,{.45f,.148f,.061f},{.08f,.28f,.26f},{.57f,.36f,.118f}};
    const Vec3 trim=accents[plan.index(4)];
    const Vec3 roofing=(arena==Arena::Polar || arena==Arena::Icebreaker?frost*.62f:steel*.38f)*(1-.23f*damage);
    b.transform=base;
    b.paint(steel*.66f,M::FacadeConcrete);
    b.box({0,podium*.5f,0},{x+.93f,podium*.5f,z+1.04f});

    auto wing=[&](int section,float left,float rightEdge,float depth,int levels) {
        const auto origin=base*Mat4::translation({(left+rightEdge)*.5f,0,0});
        const float width=(rightEdge-left)*.5f;
        const float roof=section==1?top:podium+rise*levels;
        Rng rng(hash32(id,section,5791));
        const auto coat=section==1?wall:wall*(section==0?.79f:1.12f);
        const bool breached=damage && (section==2 || damage==2);
        b.transform=origin;
        if(levels) {
            b.paint(coat,brick?M::FacadeBrick:M::FacadeConcrete);
            b.box({0,(podium+roof)*.5f,0},{width,(roof-podium)*.5f,depth});
            b.paint(roofing,M::Concrete);
            b.box({0,roof-.18f,0},{width-.025f,.2f,depth+.26f});
        }
        for(int side=0;side<4 && levels;++side) {
            // End walls shared with another wing are left as solid masonry.
            if(side==1 && section!=2) continue;
            if(side==3 && (section==2 || (!tower && section==1))) continue;
            const float length=side%2?depth:width;
            const int panels=std::max(2,int(std::round(2*length/(office?3.2f:4.15f))));
            const float pitch=(2*length-.6f)/panels;
            b.transform=origin*yaw({},side*pi*.5f)*Mat4::translation({0,podium,side%2?width:depth});
            const float height=rise*levels;
            b.paint(stone*.68f,M::FacadeConcrete);
            b.box({0,height-.24f,.20f},{length-.045f,.20f,.22f});
            if(!damage) {
                b.paint(steel,M::GalvanizedSteel);
                b.box({0,height+.17f,.07f},{length-.068f,.16f,.12f});
            }
            // Narrow mullions carry uninterrupted vertical reflections on the
            // office blocks. Elsewhere the solid bays support projecting loggias.
            if(office) {
                for(int i=0;i<=panels;++i) {
                    const float u=(i-.5f*panels)*pitch;
                    b.paint(i%2?steel:stone,M::GalvanizedSteel);
                    b.box({u,height*.5f,.14f},{.108f,height*.5f-.06f,.16f});
                }
            }
            for(int k=0;k<levels;++k) {
                const float y=k*rise;
                const bool arcade=k==0 && !(side%2);
                if(arcade || office || (brick && k%2==1)) {
                    b.paint(arcade?trim:brick?stone*.62f:navy,M::PaintedMetal);
                    b.box({0,y+rise-.6f,.22f},{length-.06f,.15f,arcade?.75f:.13f});
                }
                for(int i=0;i<panels;++i) {
                    const float u=(i+.5f-.5f*panels)*pitch;
                    const bool balcony=!office && !brick && side%2==0 && k>0 && (i+section)%3==0;
                    const bool door=arcade && i==panels/2;
                    const bool shattered=damage && rng.chance((k==levels-1?.45f:.12f)*damage);
                    const float w=pitch*(office?.49f:brick?.31f:.37f);
                    const float sill=door?.08f:balcony?.28f:office?.22f:.91f;
                    const float h=(rise-sill-.75f)*.5f;
                    b.paint(ink,M::DarkMetal);
                    b.rect({u,y+sill+h,.035f},std::min(w+.085f,.495f*pitch),h+.092f);
                    if(shattered) {
                        b.shattered({u,y+sill+h,.67f});
                        b.paint(ink*.52f,M::ConcreteDark);
                        b.rect({u,y+sill+1.94f*h,.145f},w,.19f*h);
                        b.paint(steel*.63f);
                        b.beam({u-w,y+sill,.08f},{u+w,y+sill+h*1.5f,.5f},.069f,.08f);
                        continue;
                    }
                    b.use(rng.chance(.13f)?M::DarkMetal:M::WindowGlass);
                    b.rect({u,y+sill+h,.06f},w,h);
                    b.paint(office?steel:stone*.58f);
                    b.rect({u,y+sill+h,.095f},.064f,h);
                    if(brick) b.rect({u,y+sill+.78f*h,.109f},w,.049f);
                    if(balcony) {
                        b.paint(stone*.75f,M::Concrete);
                        b.box({u,y+.04f,.49f},{w+.31f,.095f,.5f});
                        b.paint(trim);
                        b.box({u,y+.56f,.92f},{w+.28f,.44f,.055f});
                        b.paint(enamel);
                        b.rect({u,y+1.f,.99f},w+.3f,.048f);
                    }
                }
            }
        }
        b.transform=origin*Mat4::translation({0,roof,0});
        if(breached) {
            rubblePile(b,rng,{}, {width*.85f,depth*.83f},1.26f,32);
            for(float sign:sides) {
                b.paint(stone*.62f,M::FacadeConcrete);
                const Vec3 pillar{width*.56f,0,sign*depth*.74f};
                b.box(pillar+up*.84f,{.31f,.85f,.31f});
                b.beam(pillar+up*1.64f,pillar+Vec3{-width*.83f,.4f,.3f},.21f,.31f);
                b.paint(rust*.57f,M::GalvanizedSteel);
                for(float s:sides)
                    b.beam(pillar+Vec3{0,1.56f,.16f*s},pillar+Vec3{.44f*s,2.31f,.3f*s},.065f,.07f);
            }
            return;
        }
        // Ductwork, louvred fan banks and a lift overrun break up the roofs
        // visible from the tactical camera. No separate render pass is needed.
        b.paint(steel*.76f,M::GalvanizedSteel);
        b.box({0,.34f,0},{.46f,.31f,depth*.72f});
        for(float sign:sides) {
            b.paint(stone*.68f,M::Concrete);
            b.box({0,.5f,sign*depth*.57f},{1.34f,.51f,1.27f});
            b.paint(ink);
            b.box({0,1.03f,sign*depth*.57f},{1.15f,.065f,1.09f});
            b.paint(steel);
            for(int k=-2;k<=2;++k)
                b.box({0,1.13f,sign*depth*.57f+k*.39f},{1.12f,.044f,.058f});
        }
        if(section!=1 || damage) return;
        b.paint(wall,M::FacadeConcrete);
        b.box({0,1.03f,0},{width*.47f,1.03f,2.2f});
        b.paint(trim);
        b.box({0,2.14f,0},{width*.48f,.13f,2.31f});
        if(tower) {
            b.paint(steel,M::GalvanizedSteel);
            b.cylinder({0,2.22f,0},{0,5.92f,0},.17f,.09f,6);
            b.use(M::SignalRed);
            b.box({0,5.96f,0},{.16f,.21f,.16f});
        } else if(brick) {
            b.paint(rust*.75f,M::FacadeBrick);
            for(float sign:sides) b.box({sign*width*.74f,1.21f,0},{.46f,1.23f,.63f});
        }
    };
    if(tower) {
        const float shoulder=x*plan.range(.22f,.43f);
        wing(1,-x,shoulder,z,floors);
        wing(2,shoulder,x,z-.91f,std::max(0,floors-2-damage));
    } else {
        const float a=-x*plan.range(.26f,.49f),d=x*plan.range(.21f,.44f);
        wing(0,-x,a,z-1.05f,std::max(1,floors-plan.index(2)));
        wing(1,a,d,z,floors);
        wing(2,d,x,z-.71f,std::max(0,floors-1-damage));
    }
    b.transform=base;
}

void tenement(Yard& b,Ground ground,const Cover& c,int id,int damage) {
    const auto arena=ground.arena;
    const auto form=cityForm(ground,c);
    if(form!=CityForm::Compact) {
        cityWings(b,ground,c,id,damage,form==CityForm::Tower);
        return;
    }
    Rng rng(hash32(id,int(arena),14827));
    const int spin=rng.index(4);
    const Vec3 h=spin%2?Vec3{c.half.z,c.half.y,c.half.x}:c.half;
    const auto base=yaw({c.center.x,0,c.center.z},spin*pi*.5f);
    const auto [podium,rise,top,floors]=blockLevels(ground,c,damage);
    const bool hotel=id%3==0,polar=arena==Arena::Polar || arena==Arena::Icebreaker,jungle=arena==Arena::Jungle;
    const Vec3 clay{.54f,.195f,.098f};
    const auto facade=id%3==1?M::FacadeBrick:M::FacadeConcrete;
    const Vec3 concrete=polar?Vec3{.56f,.60f,.61f}:
        arena==Arena::Flooded?Vec3{.29f,.38f,.34f}:arena==Arena::Concrete?Vec3{.45f,.48f,.53f}:
        arena==Arena::Pripyat?Vec3{.356f,.368f,.295f}:arena==Arena::Giza?Vec3{.65f,.494f,.32f}:
        arena==Arena::Archipelago?Vec3{.69f,.62f,.55f}:Vec3{.46f,.432f,.348f};
    const Vec3 wall=lerp(concrete,clay,id%4==0?.92f:rng.range(.11f,.41f))*(1-.23f*damage);
    const Vec3 enamelBand=hotel?Vec3{.045f,.35f,.34f}:id%2?Vec3{.71f,.275f,.044f}:Vec3{.132f,.186f,.235f};
    const auto floorColor=polar?Vec3{.486f,.553f,.626f}:
        arena==Arena::Archipelago?Vec3{.068f,.19f,.17f}:Vec3{.123f,.127f,.122f};
    const float x=h.x-.86f,z=h.z-.86f;
    const int nx=std::clamp(int(x*.51f),4,8),nz=std::clamp(int(z*.51f),4,8);
    const float dx=2*x/nx,dz=2*z/nz;
    b.transform=base;
    b.paint(concrete*.42f,facade);
    b.box({0,podium*.5f,0},{h.x,podium*.5f,h.z});
    // A surviving elevator core anchors the undamaged corner.
    const Vec3 core{dx*.5f-x,top*.5f,dz*.5f-z};
    b.paint(wall*.69f,facade);
    b.box(core,{dx*.49f,top*.5f+.055f,dz*.49f});
    b.paint(enamelBand);
    b.box({core.x,top+.15f,core.z},{dx*.43f,.16f,dz*.44f});

    // Start the breach on a different bay and floor on each block. Each
    // level is a subset of the one below, keeping the columns supported.
    const float cut=rng.range(.56f,1.17f)-.39f*damage;
    auto level=[&](int i,int j) {
        const float reach=(i+.45f)/nx+(j+.35f)/nz;
        const float broken=std::max(0.f,(reach-cut)*(hotel?.65f:1.04f))+.1f*damage;
        return std::clamp(int(floors*(1.12f-broken)+unitFloat(hash32(i,j,id))-.44f),0,floors);
    };
    for(int i=0;i<nx;++i) for(int j=0;j<nz;++j) {
        const int cap=level(i,j);
        const float roof=podium+cap*rise;
        const float px=(i+.5f)*dx-x,pz=(j+.5f)*dz-z;
        b.transform=base;
        for(int k=1;k<=cap;++k) {
            const float bottom=podium+(k-1)*rise,y=bottom+rise;
            const bool edge=i==0 || i==nx-1 || j==0 || j==nz-1;
            // Roof membrane and pale concrete fracture edges.
            b.paint((k==cap?floorColor:ink)*rng.range(.65f,1.28f),M::Concrete);
            b.box({px,y-.19f,pz},{.5f*dx,.19f,.5f*dz});
            const Vec3 post{px-.5f*dx+.22f,bottom+rise*.5f-.18f,pz-.5f*dz+.22f};
            b.paint(concrete*.83f,M::FacadeConcrete);
            b.box(post,{.19f,rise*.5f-.18f,.19f});
            if(!edge) continue;
            for(int side=0;side<4;++side) {
                if((side==0 && j!=nz-1)||(side==1 && i!=nx-1)||
                   (side==2 && j!=0)||(side==3 && i!=0)) continue;
                float r=.5f*(side%2?dz:dx);
                b.transform=base*yaw({px,bottom,pz},side*pi*.5f)
                                *Mat4::translation({0,0,(side%2?dx:dz)*.5f});
                b.paint(concrete*rng.range(.69f,1.02f),M::FacadeConcrete);
                b.box({.23f-r,.5f*rise-.17f,0},{.21f,.5f*rise-.17f,.19f});
                b.box({0,rise-.25f,.13f},{r-(side%2?.09f:.025f),.22f,.19f});
                bool blasted=cap<floors && k>=cap-1 && rng.chance(.71f);
                if(!blasted) {
                    const bool balcony=hotel && k>1 && side%2==0;
                    b.paint(wall*rng.range(.75f,1.19f),facade);
                    b.box({0,.52f,0},{r-(side%2?.16f:.015f),.52f,.14f});
                    b.box({.54f-r,rise*.45f,0},{.21f,rise*.4f,.12f});
                    b.paint(enamelBand);
                    b.rect({0,.81f,.15f},r,.19f);
                    if(!hotel && (i+j)%3==1) {
                        b.paint(wall*.89f,facade);
                        b.box({-.31f,rise*.52f,.14f},{.79f,rise*.42f,.11f});
                    }
                    if(damage && (i*3+j*5+k+side)%5<damage) {
                        b.shattered({.12f,rise*.55f,.81f});
                        b.paint(ink,M::ConcreteDark);
                        b.rect({.33f,rise*.5f+.31f,-.16f},r-.39f,(rise-1.42f)*.5f);
                        b.paint(steel*.48f,M::DarkMetal);
                        b.beam({-.41f,1.02f,.16f},{.58f,rise-.46f,.55f},.062f,.068f);
                    } else if(rng.chance(.7f)) {
                        b.paint(ink,rng.chance(.18f)?M::DarkMetal:M::WindowGlass);
                        b.rect({.33f,rise*.5f+.31f,-.16f},r-.39f,(rise-1.42f)*.5f);
                        b.paint(steel*.52f);
                        b.rect({.33f,rise*.5f+.31f,-.13f},.067f,(rise-1.42f)*.5f);
                    }
                    if(balcony) {
                        b.paint(concrete,M::Concrete);
                        b.box({0,.01f,.43f},{r-.12f,.1f,.4f});
                        b.paint(navy);
                        b.box({0,.55f,.81f},{r-.15f,.53f,.044f});
                        b.paint(steel);
                        b.rect({0,1.07f,.86f},r-.08f,.062f);
                    }
                } else {
                    b.paint(ink);
                    b.beam({.21f-r,rise-.62f,.14f},{r*.65f,rise*.35f,.5f},.09f,.12f);
                }
                b.transform=base;
            }
        }
        if(i==0 && j==0) continue;
        if(!cap || cap<floors) {
            rubblePile(b,rng,{px,roof,pz},{dx*.34f,dz*.35f},cap?.76f:1.24f,cap?5:12);
            if(!cap || rng.chance(.56f)) {
                b.paint(concrete*.64f,M::Concrete);
                float y=rng.range(.68f,2.1f);
                Vec3 end{px-dx*.38f,roof+y,pz-dz*.38f};
                b.box(end-up*(y*.5f),{.27f,y*.5f,.28f});
                b.paint(rust*.45f,M::GalvanizedSteel);
                for(float s:sides)
                    b.beam(end+right*(s*.15f),end+Vec3{.33f*s,.99f+.35f*s,.12f},.055f,.05f);
            }
            if(rng.chance(.47f)) {
                b.transform=base*yaw({px,roof+1.23f,pz},rng.range(-.39f,.39f))
                              *toMat4(Quat::axisAngle(right,rng.range(-.79f,-.38f)),{});
                b.paint(concrete,M::Concrete);
                b.box({},{.42f*dx,.15f,.48f*dz});
                b.paint(wall*.52f,M::Concrete);
                b.box({0,.42f,.44f*dz},{.41f*dx,.21f,.17f});
                b.transform=base;
            }
        } else if(!damage && ((i==1 && j==0) || rng.chance(.15f))) {
            b.paint(concrete*.72f,M::Concrete);
            b.box({px,top+.47f,pz},{1.4f,.47f,1.54f});
            b.paint(ink);
            b.box({px,top+.96f,pz},{1.21f,.026f,1.32f});
            b.paint(steel);
            for (int l=-2;l<3;++l) b.box({px,top+1.02f,pz+l*.49f},{1.18f,.051f,.071f});
        }
        if(!damage && (jungle || arena==Arena::Archipelago) && rng.chance(.24f)) {
            fronds(b,{px,roof+.5f,pz},rng.range(1.7f,3.8f),7,3,rng);
            if(i%3==0) canopy(b,{px,roof+.7f,pz},rng.range(1.7f,3.3f),rng,34);
        }
    }
    // Rooftop services on the lift shaft, torn aerials and empty cisterns.
    b.transform=base*Mat4::translation({core.x,top+.3f,core.z});
    if(damage) {
        rubblePile(b,rng,{0,.2f,0},{.4f*dx,.41f*dz},.8f,10);
        b.paint(rust*.42f,M::GalvanizedSteel);
        for(float s:sides)
            b.beam({s*.73f,0,0},{s*.85f,1.75f,.39f},.067f,.077f);
    } else if(id%4==0) {
        b.paint(ink);
        for(float sx:sides) for(float sz:sides)
            b.box({sx*1.01f,.69f,sz*1.01f},{.12f,.72f,.12f});
        b.paint(rust*.74f,M::GalvanizedSteel);
        b.cylinder({0,1.21f,0},{0,3.37f,0},1.66f,1.66f,10);
        b.paint(steel*.78f,M::GalvanizedSteel);
        b.cylinder({0,3.4f,0},{0,4.07f,0},1.77f,.29f,10);
        for(float y:{1.23f,2.1f,3.16f}) b.cylinder({0,y,0},{0,y+.11f,0},1.72f,1.72f,10,false);
    } else if(id%4==1) {
        b.paint(ink,M::GalvanizedSteel);
        b.beam({},{.82f,5.9f,.89f},.12f,.13f);
        for(int k=1;k<=3;++k) {
            Vec3 p{.24f*k,1.67f*k,.26f*k};
            b.beam(p-right*1.7f,p+right*1.7f,.081f,.085f);
        }
    }
    b.transform=base;
    // Masonry and snapped reinforcing beams along the breach.
    for(float side:sides) {
        for(int k=0;k<4;++k) {
            const float a=lerp(-.67f,.81f,k*.33f);
            Vec3 p=side>0?Vec3{x,0,a*z}:Vec3{a*x,0,z};
            p.y=groundHeight(ground,transformPoint(base,p))+.09f;
            rubblePile(b,rng,p,{1.14f,1.03f},1.14f,7);
            b.paint(steel*.41f,M::GalvanizedSteel);
            b.beam(p+up*.62f,p+Vec3{.85f,1.53f,1.01f},.115f,.14f);
        }
    }
    if(damage) return;
    // Numbered stairwell panel on the street elevation.
    b.transform=base*yaw({dx*.5f-x,top-3.1f,-z-.29f},pi);
    b.paint(enamelBand);
    b.box({},{.46f*dx,2.81f,.078f});
    b.paint(enamel);
    b.label(serial(id%100),{0,.17f,.09f},2.07f,.67f);
    b.rect({0,-1.62f,.09f},.32f*dx,.089f);
    b.transform=base;
}

// Opposite ends of a bombed-out dual carriageway. Both ramps descend away
// from the severed span. Their concrete footings stay inside the solid plots.

// Low demolition debris is cosmetic, so a convoy can drive through the lot.
void clearing(Yard& b,Ground ground,const Cover& c,int id) {
    Rng rng(hash32(id,int(ground.arena),81434));
    const auto base=yaw({c.center.x,0,c.center.z},0);
    const auto h=c.half;
    const auto point=[&](float x,float z) {
        return Vec3{x,groundHeight(ground,{c.center.x+x,0,c.center.z+z})+.09f,z};
    };
    for(int q=0;q<42;++q) {
        const auto p=point(rng.range(-h.x+1,h.x-1),rng.range(-h.z+1,h.z-1));
        // Broken paving rests at different pitches even on a level lot.
        b.transform=base*yaw(p,rng.range(-.43f,.43f))*
                    toMat4(Quat::axisAngle(right,.13f*std::sin(2.4f*q+.5f)),{});
        b.paint(Vec3{.18f,.155f,.132f}*rng.range(.32f,1.31f),M::FacadeConcrete);
        b.box({0,-.08f,0},{rng.range(1.09f,2.1f),.16f,rng.range(.36f,1.3f)});
        if(q%4==0) {
            b.paint(steel*.41f,M::GalvanizedSteel);
            b.beam({-.46f,0,.4f},{1.35f,.48f,-.5f},.12f,.1f);
        }
    }
    b.transform=base;
    for(float side:sides) for(float end:sides) {
        auto p=point(side*(h.x-2.f),end*(h.z-1.6f));
        rubblePile(b,rng,p,{2,1.6f},.56f,17);
    }
}

// Both halves work from the bank towards the road centre. The asphalt
// ends at the joint with the steel treadway. No ramp is left in the lane
// when the crossing opens.
void bridgeHead(Yard& b,Arena arena,const Cover& c,bool open) {
    b.transform=yaw(crossing::center(c),c.kind==CoverKind::NorthApproach?0.f:pi);
    const bool polar=arena==Arena::Icebreaker || arena==Arena::Polar;
    b.paint(polar?frost*.69f:Vec3{.31f,.29f,.253f},M::FacadeConcrete);
    b.box({0,-2.97f,-9.07f},{10.93f,2.95f,1.15f});
    for(float side:sides) {
        b.paint(steel*.52f,M::GalvanizedSteel);
        b.box({side*9.69f,.25f,-12.5f},{.48f,.34f,3.54f});
        b.box({side*9.69f,1.27f,-14.5f},{.33f,1.27f,.36f});
        for(int i=0;i<4;++i) {
            b.paint(i%2?ochre:ink);
            b.box({side*9.69f,.76f+i*.41f,-14.5f},{.35f,.2f,.37f});
        }
        b.use(open?M::SignalGreen:M::SignalRed);
        b.box({side*9.69f,2.63f,-14.5f},{.34f,.22f,.33f});
    }
}

void fieldCrossing(Yard& b,Arena arena,const Cover& c,int stage) {
    bridgeHead(b,arena,c,stage==3);
    for(float side:sides) {
        const float x=side*9.21f;
        b.paint(steel*.84f,M::GalvanizedSteel);
        b.box({x,-.55f,-7.f},{.38f,.62f,7.f});
        b.box({x,1.74f,-7.f},{.14f,.15f,7.f});
        for(int j=0;j<4;++j) {
            const float z=-14.f+j*3.5f;
            b.box({x,.87f,z},{.13f,.87f,.14f});
            b.beam({x,.15f,z},{x,1.73f,z+1.75f},.116f,.116f);
            b.beam({x,1.73f,z+1.75f},{x,.15f,z+3.5f},.116f,.116f);
        }
    }
    for(int k=0;k<16;++k) {
        const float z=k-15.5f;
        b.paint(steel*.54f,M::GalvanizedSteel);
        if(k%2==0) b.box({0,-.27f,z},{9.24f,.21f,.22f});
        if(stage==1 || (stage==2 && k>=10)) continue;
        b.paint(k%2?Vec3{.108f,.138f,.152f}:Vec3{.139f,.175f,.179f},M::GalvanizedSteel);
        b.box({0,-.07f,z},{9.1f,.169f,.498f});
        for(float sign:sides) {
            b.paint(k%4<2?ochre:ink);
            b.box({sign*8.46f,.112f,z},{.34f,.016f,.5f});
            b.paint(steel*.73f);
            b.box({sign*4.25f,.111f,z},{.148f,.014f,.49f});
        }
        if(k%6<3) {
            b.paint(enamel*.67f);
            b.box({0,.112f,z},{.118f,.013f,.49f});
        }
    }
}

void viaduct(Yard& b,Arena arena,const Cover& c,int id) {
    bridgeHead(b,arena,c,false);
    Rng rng(hash32(id,719));
    // A fractured lip of asphalt, snapped handrails and exposed tendons.
    for(int i=-7;i<=7;++i) {
        const float x=i*1.16f;
        const float end=rng.range(-7.3f,-3.57f);
        const auto tip=Vec3{x,rng.range(-2.2f,-.21f),end};
        b.paint(ink,M::ConcreteDark);
        b.box({x,-.24f,-12.38f},{.58f,.31f,3.62f});
        b.paint(steel*.49f,M::FacadeConcrete);
        b.beam({x,-.31f,-8.97f},tip,.578f,.32f);
        b.paint(rust*.74f,M::GalvanizedSteel);
        b.beam(tip,tip+Vec3{.27f,rng.range(-1.24f,.36f),1.85f},.09f,.09f);
    }
    for(float side:sides) {
        b.paint(steel*.68f,M::GalvanizedSteel);
        const float x=side*9.17f;
        b.beam({x,1.51f,-14.3f},{x,1.55f,-8.2f},.128f,.15f);
        b.beam({x,1.55f,-8.2f},{x-side*.47f,-1.23f,-5.f},.128f,.15f);
        for(float z:{-11.f,-9.f}) b.box({x,.75f,z},{.09f,.83f,.09f});
        b.paint(ochre*.77f);
        b.box({side*8.14f,.08f,-12.5f},{.132f,.022f,3.58f});
        rubblePile(b,rng,{side*5.16f,.12f,-10.61f},{2.44f,1.39f},1.06f,14);
        b.paint(steel);
        b.box({side*4.97f,.59f,-14.37f},{.19f,.6f,.19f});
        b.box({side*4.97f,.16f,-14.37f},{.36f,.15f,.76f});
    }
    b.paint(enamel*.77f);
    b.box({0,1.14f,-14.37f},{7.91f,.38f,.17f});
    for(float face:sides) {
        b.paint(vermilion*.9f);
        for(int i=-7;i<=7;++i) {
            const auto v=Vec3{i*1.04f,1.14f,-14.37f+face*.176f};
            b.beam(v-Vec3{.16f,.36f,0},v+Vec3{.16f,.36f,0},.196f,.02f);
        }
    }
}
