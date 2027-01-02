// Industrial districts. All substantial props occupy an existing solid lot.
// The rails are flush with the road crossings, so no extra blockers are needed.
namespace district {
constexpr Vec3 cement{.397f,.365f,.297f}, oxide{.218f,.081f,.037f}, faded{.06f,.17f,.155f};
constexpr Vec3 tar{.076f,.084f,.083f}, zinc{.301f,.324f,.316f};

// Clip an axis-aligned pavement rectangle at every grid diagonal. The
// height function is piecewise linear on these same triangles, so shallow
// kerbs stay visible all the way up a hill without floating over its crest.
struct Pavement : Yard {
    Arena arena;
    explicit Pavement(Arena a):arena(a) {}
    void rect(Vec3 p,float w,float h) {
        if(!hasTerrain(arena)) { Yard::rect(p,w,h); return; }
        constexpr float cell=Terrain::step;
        const auto axis=transform;
        const auto a=transformPoint(axis,p-Vec3{w,h,0});
        const auto b=transformPoint(axis,p+Vec3{w,h,0});
        const auto left=std::min(a.x,b.x),low=std::min(a.z,b.z);
        const auto endX=std::max(a.x,b.x),endZ=std::max(a.z,b.z);
        transform=Mat4{};
        for(float x=cell*std::floor(left/cell);x<endX;x+=cell)
            for(float z=cell*std::floor(low/cell);z<endZ;z+=cell) {
                const float l=std::max(left,x),r=std::min(endX,x+cell);
                const float d=std::max(low,z),u=std::min(endZ,z+cell);
                const Vec2 corners[]{{l,u},{r,u},{r,d},{l,d}};
                for(float s:sides) {
                    if((s<0 && l+d>=x+z+cell) || (s>0 && r+u<=x+z+cell)) continue;
                    const auto first=std::uint32_t(mesh.vertices.size());
                    auto emit=[&](Vec2 q) {
                        auto v=onGround(arena,{q.x,0,q.y});
                        vertex(v+up*a.y,groundNormal(arena,v),q);
                    };
                    for(int i=0;i<4;++i) {
                        const auto from=corners[i],to=corners[(i+1)%4];
                        const float h0=(from.x+from.y-x-z-cell)*s;
                        const float h1=(to.x+to.y-x-z-cell)*s;
                        if(h0>=0) emit(from);
                        if(h0*h1<0) emit(lerp(from,to,h0/(h0-h1)));
                    }
                    for(auto i=first+2;i<mesh.vertices.size();++i) triangle(first,i-1,i);
                }
            }
        transform=axis;
    }
};

// Follow the western shoulder of the central avenue from yard to yard.
// Sample both edges of the track to keep it seated on uneven verges.
float trackX(Arena arena) { return 13.f*int(arena)-13.2f; }
void railway(WorldData& w,Arena arena) {
    for(float start=-kLimit+4;start<kLimit-4;start+=80) {
        Pavement b(arena);
        const float x=trackX(arena);
        b.transform=Mat4::fromBasis(right,-out,up,{x,0,0});
        auto plate=[&](float dx,float width,float z,float end,float y) {
            b.rect({dx,-.5f*(z+end),y},width,.5f*(end-z));
        };
        for(float z=start;z<std::min(start+80,kLimit-4);z+=2) {
            if(arena>=Arena::Industrial && waterDepth(arena,{x,0,z+1})>-3.f) continue;
            if(titan::crossing::overlaps(coverFor(arena),{x,0,z+1},{2,0,1})) continue;
            // Test the transverse road at a point outside the central shoulder.
            const bool crossing=touchesRoad(arena,{x+39,0,z+1});
            if(!crossing) {
                b.paint(tar,M::ConcreteDark);
                plate(0,1.93f,z,z+2,.045f);
                for(float step:{.15f,1.15f}) {
                    b.paint(lerp(oxide,cement,unitFloat(hash32(int(z),int(step)))*.68f),M::FacadeConcrete);
                    plate(0,1.52f,z+step,z+step+.31f,.078f);
                }
            }
            for(float s:sides) {
                b.paint(oxide*.43f);
                plate(s*.83f,.19f,z,z+2,.104f);
                b.paint(zinc*1.65f,M::GalvanizedSteel);
                plate(s*.83f,.087f,z,z+2,.136f);
            }
        }
        chunk(w,b,false);
    }
}

// Mount painted enamel advertising on the intact roof, with triangular
// struts and a rear service walkway. Removing the roof removes the sign.
void billboard(Yard& b,Ground arena,const Cover& c,int id) {
    if(cityForm(arena,c)!=CityForm::Row || hash32(id,812)%3) return;
    const float roof=blockLevels(arena,c,0).roof;
    const auto origin=yaw({c.center.x,roof,c.center.z},c.half.x>=c.half.z?0.f:.5f*pi);
    const float z=std::min(c.half.x,c.half.z)-1.39f;
    b.transform=origin*Mat4::translation({0,0,z});
    b.paint(steel*.63f,M::GalvanizedSteel);
    for(float x:{-6.f,0.f,6.f}) {
        b.box({x,2.95f,0},{.115f,3.2f,.115f});
        b.beam({x,0,-2.14f},{x,5.75f,0},.081f,.094f);
    }
    b.box({0,1.06f,-.41f},{7.58f,.096f,.61f});
    b.paint(tar);
    b.box({0,4,.17f},{8.27f,2.31f,.077f});
    constexpr Vec3 paint[]{oxide*1.66f,{.043f,.181f,.153f},navy};
    constexpr std::string_view names[]{"VOLNA","KARPAT","ORBITA"};
    const int brand=id%3;
    b.paint(paint[brand],M::FacadeConcrete);
    b.rect({0,4,.252f},8.11f,2.13f);
    b.paint(enamel*.83f);
    b.label(names[brand],{1.83f,4,.289f},2.24f,.84f);
    b.crest({-5.8f,3.8f,.286f},1.66f);
    b.paint(ochre*.77f);
    b.rect({-.5f,2.07f,.292f},7.56f,.106f);
}

// Rounded bonnet, raised trunk, a broken windscreen and the missing rear
// wheel distinguish a wreck from a team vehicle at the fixed camera height.
void wreck(Yard& b,Vec3 p,int id) {
    const auto base=b.transform;
    b.transform=base*yaw(p,id%2?.091f:pi-.127f);
    const Vec3 shell=lerp(id%3?enamel*.54f:faded,oxide,id%2?.37f:.12f);
    b.paint(ink);
    b.box({0,.42f,0},{2.47f,.25f,1.05f});
    b.paint(shell);
    b.beveledBox({0,.96f,0},{2.69f,.43f,1.16f},.155f);
    b.paint(steel*.54f,M::GalvanizedSteel);
    b.box({2.67f,.68f,0},{.14f,.104f,1.17f});
    b.paint(ink,M::WindowGlass);
    b.beveledBox({-.31f,1.61f,0},{1.59f,.54f,1.033f},.33f);
    b.paint(shell*.79f);
    b.box({-.31f,2.13f,0},{1.33f,.081f,.946f});
    b.paint(oxide,M::FacadeBrick);
    b.box({1.91f,1.407f,.28f},{.48f,.029f,.68f});
    for(float s:sides) {
        b.paint(shell*.52f);
        b.box({-.26f,1.654f,s*1.052f},{.092f,.38f,.06f});
        b.paint(enamel*.75f);
        b.box({2.69f,1.055f,s*.78f},{.06f,.116f,.232f});
        for(float f:sides) {
            if(f<0 && s>0) continue;
            const Vec3 ax{f*1.79f,.487f,s*1.062f};
            b.paint(ink);
            b.cylinder(ax-out*(s*.21f),ax+out*(s*.21f),.5f,.5f,8);
            b.paint(zinc);
            b.cylinder(ax+out*(s*.21f),ax+out*(s*.237f),.234f,.234f,7);
        }
    }
    b.transform=base;
}

// Short kerbside utility runs are separate from the rooftop transmission
// lines. Each span and the lit lens can disappear without a mesh upload.
void streetFurniture(WorldData& world,Ground ground) {
    const auto plan=streetPlan(ground);
    int id=0;
    for(const auto& prop:plan) {
        ++id;
        auto& mesh=world.streetMeshes.emplace_back();
        if(prop.omitted) continue;
        Yard b,ruin;
        const auto p=prop.pos;
        const float side=prop.side;
        b.transform=ruin.transform=Mat4::translation(p);
        if(prop.kind==StreetKind::Car) {
            b.transform=yaw(p,pi*.5f);
            wreck(b,{},id);
            ruin.paint(ink,M::DarkMetal);
            ruin.beveledBox({0,.17f,0},{1.07f,.21f,2.44f},.12f);
            ruin.paint(oxide*.65f,M::GalvanizedSteel);
            ruin.beam({-.9f,.24f,-1.7f},{.88f,.95f,-.5f},.078f,.09f);
            ruin.beam({-.93f,.3f,1.56f},{-.88f,.84f,-.51f},.073f,.09f);
            ruin.paint(ink);
            ruin.cylinder({1.45f,.13f,.64f},{1.45f,.41f,.64f},.54f,.50f,8);
        } else if(prop.kind==StreetKind::Pole) {
            b.paint(cement,M::Concrete);
            b.cylinder({0,-.35f,0},{0,10.64f,0},.36f,.188f,7);
            b.paint(tar,M::DarkMetal);
            b.box({0,10,0},{1.94f,.138f,.151f});
            for(float x:{-1.6f,0.f,1.6f}) {
                b.paint(zinc,M::GalvanizedSteel);
                b.rod({x,10,0},{x,10.91f,0},.065f,5);
                b.paint(faded,M::WindowGlass);
                for(float h:{10.32f,10.55f,10.78f})
                    b.cylinder({x,h,0},{x,h+.16f,0},.20f,.124f,6);
            }
            b.paint(oxide,M::DarkMetal);
            for(float s:sides) b.beam({0,8.48f,0},{s*1.52f,10,0},.082f,.067f);
            if(prop.cableTo>=0 && !plan[prop.cableTo].omitted) {
                Yard wire;
                wire.paint(ink,M::DarkMetal);
                for(float x:{-1.6f,0.f,1.6f}) {
                    const Vec3 insulator{x,10.93f,0};
                    wire.cable(p+insulator,plan[prop.cableTo].pos+insulator,1.52f,.064f);
                }
                mesh.cable=append(world,wire.mesh);
            }
            ruin.paint(cement*.72f,M::Concrete);
            ruin.cylinder({0,-.36f,0},{.22f,1.35f,0},.35f,.31f,6);
            ruin.beam({.21f,.4f,.42f},{-1.f,.21f,5.55f},.27f,.27f);
            ruin.paint(ink,M::DarkMetal);
            ruin.beam({-2.55f,.49f,5.03f},{.34f,.39f,5.96f},.11f,.12f);
        } else if(prop.kind==StreetKind::Light) {
            b.paint(steel*.76f,M::GalvanizedSteel);
            b.cylinder({0,-.25f,0},{0,7.89f,0},.24f,.11f,7);
            b.beam({0,7.86f,0},{-1.34f*side,8.83f,0},.108f,.117f);
            b.beam({-1.34f*side,8.83f,0},{-2.71f*side,8.83f,0},.095f,.097f);
            b.paint(tar,M::PaintedMetal);
            b.box({-2.7f*side,8.75f,0},{.81f,.15f,.378f});
            b.paint(ochre*.76f,M::PaintedMetal);
            b.cylinder({0,-.1f,0},{0,1.53f,0},.34f,.29f,7);
            Yard lens;
            lens.use(ground.arena==Arena::Polar?M::LampCold:M::LampWarm);
            lens.box(prop.head(),{.72f,.073f,.33f});
            mesh.lens=append(world,lens.mesh);
            ruin.paint(steel*.48f,M::GalvanizedSteel);
            ruin.beam({0,.12f,0},{-1.f,.23f,-5.f},.13f,.16f);
            ruin.beam({-1,.23f,-5},{-3.52f,.27f,-6.27f},.104f,.114f);
            ruin.box({-3.52f,.27f,-6.27f},{.81f,.15f,.38f});
        } else {
            b.paint(cement,M::FacadeConcrete);
            for(float z:{-6.f,0.f,6.f}) b.box({0,1.11f,z},{.17f,1.38f,.16f});
            for(float s:sides) {
                b.paint(steel*.55f,M::GalvanizedSteel);
                for(float y:{.43f,2.22f}) b.box({0,y,s*3.f},{.08f,.1f,3});
                for(int j=0;j<11;++j) b.box({0,1.33f,s*(j+.5f)*.535f},{.071f,.91f,.057f});
                b.paint(oxide,M::PaintedMetal);
                b.beam({0,.41f,0},{0,2.21f,6*s},.062f,.068f);
                ruin.paint(tar,M::DarkMetal);
                ruin.beam({0,.28f,.05f*s},{-1.73f,.16f,5.83f*s},.1f,.12f);
                ruin.beam({0,1.04f,0},{-.36f,.42f,5.56f*s},.081f,.097f);
            }
        }
        mesh.intact=append(world,b.mesh);
        mesh.debris=append(world,ruin.mesh);
    }
}

float slab(Arena arena,const Cover& c) {
    float base=groundHeight(arena,c.center);
    for(float i:sides) for(float j:sides)
        base=std::max(base,groundHeight(arena,c.center+Vec3{i*c.half.x,0,j*c.half.z}));
    return base+.29f;
}

// On a sloping site, cut a flight of steps into the retaining wall instead
// of projecting onto the clear vehicle lane. The stairwell ends at grade.
void podium(Yard& b,Arena arena,float floor,float x,float d,float landing,float offset) {
    b.paint(steel*.52f,M::FacadeConcrete);
    const auto foot=transformPoint(b.transform,{offset,0,d});
    const float rise=floor-groundHeight(arena,foot);
    if(rise<.56f || landing<2.f) {
        b.box({0,-floor*.5f,0},{x,floor*.5f,d});
        return;
    }
    const float span=1.48f;
    b.box({0,-floor*.5f,-landing*.5f},{x,floor*.5f,d-landing*.5f});
    for(float side:sides) {
        const float edge=(x-span-offset*side)*.5f;
        const float u=offset+side*span;
        b.box({u+side*edge,-floor*.5f,d-landing*.5f},{edge,floor*.5f,landing*.5f});
        b.paint(tar,M::GalvanizedSteel);
        b.beam({u,1.f,d-landing},{u,1.f-rise,d},.057f,.072f);
        b.box({u,.49f,d-landing},{.067f,.521f,.067f});
        b.box({u,.49f-rise,d},{.067f,.521f,.067f});
        b.paint(steel*.52f,M::FacadeConcrete);
    }
    const auto n=std::clamp(int(std::ceil(rise/.29f)),3,16);
    const float step=landing/n;
    for(int k=0;k<n;++k) {
        const float h=.5f*(floor-rise*float(k)/n);
        b.paint(cement*(.71f+.085f*(k%2)),M::FacadeConcrete);
        b.box({offset,h-floor,d-landing+step*(k+.5f)},{span,h,step*.5f});
    }
}

// Rail hall with a clock pavilion, glazed concourse and corrugated platform
// canopy. The positive local Z face always opens towards the railway.
void station(Yard& b,Arena arena,const Cover& c) {
    const float floor=slab(arena,c),h=c.half.y*2-floor;
    const float x=c.half.z,d=c.half.x;
    const auto base=yaw({c.center.x,floor,c.center.z},pi*.5f);
    b.transform=base;
    podium(b,arena,floor,x,d,3.04f,0);
    const float crown=h*.73f,width=std::min(x*.49f,5.72f),edge=d-4.1f;
    b.paint({.49f,.31f,.162f},M::FacadeConcrete);
    b.box({0,crown*.5f,-2.f},{x-.36f,crown*.5f,d-2.1f});
    b.paint(tar);
    b.box({0,crown-.13f,-2.f},{x-.09f,.23f,d-2.013f});
    for(float side:sides) {
        b.transform=base*yaw({0,0,side>0?edge:.1f-d},side>0?0:pi);
        b.paint(enamel*.71f,M::FacadeConcrete);
        b.box({0,crown-.55f,.01f},{x-.159f,.16f,.14f});
        const float gap=(x-width-.66f)*.5f;
        for(float s:sides) for(int j=0;j<2;++j) {
            const float u=s*(width+.27f+gap*(j+.5f));
            b.paint(ink,M::WindowGlass);
            b.rect({u,crown*.43f,.035f},.36f*gap,crown*.277f);
            b.paint(cement);
            b.rect({u,crown*.43f,.065f},.059f,crown*.277f);
            b.rect({u,crown*.52f,.066f},.36f*gap,.067f);
            b.box({u-s*.456f*gap,.5f*crown,.07f},{.12f,crown*.49f,.16f});
        }
    }
    b.transform=base;
    b.paint(cement*1.24f,M::FacadeConcrete);
    b.box({0,.5f*h,0},{width,h*.5f,edge+.44f});
    b.paint(oxide);
    b.box({0,h-.19f,0},{width+.25f,.24f,edge+.68f});
    for(float side:sides) {
        b.transform=base*yaw({side*(x-.36f),0,-2.f},side*.5f*pi);
        for(float u=2.3f-d;u<d-2.91f;u+=2.76f) {
            b.paint(ink,M::WindowGlass);
            b.rect({u,crown*.49f,.038f},.78f,crown*.221f);
            b.paint(cement*1.17f,M::FacadeConcrete);
            b.box({u,crown*.26f,.118f},{1.07f,.123f,.127f});
            b.rect({u,crown*.54f,.086f},.8f,.097f);
        }
    }
    b.transform=base;
    for(float u=-width;u<=width;u+=1.48f) {
        b.paint(oxide*.51f,M::GalvanizedSteel);
        b.box({u,h+.028f,0},{.067f,.058f,edge+.69f});
    }
    b.transform=base*Mat4::translation({0,0,edge+.46f});
    b.paint(ink);
    b.rect({0,h*.195f,.01f},width*.81f,h*.195f);
    b.paint(faded);
    b.rect({0,h*.53f,.04f},width*.96f,h*.093f);
    b.paint(enamel);
    b.label("STATION",{0,h*.53f,.066f},std::min(width*.34f,h*.131f));
    const auto dial=Vec3{0,h*.783f,0};
    const auto r=h*.125f;
    b.paint(tar);
    b.cylinder(dial,dial+out*.143f,r,r,16);
    b.paint(enamel);
    b.cylinder(dial+out*.142f,dial+out*.171f,r*.85f,r*.85f,16);
    b.paint(ink);
    b.beam(dial+out*.21f,dial+Vec3{.22f*r,.63f*r,.21f},.074f,.067f);
    b.beam(dial+out*.235f,dial+Vec3{-.41f*r,.11f*r,.235f},.074f,.067f);
    const float y=h*.379f;
    b.paint(steel,M::GalvanizedSteel);
    b.box({0,y,1.6f},{x-.15f,.12f,1.81f});
    for(float u=1-x;u<x;u+=4.5f) {
        b.paint(faded);
        b.box({u,y*.5f,2.67f},{.129f,y*.5f,.129f});
        b.beam({u,y-1.6f,2.67f},{u,y,.5f},.094f,.095f);
        b.paint(zinc);
        b.box({u,y+.18f,1.6f},{.073f,.072f,1.78f});
    }
}

// A second factory type uses a barrel vault with a continuous ridge vent.
// Pressed ribs and patch panels break the silhouette of the long roof.
void foundryRoof(Yard& b,float span,float rear,float front,float eave,float h,int id) {
    constexpr int divisions=8;
    const auto tint=(id/2)%2?Vec3{.125f,.236f,.209f}:Vec3{.297f,.153f,.098f};
    const auto point=[&](float x,int section) {
        const float t=float(section)/divisions;
        return Vec3{x,eave+4.f*t*(1.f-t)*(h-eave-.41f),lerp(rear,front,t)};
    };
    for(int k=0;k<divisions;++k) {
        const auto l=point(-span,k),r=point(span,k),l1=point(-span,k+1),r1=point(span,k+1);
        b.paint(tint*(.8f+.17f*unitFloat(hash32(k,id))));
        b.quad(l1,r1,r,l);
        for(float s:sides) {
            b.paint(cement*.71f,M::FacadeConcrete);
            const auto peak=point(s*span,k),next=point(s*span,k+1);
            const auto i=b.vertex({s*span,eave,(front+rear)*.5f},s*right,{});
            b.vertex(peak,s*right,{});
            b.vertex(next,s*right,{});
            b.triangle(i,s>0?i+1:i+2,s>0?i+2:i+1);
        }
        b.paint(zinc,M::GalvanizedSteel);
        for(float x=.31f-span;x<span;x+=3.08f) {
            b.beam(point(x,k)+up*.058f,point(x,k+1)+up*.058f,k%2?.088f:.076f,.101f);
        }
    }
    const auto vent=point(-.19f*span,divisions/2);
    b.paint(ink,M::WindowGlass);
    b.box(vent,{.56f*span,.42f,1.35f});
    b.paint(oxide,M::GalvanizedSteel);
    b.box(vent+up*.399f,{.59f*span,.103f,1.54f});
    for(float x=-span*.54f;x<span*.56f;x+=2.05f)
        for(float s:sides) b.box(vent+Vec3{x,0,s*1.35f},{.08f,.361f,.062f});
}

// Prefabricated concrete bays with brick infill, north lights and a tall
// boiler house. Reserve an inset forecourt for wrecks and loading gear.
void works(Yard& b,Arena arena,const Cover& c,int id) {
    Rng rng(hash32(id,int(arena),3184));
    const auto floor=slab(arena,c),h=2*c.half.y-floor;
    const auto x=std::max(c.half.x,c.half.z),d=std::min(c.half.x,c.half.z);
    const auto base=yaw({c.center.x,floor,c.center.z},c.half.x>=c.half.z?0.f:.5f*pi);
    const bool yard=h>=6.8f && d>7;
    const float front=d-(yard?3.72f:.54f),rear=.41f-d,span=x-.46f;
    const Vec3 coat=lerp(rng.chance(.42f)?oxide:faded,cement,rng.range(.03f,.25f));
    const bool brick=rng.chance(.46f);
    const Vec3 wall=(brick?Vec3{.34f,.153f,.083f}:cement)*rng.range(.75f,1.056f);
    const auto eave=h*(h>8.f?.72f:.81f);
    b.transform=base;
    podium(b,arena,floor,x,d,yard?3.16f:0.f,span*.17f);
    b.paint(wall,brick?M::FacadeBrick:M::FacadeConcrete);
    b.box({0,.5f*eave,(front+rear)*.5f},{span,.5f*eave,(front-rear)*.5f});
    for(int face=0;face<4;++face) {
        const float width=face%2?(front-rear)*.5f:span;
        const float depth=face%2?span:(front-rear)*.5f;
        b.transform=base*yaw({0,0,(front+rear)*.5f},face*.5f*pi)*Mat4::translation({0,0,depth});
        const int panels=std::max(3,int(std::round(width*.397f)));
        const float step=2*width/panels;
        b.paint(coat);
        b.box({0,eave-.33f,.081f},{width,.248f,.197f});
        b.paint(tar);
        b.rect({0,.58f,.012f},width,.58f);
        for(int i=0;i<panels;++i) {
            const float u=step*(i+.5f)-width;
            b.paint(cement*rng.range(.67f,1.f),M::FacadeConcrete);
            b.box({u-.5f*step,.5f*eave,.06f},{.175f,.5f*eave-.024f,.223f});
            if(!face && i==panels-2) {
                b.paint(ink);
                b.rect({u,eave*.407f,.082f},.47f*step,eave*.407f);
                b.paint(coat*.87f);
                b.rect({u,eave*.39f,.104f},.431f*step,eave*.39f);
                b.paint(zinc);
                for(float y=.58f;y<eave*.77f;y+=.42f)
                    b.rect({u,y,.118f},.424f*step,.039f);
                b.paint(oxide);
                b.box({u,eave*.831f,.51f},{.51f*step,.13f,.61f});
                continue;
            }
            const float y=.555f*eave;
            b.paint(tar);
            b.rect({u,y,.026f},step*.433f,eave*.287f);
            for(float s:sides) {
                b.use(rng.chance(.12f)?M::DarkMetal:M::WindowGlass);
                b.rect({u+s*step*.201f,y,.047f},step*.179f,eave*.26f);
            }
            b.paint(zinc*.66f);
            b.rect({u,y+.34f,.069f},step*.422f,.068f);
            b.paint(coat*.62f);
            b.box({u,eave*.264f,.117f},{.47f*step,.071f,.156f});
            // Streaking from the sill, and staggered chips in the fascia.
            b.paint(oxide*.83f,M::FacadeConcrete);
            const auto bleed=rng.range(.16f,.52f);
            b.rect({u-.31f*step,eave*.264f-bleed,.078f},rng.range(.058f,.173f),bleed);
            b.rect({u+.11f*step,eave-.39f,.282f},step*rng.range(.04f,.23f),.087f);
        }
    }

    // Soot-streaked folded roof. A narrow galvanized seam caps each panel.
    b.transform=base;
    const bool arched=hash32(id,62)%2==0 && h>=7.7f;
    if(arched) foundryRoof(b,span,rear,front,eave,h,id);
    else {
        const int lights=std::max(2,int(d*.48f));
        const float pitch=(front-rear)/lights;
        const auto crown=h-.29f;
        for(int i=0;i<lights;++i) {
            const float start=rear+i*pitch,end=start+pitch;
            b.paint(lerp(zinc,tar,rng.range(.43f,.93f)),M::GalvanizedSteel);
            b.quad({-span,crown,end},{span,crown,end},{span,eave,start},{-span,eave,start});
            b.paint(ink,M::WindowGlass);
            b.rect({0,(crown+eave)*.5f,end},span,(crown-eave)*.5f);
            b.paint(zinc);
            b.box({0,crown,end},{span+.11f,.093f,.092f});
            for(float u=1-span;u<span;u+=3.11f) {
                b.paint(rng.chance(.31f)?oxide:steel,M::GalvanizedSteel);
                b.rect({u,(crown+eave)*.5f,end+.026f},.082f,(crown-eave)*.5f);
                const Vec3 peak{u,crown+.04f,end},foot{u,eave+.04f,start};
                b.quad(peak,peak+right*.16f,foot+right*.16f,foot);
            }
            for(float s:sides) {
                b.paint(wall,M::FacadeConcrete);
                const Vec3 top{s*span,crown,end},foot{s*span,eave,end},tip{s*span,eave,start};
                const auto v=b.vertex(top,right*s,{}); b.vertex(foot,right*s,{}); b.vertex(tip,right*s,{});
                b.triangle(v,s>0?v+1:v+2,s>0?v+2:v+1);
            }
        }
    }
    const float tx=span-2.27f;
    b.paint(cement*.78f,M::FacadeConcrete);
    b.box({tx,h*.5f,front-2.f},{2.5f,h*.5f,2.38f});
    b.paint(tar);
    b.box({tx,h-.1f,front-2.f},{2.57f,.116f,2.435f});
    b.paint(coat);
    b.rect({tx,h*.602f,front+.399f},2.15f,h*.25f);
    b.paint(enamel*.89f);
    b.label(serial(id%100),{tx,h*.602f,front+.426f},std::min(h*.28f,2.39f));
    if(yard) {
        if(id%3!=1) wreck(b,{-span*.51f,0,front+1.93f},id);
        else {
            for(float z:{front+1.37f,front+2.56f}) {
                const Vec3 at{-span*.57f,.61f,z};
                b.paint(oxide,M::GalvanizedSteel);
                b.rod(at-right*2.85f,at+right*2.85f,.58f,9);
                b.paint(tar);
                b.cylinder(at-right*2.72f,at+right*2.72f,.53f,.53f,9);
            }
        }
        // Two oxidised exhausts with welded collars. The dark cores under
        // their lips read as open flues even from the tactical camera.
        for(float s:sides) {
            const Vec3 at{tx+s*.95f,0,front-2};
            b.paint(oxide*.72f,M::GalvanizedSteel);
            b.cylinder(at+up*h,at+up*(h+1.8f),.74f,.64f,8);
            b.paint(steel);
            for(float y:{.33f,1.58f})
                b.cylinder(at+up*(h+y),at+up*(h+y+.17f),.774f,.774f,8,false);
            b.paint(ink,M::DarkMetal);
            b.cylinder(at+up*(h+1.78f),at+up*(h+1.811f),.57f,.57f,8);
        }
    }
}

// Flush service connections link housing and yards to the nearest street.
// Keep them off default ore seams, drill pads, the water and other plots.
void yardPaths(WorldData& world,Arena arena,const Cover* stationLot,const std::vector<const Cover*>& factories) {
    const auto& lots=coverFor(arena);
    const auto rigs=drillSites(arena);
    const auto seams=mineralSites(arena);
    for(int tile=-2;tile<2;++tile) {
        Pavement b(arena);
        for(const auto& c:lots) {
            if(c.kind!=CoverKind::Local && c.kind!=CoverKind::Tenement) continue;
            if(int(std::floor(c.center.z/300))!=tile) continue;
            if(!roadDistrict(arena,c.center.x)) continue;
            Rng rng(hash32(int(c.center.x),int(c.center.z),4544));
            const bool yard=c.kind==CoverKind::Local;
            if(yard && arena==Arena::Canyon && &c!=stationLot &&
               std::find(factories.begin(),factories.end(),&c)==factories.end()) continue;
            const auto home=Vec3{c.center.x,0,c.center.z};
            const float skirt=yard?(arena==Arena::Pier?1.12f:0.f):2.41f;
            // Paving slabs enclose pedestrian lots, with a lowered curb at
            // the pavement edge. They survive a building's collapse.
            if(!yard) for(int face=0;face<4;++face) {
                const auto angle=face*pi*.5f;
                const auto width=(face%2?c.half.z:c.half.x)+(face%2?skirt:0.f);
                const auto depth=face%2?c.half.x:c.half.z;
                b.transform=yaw(home,angle)*Mat4::fromBasis(right,-out,up,{0,0,depth+skirt*.5f});
                const int n=std::max(3,int(width*.72f));
                const float step=2*width/n;
                if(arena!=Arena::Pier) {
                    b.paint(cement*.65f,M::FacadeConcrete);
                    b.rect({0,0,.035f},width,skirt*.5f);
                    b.paint(tar,M::FacadeConcrete);
                    b.rect({0,.142f-skirt*.5f,.046f},width,.107f);
                    continue;
                }
                b.paint(tar);
                b.rect({0,0,.03f},width,skirt*.5f);
                for(int i=0;i<n;++i) {
                    const float u=step*(i+.5f)-width;
                    b.paint(cement*rng.range(.52f,.813f),M::FacadeConcrete);
                    b.rect({u,.12f,.042f},step*.49f,skirt*.5f-.159f);
                    b.paint(rng.chance(.08f)?oxide:cement,M::FacadeConcrete);
                    b.rect({u,.124f-skirt*.5f,.051f},step*.49f,.096f);
                }
            }
            // Choose the shortest unobstructed route to an actual verge.
            const float width=yard?3.79f:2.66f;
            Vec3 start{},towards{};
            float best=64;
            for(int axis:{0,2}) for(float sign:sides) {
                if(&c==stationLot && (axis!=0 || sign<0)) continue;
                const Vec3 v=(axis?out:right)*sign;
                auto p=home+v*(c.half[axis]+skirt);
                float gap=0;
                for(;gap<best;gap+=1) {
                    const auto q=p+v*gap;
                    const float road=axis?(std::abs(q.z)>400.f?std::abs(q.z-std::copysign(460.f,q.z)-13):
                        std::abs(std::remainder(q.z-roadOffsetZ(arena),160.f))):std::abs(std::remainder(q.x-13.f*int(arena),200.f));
                    if(road<9.5f && roadDistrict(arena,q.x)) break;
                    auto touches=[&](Vec3 pos,float dx,float dz) {
                        return std::abs(q.x-pos.x)<dx+width && std::abs(q.z-pos.z)<dz+width;
                    };
                    bool blocked=waterDepth(arena,q)>-width || std::abs(q[axis])>=kLimit-13 ||
                                 titan::crossing::overlaps(lots,q,{width,0,width});
                    for(const auto& lot:lots) if(&lot!=&c && touches(lot.center,lot.half.x,lot.half.z)) blocked=true;
                    for(auto rig:rigs) if(touches(rig,10,10)) blocked=true;
                    for(auto seam:seams) if(touches(seam,18,18)) blocked=true;
                    if(blocked) { gap=best; break; }
                }
                if(gap>2 && gap<best) { best=gap; start=p; towards=v; }
            }
            if(best>=64) continue;
            b.transform=Mat4::fromBasis(cross(towards,up),towards,up,start);
            b.paint(cement*.65f,M::FacadeConcrete);
            b.rect({0,best*.5f,.028f},width,best*.5f);
            const int n=std::max(1,int(best*.211f));
            const float step=best/n;
            for(int i=0;i<n;++i) {
                const auto v=(i+.5f)*step;
                b.paint(tar*rng.range(1.09f,1.5f),M::FacadeConcrete);
                b.rect({0,v,.034f},width-.234f,step*.499f);
                if(yard) for(float s:sides) {
                    b.paint(tar*.85f,M::FacadeConcrete);
                    b.rect({s*1.43f,v,.041f},rng.range(.181f,.29f),step*.49f);
                }
            }
        }
        chunk(world,b,false);
    }
}

// Pair transformer masts only between industrial roofs that have an open
// line of sight. No posts stand in the vehicle lanes or in a buildable yard.
void feeder(WorldData& w,const Cover& a,const Cover& b) {
    Yard line;
    const Vec3 v=normalize(Vec3{b.center.x-a.center.x,0,b.center.z-a.center.z});
    const Vec3 n=cross(up,v);
    auto mast=[&](const Cover& c) {
        const float h=c.half.y*2;
        const Vec3 tip{c.center.x,std::max(19.f,h+6.6f),c.center.z};
        line.transform=Mat4::fromBasis(n,up,v,tip);
        line.paint(steel*.69f,M::GalvanizedSteel);
        line.box({0,-.55f,0},{2.02f,.128f,.14f});
        const float depth=tip.y-h*.66f+.18f;
        for(float s:sides) {
            line.beam({s*1.01f,-depth,0},{s*.44f,-.5f,0},.142f,.123f);
            line.beam({s*1.01f,-depth,s*.078f},{-s*.44f,-.5f,s*.078f},.071f,.066f);
        }
        line.paint(cement);
        for(float s:{-1.6f,0.f,1.6f})
            line.cylinder({s,-.44f,0},{s,.03f,0},.19f,.142f,6);
        return tip;
    };
    const auto left=mast(a),rightTip=mast(b);
    line.transform=Mat4{};
    line.paint(ink,M::DarkMetal);
    for(float s:{-1.6f,0.f,1.6f})
        line.cable(left+n*s,rightTip+n*s,distance(left,rightTip)*.045f,.084f);
    chunk(w,line);
}

struct District {
    const Cover* hall{};
    std::vector<const Cover*> factories;

