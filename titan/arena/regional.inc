// Regional sites share the same world parcel with pathfinding and projectiles.
// Local x follows the long side of the lot. Height is measured from the plinth.

// Octane Rivals' Blossom Pass roof adapted to the RTS view. The half-width
// narrows with each storey and the four hips turn up at the ends of the eaves.
void templeRoof(Yard& b,float y,float x,float z,float rise) {
    constexpr int steps=4, side=6;
    auto ring=[&](float t,float sink) {
        const float w=lerp(x,x*.21f,t), d=lerp(z,z*.17f,t);
        const std::array corners{Vec2{-w,d},Vec2{w,d},Vec2{w,-d},Vec2{-w,-d}};
        std::vector<Vec3> points;
        for(int i=0;i<4;++i) for(int j=0;j<side;++j) {
            const float u=float(j)/side;
            const auto v=corners[i]*(1-u)+corners[(i+1)%4]*u;
            const float tip=std::abs(2*u-1);
            const float lift=t*std::sqrt(t)+.38f*tip*tip*tip*(1-t)*(1-t);
            points.push_back({v.x,y+rise*lift-sink,v.y});
        }
        return points;
    };
    std::vector<std::vector<Vec3>> rings;
    for(int i=0;i<=steps;++i) rings.push_back(ring(float(i)/steps,0));
    b.paint({.052f,.119f,.154f},M::GalvanizedSteel);
    b.loft(rings,true,true,.49f);
    b.paint({.221f,.056f,.023f});
    b.loft({ring(0,.27f),ring(0,.018f)},true,true);
    for(int i=0;i<4;++i) {
        std::array<Vec3,steps+1> hip;
        for(int j=0;j<=steps;++j) hip[j]=rings[j][i*side]+up*.081f;
        b.paint({.143f,.244f,.26f});
        b.tube(hip,.15f,6);
        b.paint(ochre*.57f);
        b.cylinder(hip[0],hip[0]+up*.38f,.16f,.08f,6);
    }
}

void pagoda(Yard& b,const Site& lot) {
    const auto [base,x,z,h,id]=lot;
    const int floors=h>20?3:h>12?2:1;
    const float pitch=.88f*h/floors;
    const Vec3 lacquer{.37f,.031f,.014f};
    for(int level=0;level<floors;++level) {
        const float scale=.86f-.155f*level, y=pitch*level;
        const float w=x*scale, d=z*scale;
        b.transform=base;
        b.paint(lacquer);
        b.box({0,y+.34f*pitch,0},{.79f*w,.36f*pitch,.79f*d});
        b.paint(ink,M::ConcreteDark);
        b.box({0,y+.079f*pitch,0},{.88f*w,.078f*pitch,.88f*d});
        for(int face=0;face<4;++face) {
            const float a=.79f*(face%2?d:w), c=.79f*(face%2?w:d);
            b.transform=base*yaw({0,y,0},face*pi*.5f);
            const float bay=2*a/5;
            for(int i=-2;i<=2;++i) {
                b.paint({.87f,.644f,.41f},M::LampWarm);
                b.rect({i*bay,.392f*pitch,c+.035f},bay*.41f,.177f*pitch);
                b.paint(ink);
                b.rect({i*bay,.392f*pitch,c+.042f},.036f,.177f*pitch);
            }
            b.paint(lacquer);
            for(float sign:sides) {
                b.box({a*sign,pitch*.41f,c+.09f},{.16f,pitch*.33f,.16f});
                b.use(M::LampWarm);
                b.cylinder({a*sign,.38f*pitch,c+.46f},{a*sign,.5f*pitch,c+.46f},.29f,.29f,7);
                b.paint(lacquer);
            }
            b.box({0,pitch*.32f,c+.1f},{a,.065f,.12f});
        }
        b.transform=base;
        templeRoof(b,y+.674f*pitch,w,d,pitch*.326f);
    }
    b.paint({.56f,.29f,.076f});
    b.cylinder(up*(h*.874f),up*h,.31f,.032f,8);
    for(float a:{.9f,.93f,.96f}) b.rod(up*h*a,up*(h*a+.165f),.42f,8);
}

void shrineGate(Yard& b,const Site& s,Rng& rng) {
    const float h=s.h*.81f, x=s.x*.54f;
    const Vec3 red{.65f,.059f,.018f};
    for(float side:sides) {
        const auto p=right*side*x;
        b.paint(red);
        b.cylinder(p,p+up*h,.61f,.48f,10);
        b.box(p+up*h,{.83f,.18f,.89f});
        b.paint(tar);
        b.cylinder(p,p+up*(h*.17f),.72f,.66f,10);
        b.use(M::LampWarm);
        b.cylinder(p*.87f+up*h*.59f,p*.87f+up*h*.72f,.49f,.43f,9);
        b.paint(tar);
        b.beam(p*1.08f+up*(h+.67f),p*1.6f+up*(h+1.23f),.36f,.61f);
        const auto foot=right*(x*side)-out*(s.z*.53f);
        cherryTree(b,foot,h*.86f,std::min(3.43f,h*.34f),rng);
    }
    b.paint(red);
    b.box({0,h+.25f,0},{1.45f*x,.25f,.51f});
    b.box({0,h*.74f,0},{1.29f*x,.28f,.37f});
    b.box({0,h*.868f,0},{.56f,h*.12f,.25f});
    b.paint(tar);
    b.box({0,h+.69f,0},{1.12f*x,.24f,.62f});
}

// The stepped courses come from Titan Rivals' Sahara. At gameplay scale the
// three monuments need individual chipped blocks, a cap and a shadowed entry.
void necropolisSite(Yard& b,const Site& s,Rng& rng) {
    const auto [base,x,z,h,id]=s;
    if(z>19.f) {
        const float size=std::min(z,h/1.28f);
        pyramid(b,transformPoint(base,{}),size,0);
        const auto footing=b.transform;
        for(int face=0;face<4;++face) {
            b.transform=footing*yaw({},face*pi*.5f);
            for(int tier=0;tier<66;tier+=3) {
                const float r=size*(1.f-float(tier)/76);
                const float y=(tier+.5f)*size*1.28f/76;
                for(int j=0;j<4;++j) {
                    const float u=r*((j-1.5f)*.42f+rng.range(-.12f,.12f));
                    b.paint(sandstone*rng.range(.64f,1.17f),M::FacadeConcrete);
                    b.box({u,y,r},{r*.074f,size*.0079f,.074f});
                }
            }
        }
        b.transform=footing;
        b.paint(ink,M::ConcreteDark);
        b.box({0,1.71f,size+.12f},{1.51f,1.71f,.38f});
        b.paint(sandstone*1.23f,M::FacadeConcrete);
        for(float side:sides) {
            b.box({1.8f*side,1.74f,size+.18f},{.32f,1.74f,.58f});
            b.beam({side*2.7f,3.47f,size+.2f+.018f*side},{0,4.92f,size+.2f+.018f*side},.49f,.7f);
        }
        return;
    }
    b.paint(sandstone*.92f,M::FacadeConcrete);
    b.box({0,.69f,0},{x*.91f,.69f,z*.86f});
    if(id%4==0 || id%4==3) {
        // The small burial courts alternate intact and broken obelisks.
        const auto ring=[](Vec3 p,float w) {
            return std::vector<Vec3>{p+Vec3{-w,0,w},p+Vec3{w,0,w},
                                      p+Vec3{w,0,-w},p+Vec3{-w,0,-w}};
        };
        for(float side:sides) {
            const auto foot=right*(side*x*.49f);
            const float high=h*(side>0 || id%2?.88f:.41f);
            const float r=z*.13f;
            b.paint(sandstone*.71f,M::FacadeConcrete);
            b.box(foot+up*1.63f,{2*r,.33f,2*r});
            b.paint(lerp(sandstone,oxide,.37f),M::FacadeConcrete);
            b.loft({ring(foot+up*1.94f,r),ring(foot+up*high,r*.64f)},true,true);
            if(high>h*.5f) {
                b.paint(ochre*.77f);
                b.loft({ring(foot+up*high,r*.66f),ring(foot+up*h,.026f)},true,true);
            }
        }
        palm(b,{-.18f*x,1.36f,.56f*z},.65f*h,rng,true);
        return;
    }
    b.paint(sandstone*.86f,M::FacadeConcrete);
    b.box({0,h*.25f,-z*.41f},{x*.75f,h*.25f,z*.3f});
    for(int k=-2;k<=2;++k) {
        const auto p=right*(x*k*.35f)+out*(z*.45f);
        const float high=h*(k==-2 || (k==1 && id%2)?rng.range(.32f,.63f):.86f);
        b.paint(sandstone*rng.range(.83f,1.14f),M::FacadeConcrete);
        b.cylinder(p,p+up*high,1.1f,.88f,12);
        b.cylinder(p+up*high,p+up*(high+.6f),.88f,1.34f,12);
        b.paint({.135f,.211f,.202f});
        b.rod(p+up*(high-.31f),p+up*(high-.09f),.90f,12);
    }
    b.paint(sandstone*1.16f,M::FacadeConcrete);
    b.box({-x*.17f,h*.86f+1, z*.45f},{x*.295f,.45f,1.19f});
    if(!(id%2)) palm(b,{x*.86f,0,-z*.58f},h*.86f,rng,true);
}