    District(WorldData& world,Arena arena) {
        if(arena==Arena::Jungle || arena==Arena::Desert || arena==Arena::Archipelago ||
           arena==Arena::Breadbasket || arena==Arena::Autumn || arena==Arena::Blossom ||
           arena==Arena::Giza || arena==Arena::Icebreaker || arena==Arena::Timberland) return;
        const auto& lots=coverFor(arena);
        const bool flooded=arena==Arena::Flooded;
        if(!flooded) railway(world,arena);
        float best=1e6f;
        for(const auto& c:lots) {
            if(arena>=Arena::Industrial && &c<lots.data()+(arena==Arena::Pripyat?9:8)) continue;
            if(c.kind!=CoverKind::Local || c.half.z<7.f || c.half.x<7.f) continue;
            const float dx=trackX(arena)-c.center.x-c.half.x;
            if(dx<2 || dx>24 || c.half.y*2-slab(arena,c)<6.55f) continue;
            const float cost=dx+std::abs(c.center.z)*.019f-c.half.z*.28f;
            if(!flooded && cost<best) { best=cost; hall=&c; }
        }
        // Cluster service buildings beside the tracks and outer freight
        // aprons. Elsewhere retain the location's distinctive local cover.
        for(const auto& c:lots) {
            if(arena>=Arena::Industrial && &c<lots.data()+(arena==Arena::Pripyat?9:8)) continue;
            if(c.kind!=CoverKind::Local || &c==hall || std::min(c.half.x,c.half.z)<7.f ||
               2*c.half.y-slab(arena,c)<5.4f) continue;
            const auto v=c.center;
            const bool byRail=std::abs(v.x-trackX(arena))<62;
            const bool quay=std::abs(bankAt(arena,v.z)-v.x*coasts[int(arena)].side)<106;
            const float density=flooded?0.f:arena==Arena::Industrial?(byRail?.58f:.27f):
                arena==Arena::Concrete?(byRail?.28f:.07f):
                byRail?.77f:quay?.72f:arena==Arena::Canyon?.055f:arena==Arena::Wind?.49f:.34f;
            if(unitFloat(hash32(int(v.x/78),int(v.z/93),int(arena)+55))<density)
                factories.push_back(&c);
        }
        yardPaths(world,arena,hall,factories);
        // Connect a mast to its nearest free neighbour, keeping room over
        // other roofs, high ground, starting grids and drill sites.
        std::vector<const Cover*> free=factories;
        const auto starts=deploymentSites(arena);
        const auto drills=drillSites(arena);
        while(!free.empty()) {
            const auto* a=free.back();
            free.pop_back();
            auto next=free.end();
            float limit=127.f;
            for(auto it=free.begin();it!=free.end();++it) {
                const auto* b=*it;
                const auto span=b->center-a->center;
                float len=length(span);
                if(len>=limit) continue;
                bool clear=true;
                for(int k=1;k<24 && clear;++k) {
                    const auto p=a->center+span*(float(k)/24.f);
                    if(groundHeight(arena,p)>9.f) clear=false;
                    auto near=[&](Vec3 pos,float dx,float dz) {
                        return std::abs(pos.x-p.x)<dx && std::abs(pos.z-p.z)<dz;
                    };
                    for(const auto& c:lots) if(&c!=a && &c!=b && near(c.center,c.half.x+5,c.half.z+5)) clear=false;
                    for(auto start:starts) if(near(start,58,58)) clear=false;
                    for(auto drill:drills) if(near(drill,13,13)) clear=false;
                }
                if(clear) { limit=len; next=it; }
            }
            if(next!=free.end()) {
                feeder(world,*a,**next);
                free.erase(next);
            }
        }
    }

    bool draw(Yard& site,Arena arena,const Cover& c,int id) const {
        if(&c==hall) station(site,arena,c);
        else if(std::find(factories.begin(),factories.end(),&c)!=factories.end())
            works(site,arena,c,id);
        else return false;
        return true;
    }
};
} // namespace district