// In the mill the end grain and dark bark are separate materials. Cross rails
// hold two sizes of log stack under the gantry beside the slatted saw shed.
void sawmill(Yard& b,const Site& lot,Rng& rng) {
    const auto [base,x,z,h,id]=lot;
    const Vec3 pine{.424f,.238f,.108f};
    const float ridge=.86f*h, eave=.57f*h;
    b.paint(oxide*.7f,M::FacadeBrick);
    b.box({0,.5f*eave,-.42f*z},{.87f*x,.5f*eave,.45f*z});
    for(int k=-8;k<=8;++k) {
        b.paint(pine*rng.range(.5f,.98f),M::Concrete);
        b.box({k*x*.10f,eave*.45f,.04f*z},{.047f*x,eave*.44f,.13f});
    }
    for(float side:sides) {
        b.paint(ink,M::ConcreteDark);
        b.box({side*.54f*x,eave*.33f,.08f*z},{.21f*x,eave*.33f,.08f});
        b.paint(id%2?zinc:oxide*1.35f,M::GalvanizedSteel);
        b.beam({0,eave,(-.42f+side*.52f)*z},{0,ridge,-.42f*z},(.949f+.003f*side)*x,.21f);
        b.paint(oxide);
        for(float end:sides) {
            b.beam({end*x*.83f,eave-.07f,(-.42f+side*.524f)*z},{end*x*.83f,ridge,-.42f*z},.21f+.017f*side,.31f);
            b.box({end*x*.87f,eave*.48f,(-.42f+side*.43f)*z},{.18f,eave*.49f,.23f});
        }
        b.paint(ink);
        b.box({side*.44f*x,.26f,.56f*z},{.23f,.26f,.38f*z});
    }
    b.paint(zinc,M::GalvanizedSteel);
    b.rod({.61f*x,0,-.58f*z},{.61f*x,h,-.58f*z},.49f,9);
    b.paint(tar);
    b.rod({.61f*x,h-.33f,-.58f*z},{.61f*x,h,-.58f*z},.55f,9);
    for(int row=0;row<4;++row) for(int j=0;j<5-row;++j) {
        const auto center=Vec3{0,.92f+.88f*row,z*.56f+(j+.5f*row-2)*1.01f};
        const auto span=right*(x*rng.range(.64f,.85f));
        b.paint(pine*rng.range(.155f,.48f),M::Concrete);
        b.rod(center-span,center+span,.49f,8);
        b.paint({.68f,.4f,.183f},M::Concrete);
        for(float sign:sides)
            b.cylinder(center+span*sign,center+span*sign+right*(.064f*sign),.452f,.452f,8);
    }
    for(float side:sides) {
        b.paint(ochre*.63f);
        b.box({side*x*.78f,.36f*h,.56f*z},{.24f,.36f*h,.31f});
    }
    b.box({0,.72f*h,.56f*z},{x*.81f,.24f,.34f});
    b.paint(tar);
    b.rod({0,.72f*h,.56f*z},{0,.49f*h,.56f*z},.094f);
    b.box({0,.49f*h,.56f*z},{.34f,.41f,.4f});
}

// Solid glacial fragments live inside impassable plots. The channel itself
// stays clear of ornamental chunks that would appear to block vessels.
void iceShelf(Yard& b,const Site& s,Rng& rng) {
    for(int j=0;j<13;++j) {
        const float span=std::sqrt(j/13.f)*.72f;
        const auto v=radial(j*2.39f);
        const auto p=Vec3{s.x*v.x*span,0,s.z*v.z*span};
        const auto high=p+up*(s.h*(j?rng.range(.37f,.87f):.94f));
        const float r=s.z*rng.range(.24f,.42f);
        const int facets=5+j%3;
        b.paint(lerp(Vec3{.069f,.233f,.328f},frost,rng.range(.16f,.74f)),M::Concrete);
        b.cylinder(p-up*.18f,high,r*1.33f,r*.76f,facets);
        b.paint(frost*rng.range(1.05f,1.34f),M::Concrete);
        b.cylinder(high-up*.24f,high+up*.48f,r*.78f,r*.66f,facets);
    }
}

// A red survey ship beached in the fast ice with a reinforced bow, raised
// wheelhouse, radar mast, cable winches and the pair of yellow lifeboats.
void frozenHull(Yard& b,const Site& s) {
    const auto [base,x,z,h,id]=s;
    const auto deck=[&](float y,float scale) {
        const float u=x*.96f*scale,v=z*.61f*scale;
        return std::vector<Vec3>{{-u,y,v*.78f},{.48f*u,y,v},{.83f*u,y,v*.68f},{u,y,0},
            {.83f*u,y,-v*.68f},{.48f*u,y,-v},{-u,y,-v*.78f}};
    };
    b.paint({.52f,.045f,.021f});
    b.loft({deck(0,.82f),deck(h*.34f,1)},true,true);
    b.paint(tar);
    b.loft({deck(h*.29f,.991f),deck(h*.37f,1.009f)},true,true);
    b.paint(frost*.83f);
    b.loft({deck(.368f*h,.97f),deck(.386f*h,.97f)},true,true);
    const auto bridge=right*(x*.17f);
    b.paint(enamel);
    b.box(bridge+up*(h*.47f),{.29f*x,.105f*h,.38f*z});
    b.paint({.04f,.084f,.13f},M::WindowGlass);
    b.box(bridge+up*(h*.616f),{.26f*x,.053f*h,.48f*z});
    b.paint(enamel);
    b.box(bridge+up*(h*.679f),{.29f*x,.023f*h,.53f*z});
    for(float sign:sides) {
        b.paint(ochre);
        const auto boat=out*(z*.37f*sign)-right*x*.48f+up*h*.46f;
        b.beveledBox(boat,{x*.185f,.074f*h,z*.11f},.47f);
        b.paint(oxide);
        const auto pipe=out*(z*.18f*sign)-right*x*.269f;
        b.cylinder(pipe+up*h*.375f,pipe+up*h*.66f,.66f,.61f,8);
        b.paint(ink);
        b.rod(pipe+up*h*.62f,pipe+up*h*.67f,.63f,8);
        for(int i=-2;i<=2;++i)
            b.box(bridge+up*h*.616f+right*(x*.116f*i)+out*(z*.483f*sign),{.088f,.061f*h,.058f});
    }
    b.paint(zinc);
    b.rod(bridge+up*h*.68f,bridge+up*h,.145f);
    for(float y:{.79f,.91f}) b.box(bridge+up*h*y,{.11f,.12f,z*.24f});
    b.use(M::SignalRed);
    b.box(bridge+up*h,{.17f,.18f,.17f});
    // Thin sheets ride up over the waterline where the hull is trapped.
    for(float side:sides) for(int j=0;j<7;++j) {
        const auto p=Vec3{x*(j-3)*.255f,0,z*side*.672f};
        const auto lip=p+up*(h*(.013f*j+(j%3?.15f:.24f)))-out*(side*z*.16f);
        b.paint(lerp(frost,Vec3{.32f,.59f,.69f},.41f),M::Concrete);
        b.cylinder(p,lip,z*.292f,z*.16f,5+j%3);
        b.paint(frost*1.14f,M::Concrete);
        b.cylinder(lip-up*.1f,lip+up*.23f,z*.162f,z*.14f,5+j%3);
    }
}

void ferrisWheel(WorldData& world,Yard& b,const Site& s) {
    const Vec3 axle=up*(s.h*.523f);
    const float r=std::min({s.h*.42f,s.x*.81f,axle.y-2.85f});
    b.paint(oxide*.54f,M::GalvanizedSteel);
    for(float sign:sides) {
        const auto pivot=axle+out*(sign*2.41f);
        for(float base:sides) b.beam(pivot,{r*.52f*base,0,sign*4.86f},.45f,.4f);
    }
    b.cylinder(axle-out*3.1f,axle+out*3.1f,.91f,.91f,12);
    // Keep the foundations in the lot. The rim and a single suspended
    // yellow basket are separate instanced meshes, including for shadows.
    auto& wheel=world.wheel;
    wheel.axle=s.base*Mat4::translation(axle);
    wheel.radius=r;
    Yard rim,car;
    constexpr int cars=FerrisWheel::seats;
    auto radialPoint=[&](int i){
        const float angle=2.f*pi*i/cars;
        return right*(r*std::cos(angle))+up*(r*std::sin(angle));
    };
    for(int i=0;i<cars;++i) {
        const auto u=radialPoint(i),v=radialPoint(i+1);
        rim.paint(i%4?oxide*1.08f:zinc*.42f,M::GalvanizedSteel);
        for(float sign:sides) {
            const auto o=out*(sign*1.52f);
            rim.rod(o+u,o+v,.214f);
            rim.rod(o+u*.846f,o+v*.846f,.113f);
            rim.rod(o+u*.846f,o+v,.098f);
            rim.rod(o,o+u,.106f);
        }
        rim.rod(u-out*1.57f,u+out*1.57f,.155f);
    }
    wheel.rim=append(world,rim.mesh);
    car.paint(oxide*.83f,M::GalvanizedSteel);
    for(float sign:sides) car.rod(out*sign,out*sign-up*2.1f,.081f);
    car.paint({.716f,.41f,.038f});
    car.cylinder(-up*2.35f,-up*1.26f,.92f,1.18f,10,false);
    car.cylinder(-up*.39f,-up*.13f,1.31f,.95f,10);
    car.paint(tar);
    car.rod(-up*1.61f,-up*1.49f,1.159f,10);
    car.cylinder(-up*2.39f,-up*2.31f,.92f,.92f,10);
    car.cylinder(-up*1.35f,-up*1.31f,1.11f,1.11f,10);
    car.paint(zinc*.62f,M::GalvanizedSteel);
    car.rod(-up*1.32f,-up*1.21f,1.19f,10);
    wheel.car=append(world,car.mesh);
    for(float sign:sides) {
        b.paint(oxide,M::FacadeBrick);
        b.box({s.x*.66f*sign,1.44f,s.z*.65f},{3.47f,1.44f,2.52f});
        b.paint(zinc*.6f);
        b.box({s.x*.66f*sign,3.f,s.z*.65f},{3.88f,.18f,2.82f});
    }
}

void regional(WorldData& world,Yard& b,Arena arena,const Cover& c,int id,Rng& rng,float floor,float height) {
    const bool start=id<=8;
    if((arena==Arena::Blossom && (height<7 || (start?id%3==0:rng.chance(.77f)))) ||
       (arena==Arena::Timberland && (height<7 || (start?id%2==0:id%8!=0))) ||
       (arena==Arena::Giza && std::min(c.half.x,c.half.z)<19 && id%3==0) ||
       (arena==Arena::Pripyat && c.center.x!=-311 && rng.chance(.47f))) {
        copse(b,arena,c,rng);
        return;
    }
    const auto base=yaw({c.center.x,floor,c.center.z},(c.half.x>=c.half.z?0.f:.5f)*pi+rng.index(2)*pi);
    const Site s{base,std::max(c.half.x,c.half.z),std::min(c.half.x,c.half.z),height,id};
    b.transform=base;
    b.paint(arena==Arena::Giza?sandstone:arena==Arena::Icebreaker?frost:cement*.63f,M::FacadeConcrete);
    b.box({0,-floor*.5f,0},{s.x,floor*.5f,s.z});
    switch(arena) {
    case Arena::Blossom:
        if(id%2) pagoda(b,s);
        else shrineGate(b,s,rng);
        break;
    case Arena::Giza: necropolisSite(b,s,rng); break;
    case Arena::Timberland: sawmill(b,s,rng); break;
    case Arena::Icebreaker:
        if(id==1 || id==10) frozenHull(b,s);
        else if(c.center.x>bankAt(arena,c.center.z)) iceShelf(b,s,rng);
        else if(rng.chance(.73f)) iceShelf(b,s,rng);
        else garage(b,s,false);
        break;
    case Arena::Pripyat:
        if(c.center.x==-311 && c.center.z==110) ferrisWheel(world,b,s);
        else if(id%3==0) condenser(b,s);
        else if(id%3==1) garage(b,s,false);
        else boiler(b,s);
        break;
    default:break;
    }
}
