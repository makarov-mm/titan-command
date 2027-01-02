// The immutable lots already participate in routing, visibility and gunfire.
// Work in a local frame along the long axis, with the top of the plinth at Y=0.
namespace landmark {
using district::cement;
using district::oxide;
using district::faded;
using district::tar;
using district::zinc;

struct Site {
    Mat4 base;
    float x,z,h;
    int id;
};

// The hoops and X columns support an open, hollow cooling shell. The inner
// wall turns back under the rim so the throat stays dark from above.
void condenser(Yard& b,const Site& lot) {
    const auto [base,x,z,h,id]=lot;
    const float r=std::min(.82f*z,.71f*x);
    b.transform=base*Mat4::translation({r-x+.75f,0,0});
    b.paint(ink,M::ConcreteDark);
    b.cylinder({},up*(h*.22f),r*.78f,r*.67f,24);
    b.paint(cement*.72f,M::FacadeConcrete);
    b.cylinder({},up*.56f,r*1.04f,r*1.04f,24);
    for(int i=0;i<16;++i) {
        const float a=pi*i/8.f;
        for(float s:sides)
            b.rod(radial(a)*r,radial(a+.20f*s)*r*.92f+up*(h*.17f),.14f);
    }
    const Vec2 shell[]={{.95f,.15f},{.88f,.24f},{.74f,.46f},{.65f,.68f},
                        {.64f,.8f},{.678f,.94f},{.708f,1},{.65f,1},{.59f,.8f},{.67f,.17f}};
    b.transform=b.transform*Mat4::scale({r,h,r});
    b.paint((id%3?cement:steel)*1.25f,M::FacadeConcrete);
    b.lathe(shell,28);
    b.paint(oxide,M::FacadeBrick);
    b.cylinder(up*.897f,up*.957f,.670f,.695f,28,false);
    b.paint(tar,M::ConcreteDark);
    b.cylinder(up*.155f,up*.193f,.68f,.678f,28);
    b.transform=base;
    // The intake manifold is offset towards the unobstructed service lane.
    const float u=r*.88f;
    b.paint(oxide,M::FacadeBrick);
    b.box({u,h*.192f,-.2f*z},{x-r*.88f-.62f,h*.192f,z*.57f});
    b.paint(tar);
    b.box({u,h*.385f,-.2f*z},{x-r*.88f-.39f,.18f,z*.59f});
    for(float side:sides) {
        const float t=u+side*x*.17f;
        b.paint(faded,M::GalvanizedSteel);
        const float run=z*.67f+side*.47f;
        b.tube(std::array{Vec3{t,h*.4f,0},Vec3{t,h*.4f,z*.57f},Vec3{t,h*.4f-.8f,run},
                          Vec3{t,.7f,run},Vec3{t-.56f,.48f,run},Vec3{.75f-x,.48f,run}},.41f,9);
        b.paint(zinc);
        b.rod({t,h*.4f,z*.48f},{t,h*.4f,z*.5f},.56f,9);
    }
}

// Boiler batteries with a pair of flues, elevated steam main and catwalk.
void boiler(Yard& b,const Site& lot) {
    const auto [base,x,z,h,id]=lot;
    const float level=h*.48f;
    b.paint((id%2?oxide:cement)*.88f,M::FacadeBrick);
    b.box({0,level*.5f,z*.21f},{x*.88f,level*.5f,z*.6f});
    b.paint(tar);
    b.box({0,level,z*.21f},{x*.9f,.16f,z*.63f});
    for(float s:sides) {
        b.transform=base*yaw({0,0,z*(s>0?.81f:-.39f)},s>0?0:pi);
        const int panels=std::max(3,int(x*.56f));
        const float pitch=x*1.72f/panels;
        for(int i=0;i<panels;++i) {
            const float dx=(i+.5f-panels*.5f)*pitch;
            b.paint(cement*.68f,M::FacadeConcrete);
            b.box({dx-.5f*pitch,.5f*level,0},{.16f,level*.5f-.045f,.22f});
            b.paint(steel*.72f,M::WindowGlass);
            b.rect({dx,level*.6f,.027f},pitch*.35f,level*.24f);
            b.paint(tar);
            b.rect({dx,level*.55f,.041f},pitch*.35f,.078f);
        }
        const float ht=s>0?h:h*.86f;
        const float r=std::min(1.86f,z*.21f);
        b.transform=base*Mat4::translation({s*x*.54f,0,-z*.62f});
        b.paint(oxide,M::FacadeBrick);
        b.cylinder({},up*ht,r,r*.61f,16,false);
        for(float t:{.58f,.78f,.945f}) {
            b.paint(cement*1.41f,M::FacadeConcrete);
            b.cylinder(up*(t*ht),up*((t+.051f)*ht),r*(1.027f-.39f*t),r*(1.007f-.39f*t),16,false);
        }
        b.paint(ink,M::ConcreteDark);
        b.cylinder(up*(ht-.34f),up*ht,r*.67f,r*.66f,16);
        b.paint(steel*.6f,M::GalvanizedSteel);
        b.cylinder(up*(ht*.63f),up*(ht*.63f+.21f),r*1.22f,r*1.22f,16);
        b.use(M::SignalRed);
        b.box({.58f*r,ht+.08f,0},{.15f,.14f,.15f});
        b.transform=base;
        const float v=s*x*.54f;
        b.paint(zinc,M::GalvanizedSteel);
        b.tube(std::array{Vec3{v,level+.3f,-z*.54f},Vec3{v,level+.74f,z*.52f},
                          Vec3{v-.54f*s,level+.74f,z*.63f},Vec3{0,level+.74f,z*.63f}},.41f,8);
        b.paint(tar);
        for(float dz:{.07f,.47f})
            b.box({v,level+.37f,z*dz},{.78f,.19f,.12f});
    }
}

// Salvage pumps: recessed intake, braced gate, curved penstocks and a bank
// of dirty clerestory windows above a dark band of old high-water marks.
void pumpHouse(Yard& b,const Site& lot) {
    const auto [base,x,z,h,id]=lot;
    const float wall=.13f*z;
    const Vec3 coat=id%2?faded:navy;
    b.paint(steel*.81f,M::FacadeConcrete);
    b.box({0,.5f*h,-.38f*z},{.93f*x,.5f*h,.51f*z});
    for(int face=0;face<4;++face) {
        const float w=face%2?.51f*z:.93f*x,depth=face%2?.93f*x:.51f*z;
        b.transform=base*yaw({0,0,-.38f*z},face*pi*.5f)*Mat4::translation({0,0,depth});
        b.paint(ink,M::WindowGlass);
        b.rect({0,h*.71f,.027f},w-.41f,h*.153f);
        b.paint(coat);
        b.rect({0,h*.51f,.044f},w,h*.041f);
        b.paint(tar,M::Concrete);
        b.rect({0,h*.10f,.046f},w,h*.10f);
        b.paint(cement,M::FacadeConcrete);
        for(float u=.52f-w;u<w;u+=2.75f) b.box({u,h*.71f,.12f},{.10f,h*.16f,.14f});
    }
    b.transform=base;
    b.paint(coat);
    b.box({0,h-.05f,-.38f*z},{.957f*x,.15f,.56f*z});
    for(float s:sides) {
        b.paint(ink,M::ConcreteDark);
        const float u=s*x*.49f;
        b.box({u,.051f,z*.55f},{x*.38f,.06f,z*.38f});
        b.paint({.032f,.13f,.132f},M::WindowGlass);
        b.box({u,.114f,z*.55f},{x*.342f,.034f,z*.369f});
        b.paint(zinc,M::GalvanizedSteel);
        b.tube(std::array{Vec3{u,.40f*h,wall-.35f},Vec3{u,.40f*h,z*.56f},
                          Vec3{u,.32f*h,z*.69f},Vec3{u,.13f,z*.69f}},.76f,12);
        b.paint(oxide);
        for(float d:{.24f,.46f}) b.rod({u,.4f*h,z*d},{u,.4f*h,z*d+.22f},.92f,12);
        b.paint(steel,M::GalvanizedSteel);
        b.box({u,h+.27f,-.47f*z},{.26f*x,.23f,.27f*z});
        b.paint(ink);
        for(int i=-2;i<=2;++i)
            b.box({u+.088f*x*i,h+.509f,-.47f*z},{.029f*x,.03f,.25f*z});
    }
    for(float s:{-.91f,0.f,.91f}) {
        b.paint(cement,M::FacadeConcrete);
        b.box({s*x,.187f*h,z*.53f},{.55f,.187f*h,.418f*z});
        b.paint(oxide);
        b.box({s*x,.394f*h,z*.78f},{.31f,.205f*h,.31f});
    }
    b.paint(oxide*1.72f);
    b.box({0,.592f*h,.78f*z},{.96f*x,.42f,.43f});
    b.paint(enamel*.83f);
    b.hatching({0,.592f*h,.78f*z+.455f},x*1.84f,.64f,int(x));
    b.paint(tar);
    b.box({0,.649f*h,.78f*z},{x*.25f,.19f,.65f});
}

// Round straw rolls bundled in two dark ties on the field side of a barn.
void bale(Yard& b,Vec3 p) {
    b.paint({.59f,.344f,.091f},M::Concrete);
    b.cylinder(p-right*1.08f,p+right*1.08f,.96f,.96f,11);
    for(float side:sides) {
        b.paint({.33f,.175f,.063f},M::Concrete);
        b.rod(p+right*(.56f*side),p+right*(.66f*side),.993f,11);
        b.paint({.46f,.249f,.055f},M::Concrete);
        b.cylinder(p+right*(1.08f*side),p+right*(1.1f*side),.57f,.55f,11);
    }
}

void barn(Yard& b,const Site& lot,bool tropical) {
    const auto [base,x,z,h,id]=lot;
    const Vec3 roof=tropical?faded:id%3?oxide*1.43f:steel*.77f;
    const Vec3 wall=tropical?cement*1.42f:id%2?cement:oxide;
    const float w=.84f*x,d=.61f*z,eave=h*.59f,offset=-z*.24f;
    const auto shedBase=base*Mat4::translation({0,0,offset});
    b.transform=shedBase;
    b.paint(wall,M::FacadeBrick);
    b.box({0,eave*.5f,0},{w,eave*.5f,d});
    for(float side:sides) {
        b.transform=shedBase*yaw({},side>0?0:pi);
        b.paint(roof);
        b.quad({-w-.29f,eave-.15f,d+.22f},{w+.29f,eave-.15f,d+.22f},
               {w+.29f,h,0},{-w-.29f,h,0});
        b.paint(tar);
        b.rod({-w-.23f,eave-.23f,d+.23f},{w+.23f,eave-.23f,d+.23f},.12f);
        const int n=std::max(5,int(w));
        b.paint(roof*1.42f);
        for(int i=1;i<n;++i) {
            const float dx=w*(2.f*i/n-1.f);
            b.rod({dx,eave-.14f,d+.22f},{dx,h,0},.072f,4);
        }
        // Sliding doors in whitewashed timber frames.
        const float u=.33f*w;
        b.paint(tar);
        b.box({u,eave*.424f,d+.04f},{w*.327f,eave*.424f,.097f});
        for(float s:sides) {
            const float t=u+s*.142f*w;
            b.paint(wall*.78f,M::FacadeBrick);
            b.rect({t,eave*.389f,d+.174f},.137f*w,eave*.389f);
            b.paint(enamel*.67f);
            b.beam({t-.134f*w,.2f,d+.21f},{t+.134f*w,.763f*eave,d+.21f},.085f,.073f);
            b.box({u+.293f*w*s,eave*.399f,d+.23f},{.104f,.4f*eave,.108f});
        }
        b.box({u,eave*.817f,d+.25f},{w*.36f,.134f,.119f});
        for(float a:{-.73f,-.41f}) {
            b.paint(ink,M::WindowGlass);
            b.rect({w*a,eave*.64f,d+.074f},.117f*w,.154f*eave);
            b.paint(enamel*.64f);
            b.rect({w*a,eave*.64f,d+.111f},.064f,.15f*eave);
        }
        b.transform=b.transform*yaw({w,0,0},.5f*pi);
        b.paint(wall*.95f,M::FacadeBrick);
        const auto k=b.vertex({-d,eave,0},out,{});
        b.vertex({d,eave,0},out,{2*d,0});
        b.vertex({0,h,0},out,{d,h-eave});
        b.triangle(k,k+1,k+2);
        b.paint(tar);
        b.rect({0,eave+.21f,.081f},.151f*d,.157f*(h-eave));
        b.paint(enamel*.72f);
        for(float s:sides) b.beam({s*d,eave,.152f+s*.017f},{0,h,.152f+s*.017f},.114f,.126f);
    }
    b.transform=base;
    if(!tropical) {
        for(int i=0;i<3;++i) bale(b,{.31f-x*.67f+2.25f*i,.91f,z*.69f});
        bale(b,{1.44f-x*.67f,2.89f,z*.69f});
    } else {
        for(float s:sides) {
            b.paint(oxide);
            b.rod({s*.78f*x,0,.61f*z},{s*.78f*x,eave*.81f,.61f*z},.13f);
        }
        b.paint(roof*1.52f);
        b.box({0,eave*.801f,.48f*z},{.81f*x,.108f,.191f*z});
    }
}

void elevator(Yard& b,const Site& lot) {
    const auto [base,x,z,h,id]=lot;
    const auto coat=id%2?faded:oxide;
    const int count=x>12?3:2;
    const float pitch=1.84f*x/count;
    const float r=std::min(pitch*.426f,.49f*z);
    for(int i=0;i<count;++i) {
        const float u=(i+.5f-.5f*count)*pitch;
        const Vec3 foot{u,0,-.28f*z};
        b.paint(i%2?zinc:cement,M::GalvanizedSteel);
        b.cylinder(foot,foot+up*(.79f*h),r,r,16);
        b.paint(coat);
        b.cylinder(foot+up*(.79f*h),foot+up*(.93f*h),r+.15f,.47f,16);
        for(float v:{.12f,.34f,.56f,.76f}) {
            b.paint(steel*.52f);
            b.rod(foot+up*(h*v),foot+up*(h*v+.15f),r+.081f,16);
        }
        b.paint(tar);
        b.rod(foot+up*(h*.92f),foot+up*h,.29f,8);
    }
    b.paint(coat);
    b.box({0,h-.19f,-.28f*z},{.93f*x,.19f,.56f});
    b.box({x*.88f,h*.48f,-.28f*z},{.51f,.48f*h,.72f});
    b.paint(cement,M::FacadeConcrete);
    b.box({.26f*x,.16f*h,.613f*z},{x*.58f,h*.16f,.234f*z});
    b.paint(coat);
    b.box({.26f*x,.324f*h,.613f*z},{x*.617f,.13f,.256f*z});
    b.paint(ink);
    for(float dx:{0.f,.44f}) b.rect({dx*x,.126f*h,.847f*z+.053f},x*.135f,.126f*h);
    for(float s:sides) bale(b,{-.60f*x+1.14f*s,.9f,.56f*z});
}

void garage(Yard& b,const Site& lot,bool office) {
    const auto [base,x,z,h,id]=lot;
    const int decks=std::max(2,int(h/3.5f));
    const auto pitch=h/decks;
    const auto accent=id%2?faded:oxide*1.23f;
    b.paint(ink,M::ConcreteDark);
    b.box({0,.5f*h,0},{x-1.21f,.5f*h,z-1.21f});
    for(int face=0;face<4;++face) {
        const float w=(face%2?z:x)-.59f,d=(face%2?x:z)-.59f;
        b.transform=base*yaw({},face*.5f*pi)*Mat4::translation({0,0,d});
        const int n=std::max(4,int(.46f*w));
        const float span=2*w/n;
        for(int i=0;i<=n;++i) {
            const float u=span*i-w;
            b.paint(office?zinc:cement*.87f,M::FacadeConcrete);
            b.box({u,.5f*h,0},{.17f,.5f*h-(face%2?.025f:0.f),.21f});
            if(!office || i==n) continue;
            for(int j=0;j<decks;++j) {
                b.paint(steel*.72f,M::WindowGlass);
                b.rect({u+.5f*span,(j+.51f)*pitch,-.08f},.498f*span,pitch*.45f);
                b.paint(zinc);
                b.rect({u+.5f*span,(j+.51f)*pitch,-.042f},.065f,pitch*.44f);
            }
        }
        for(int j=1;j<=decks;++j) {
            b.paint(j==decks?accent:cement,M::FacadeConcrete);
            b.box({0,j*pitch-.32f,.11f},{w+(face%2?-.245f:.19f),.302f,.35f});
            b.paint(tar);
            b.rect({0,j*pitch-.55f,.49f},w,.049f);
        }
        if(face%2) continue;
        b.paint(accent);
        b.box({.64f*w,.48f*h,.22f},{1.68f,.48f*h+.04f,.31f});
        b.paint(enamel);
        b.label(office?serial(id%100):"P",{.64f*w,h-2.57f,.563f},2.07f,.653f);
    }
    b.transform=base;
    b.paint(tar,M::Concrete);
    b.box({0,h-.29f,0},{x-.36f,.146f,z-.36f});
    if(!office) {
        b.transform=base*Mat4::fromBasis(right,-out,up,{0,h-.126f,0});
        b.paint(cement);
        for(float u=1.71f-x;u<x-1;u+=3.8f)
            for(float s:sides) b.rect({u,s*(z-3.51f),0},.074f,2.71f);
        b.transform=base*yaw({0,h-.141f,z-3.51f},pi*.5f);
        district::wreck(b,{},id);
    } else {
        b.paint(zinc,M::GalvanizedSteel);
        for(float s:sides) {
            b.box({x*.47f*s,h+.34f,0},{1.62f,.5f,2.71f});
            b.paint(ink);
            for(int k=-2;k<=2;++k) b.box({x*.47f*s,h+.86f,k*.97f},{1.51f,.03f,.25f});
            b.paint(zinc,M::GalvanizedSteel);
        }
    }
}

// A crooked, low fork and broad, uneven fans of blossom distinguish
// cherry trees from the tight crowns on the neighbouring evergreen slopes.
void cherryTree(Yard& b,Vec3 root,float h,float spread,Rng& rng) {
    const auto first=b.mesh.vertices.size();
    const float spin=rng.range(0,2*pi);
    const auto lean=radial(spin)*(.24f*spread);
    const Vec3 bark{.102f,.046f,.039f};
    const auto elbow=root+up*(.23f*h)+lean;
    const auto fork=root+up*(.44f*h)+lean*.36f;
    const float thick=std::min(.47f,.102f*spread);
    b.paint(bark,M::Bark);
    b.cylinder(root,elbow,thick,thick*.81f,7,false);
    b.cylinder(elbow,fork,thick*.89f,thick*.71f,7,false);
    const auto hue=lerp(Vec3{.71f,.204f,.302f},Vec3{1.f,.686f,.73f},rng.unit());
    const Vec3 tips{1.f,.85f,.88f};
    for(int i=0;i<4;i++) {
        const auto axis=radial(spin+i*2.39f);
        const float reach=spread*(i? rng.range(.69f,1.12f):.29f);
        const auto knee=lerp(elbow,fork,i?rng.range(.36f,.81f):1.f);
        const auto mid=knee+axis*(reach*.81f)+up*(h*.135f);
        const auto end=root+axis*reach+up*(h*(i?rng.range(.55f,.81f):.9f));
        b.paint(bark*.74f,M::Concrete);
        b.cylinder(knee,mid,thick*.54f,thick*.32f,5,false);
        b.cylinder(mid,end,thick*.36f,.046f,5,false);
        const auto edge=mid+cross(axis,up)*(spread*.5f)+up*(.12f*h);
        b.cylinder(mid,edge,thick*.26f,.047f,4,false);
        const float r=spread*rng.range(.61f,.81f);
        leafCrown(b,end,r,rng,20,lerp(hue,tips,i?.08f:.34f),tips);
        if(i) leafCrown(b,edge,r*.61f,rng,9,hue*.87f,tips);
        if(i<2) b.blossoms.push_back(transformPoint(b.transform,end));
    }
    b.wind(first,root,h,.9f);
}

void copse(Yard& b,Arena arena,const Cover& c,Rng& rng) {
    const bool palms=arena==Arena::Archipelago || arena==Arena::Giza;
    const bool autumn=arena==Arena::Autumn;
    const bool cherry=arena==Arena::Blossom;
    const Vec3 stone=palms?Vec3{.31f,.293f,.221f}:Vec3{.147f,.129f,.092f};
    const auto point=[&](float u,float v) {
        return onGround(arena,c.center+Vec3{u*c.half.x,0,v*c.half.z});
    };
    for(int i=0;i<16;++i) {
        const auto v=radial(2*pi*i/16);
        const auto p=point(v.x*rng.range(.51f,.72f),v.z*rng.range(.52f,.75f));
        const auto r=rng.range(.17f,.31f)*std::min(c.half.x,c.half.z);
        const float height=r*rng.range(.65f,1.56f);
        const auto tint=stone*rng.range(.67f,1.36f);
        Rng boulder(hash32(int(p.x),int(p.z),473));
        stoneBlock(b,p,r*1.14f,height,tint,boulder);
        if(i%2==0) {
            const auto base=point(v.x*.83f,v.z*.83f)-up*.14f;
            const auto shade=autumn?Vec3{.33f,.134f,.024f}:palms?fern:Vec3{.082f,.153f,.043f};
            shrub(b,base,std::min(2.28f,r*.84f),shade,boulder);
        }
        if(palms) fronds(b,p+up*.84f,r*.77f,7,3,rng);
    }
    const int count=std::clamp(int(c.half.x*c.half.z*.066f),7,14);
    for(int i=0;i<count;++i) {
        const float span=.78f*std::sqrt(float(i)/count);
        const auto dir=radial(2.4f*i+rng.range(-.17f,.17f));
        const auto root=point(dir.x*span,dir.z*span)-up*.31f;
        const float hi=(2*c.half.y-root.y)*(i?rng.range(.54f,.98f):1.f);
        if(palms) {
            palm(b,root,.88f*hi,rng,true);
            if(!(i%3)) canopy(b,root+up*2.7f,3.8f,rng,35);
            continue;
        }
        const float r=std::min(hi*.32f,rng.range(2.4f,3.96f));
        if(arena==Arena::Timberland || (i && rng.chance(.18f))) {
            spruce(b,root,hi,r,rng,false);
            continue;
        }
        if(cherry) {
            cherryTree(b,root,hi,r,rng);
            continue;
        }
        const auto first=b.mesh.vertices.size();
        const bool silver=rng.chance(.44f);
        const Vec3 bark=silver?cement*1.45f:oxide*.54f;
        const Vec3 fork=root+up*(hi*.47f);
        b.paint(bark,M::Bark);
        b.cylinder(root,fork,.27f,.17f,6);
        if(silver) {
            b.paint(tar,M::ConcreteDark);
            for(float v:{.32f,.61f,.84f}) {
                const auto p=lerp(root,fork,v);
                b.rod(p,p+up*.14f,.284f-.096f*v);
            }
        }
        constexpr Vec3 leaves[]={{.73f,.311f,.038f},{.48f,.093f,.031f},
                                 {.75f,.489f,.073f},{.34f,.207f,.043f},{.27f,.261f,.063f}};
        const Vec3 tint=autumn?leaves[rng.index(5)]:lerp(forest,fern,rng.range(.2f,.81f));
        for(int k=0;k<3;++k) {
            const auto tip=root+radial(i+2.1f*k)*(r*.56f)+up*(hi-r*(.66f+.44f*k));
            b.paint(bark*.68f,M::Bark);
            b.cylinder(fork,tip,.151f,.056f,5,false);
            leafCrown(b,tip,r*.82f,rng,24,tint*rng.range(.81f,1.16f),
                      autumn?ochre:fern);
        }
        b.wind(first,root,hi);
    }
}

void lightStation(Yard& b,const Site& lot,Rng& rng) {
    const auto [base,x,z,h,id]=lot;
    const float r=std::min(x*.33f,z*.46f);
    const auto paint=id%2?rust:navy;
    const auto foot=Vec3{-.42f*x,0,-.17f*z};
    b.paint(cement*1.63f,M::FacadeConcrete);
    b.cylinder(foot,foot+up*(h*.73f),r,r*.59f,16);
    b.paint(paint);
    for(float t:{.24f,.52f})
        b.cylinder(foot+up*(h*t),foot+up*(h*(t+.111f)),r*(1.013f-.562f*t),r*(.951f-.562f*t),16,false);
    b.paint(ink);
    b.cylinder(foot+up*(h*.72f),foot+up*(h*.755f),r*.87f,r*.88f,16);
    b.cylinder(foot+up*(h*.89f),foot+up*h,r*.63f,.21f,16);
    b.use(M::LampWarm);
    b.cylinder(foot+up*(h*.755f),foot+up*(h*.89f),r*.49f,r*.49f,12);
    b.paint(tar);
    for(int i=0;i<8;++i) {
        const auto dir=radial(i*pi*.25f);
        const auto p=foot+dir*(r*.5f);
        b.rod(p+up*(h*.75f),p+up*(h*.89f),.078f);
        b.rod(p+dir*(r*.34f)+up*(h*.79f),p+dir*(r*.34f)+up*(h*.75f),.056f);
    }
    b.rod(foot+up*(h*.79f),foot+up*(h*.801f),r*.859f,16);
    b.paint(cement*1.38f,M::FacadeConcrete);
    b.box({x*.347f,h*.168f,-.21f*z},{.42f*x,.168f*h,.56f*z});
    b.paint(paint);
    b.box({x*.347f,h*.34f,-.21f*z},{.455f*x,.139f,.581f*z});
    b.paint(ink,M::WindowGlass);
    for(float u:{.14f,.56f}) b.rect({u*x,h*.188f,.35f*z+.06f},.12f*x,.08f*h);
    palm(b,{x*.61f,0,.54f*z},.59f*h,rng,true);
    fronds(b,{-x*.53f,.73f,z*.61f},2.87f,11,4,rng);
}
#include "regional.inc"
} // namespace landmark

void localLandmark(WorldData& world,Yard& b,Arena arena,const Cover& c,int id) {
    Rng rng(hash32(id,int(arena),65237));
    const auto floor=district::slab(arena,c);
    const float height=2*c.half.y-floor;
    if(arena>=Arena::Blossom) {
        landmark::regional(world,b,arena,c,id,rng,floor,height);
        return;
    }
    const bool rural=arena==Arena::Autumn || arena==Arena::Breadbasket;
    const bool island=arena==Arena::Archipelago;
    const bool landmarkLot=id<=8;
    const float chance=arena==Arena::Autumn?.79f:island?.72f:rural?.18f:.12f;
    if(height<5 || (landmarkLot?arena==Arena::Autumn:rng.chance(chance))) {
        landmark::copse(b,arena,c,rng);
        return;
    }
    const auto base=yaw({c.center.x,floor,c.center.z},(c.half.x>=c.half.z?0.f:.5f)*pi+rng.index(2)*pi);
    const landmark::Site site{base,std::max(c.half.x,c.half.z),std::min(c.half.x,c.half.z),height,id};
    b.transform=base;
    b.paint(rural?Vec3{.26f,.173f,.065f}:district::cement*.61f,M::FacadeConcrete);
    b.box({0,-floor*.5f,0},{site.x,floor*.5f,site.z});
    if(arena==Arena::Industrial) {
        if(landmarkLot || rng.chance(.41f)) landmark::condenser(b,site);
        else landmark::boiler(b,site);
    } else if(arena==Arena::Flooded) {
        if(landmarkLot || rng.chance(.49f)) landmark::pumpHouse(b,site);
        else landmark::garage(b,site,false);
    } else if(arena==Arena::Concrete) landmark::garage(b,site,rng.chance(.46f));
    else if(rural) {
        if(rng.chance(.56f)) landmark::barn(b,site,false);
        else landmark::elevator(b,site);
    } else if(landmarkLot || rng.chance(.25f)) landmark::lightStation(b,site,rng);
    else landmark::barn(b,site,true);
}

// Alternate compact stands and open rock along the skyline. A low
// branch leans over the face without obscuring units in the pass.
void ridgeGrowth(Yard& b,Arena arena,Vec3 crest,Vec3 axis,Rng& rng) {
    const auto foot=crest-up*.64f;
    if(arena==Arena::Timberland || rng.chance(.29f)) {
        const float h=rng.range(5.2f,13.4f);
        spruce(b,foot,h,h*rng.range(.19f,.32f),rng,false);
        if(h>9.f && rng.chance(.46f))
            spruce(b,foot+axis*1.94f-up*.58f,h*.52f,h*.161f,rng,false);
        return;
    }
    const float h=rng.range(5.2f,9.3f);
    landmark::cherryTree(b,foot,h,h*.41f,rng);
}

// Small colonies grow on the sheltered sides of rock and between
// outcrops. Keep a margin around roads and edits to the landscape.
void vergeGrowth(WorldData& w,Ground ground) {
    const Arena arena=ground.arena;
    const bool wet=arena==Arena::Flooded;
    const bool crop=arena==Arena::Breadbasket;
    const bool fall=arena==Arena::Autumn;
    const bool dry=arena==Arena::Canyon || arena==Arena::Desert || arena==Arena::Giza;
    const bool cold=arena==Arena::Icebreaker || arena==Arena::Polar;
    const bool paved=arena==Arena::Concrete || arena==Arena::Industrial || arena==Arena::Pier;
    const bool woods=arena==Arena::Blossom || arena==Arena::Timberland || fall || arena==Arena::Pripyat;
    const float step=wet?5.f:woods || crop?10.f:16.f;
    const Vec3 tips=fall?Vec3{.53f,.226f,.034f}:crop?Vec3{.67f,.438f,.116f}:
                    cold?Vec3{.33f,.277f,.16f}:dry?Vec3{.43f,.265f,.075f}:fern;
    const auto clear=[&](Vec3 p) {
        constexpr Vec3 margin{2.8f,0,2.8f};
        return !touchesRoad(arena,p,margin) && !displacedScenery(ground,p,margin);
    };
    for(int row=-5;row<5;++row) for(int col=-5;col<5;++col) {
        Yard b;
        Rng rng(hash32(row,col,3917+int(arena)));
        const Vec3 origin{120.f*col,0,120.f*row};
        auto patch=[&](Vec3 p,float size,bool shelter) {
            const bool reeds=wet && !shelter, grain=crop && !shelter;
            const auto hue=lerp(forest,tips,rng.range(dry || cold?.62f:.34f,1.f));
            const int count=reeds?18:grain?14:shelter?12:8;
            for(int j=0;j<count;++j) {
                const auto axis=radial(j*2.39f);
                const auto foot=onGround(ground,p+axis*rng.range(.05f,reeds || grain?2.16f:1.04f))-up*.09f;
                const auto half=cross(up,axis)*rng.range(.12f,.25f);
                const auto head=foot+(up+axis*rng.range(.22f,.81f))*size*rng.range(.68f,1.23f);
                bladeMesh(b,foot,head,half,hue*rng.range(.94f,1.46f));
                if((reeds || grain) && j%4==0) {
                    const auto k=b.mesh.vertices.size();
                    const auto tip=foot+up*(size*1.35f)+axis*.28f;
                    b.paint(hue*.86f,M::Grass);
                    b.quad(foot-half*.28f,foot+half*.28f,tip+half*.18f,tip-half*.18f);
                    const auto seed=reeds?Vec3{.175f,.067f,.024f}:Vec3{.8f,.55f,.15f};
                    spray(b,tip,up*(size*.27f)+axis*.1f,half*.61f,up,seed,M::Grass);
                    b.wind(k,foot,size*1.6f,1.34f);
                }
            }
            if(shelter && !cold && rng.chance(.69f)) {
                const auto tint=dry?Vec3{.19f,.17f,.057f}:hue;
                const float radius=rng.range(1.11f,1.95f);
                shrub(b,onGround(ground,p)-up*.09f,radius,tint,rng);
            }
        };
        // Barren ice and urban paving stay open. Only rock pockets on the
        // landward side support small tufts of dry sedge or hardy weeds.
        for(const auto& rock:cliffsFor(ground)) {
            const auto local=rock.center-origin;
            if(local.x<0 || local.x>=120 || local.z<0 || local.z>=120) continue;
            for(int n=0;n<3;++n) {
                auto p=rock.center+radial(n*2.4f+rng.range(-.7f,.7f))*(rock.half.x*1.12f);
                p.y=0;
                if(!clear(p) || waterDepth(ground,p)>-3.f) continue;
                patch(p,rng.range(.97f,1.46f)*(cold?.81f:1.f),true);
            }
        }
        if(!cold && !paved) for(float u=0;u<120;u+=step) for(float v=0;v<120;v+=step) {
            const auto p=origin+Vec3{u+rng.range(0,step),0,v+rng.range(0,step)};
            if(!clear(p)) continue;
            const auto bank=waterDepth(ground,p);
            if(bank>(wet?1.14f:-2.6f) || (wet && bank<-3.7f)) continue;
            if(crop && std::abs(std::remainder(p.x-130.f,100.f))>3.f &&
                       std::abs(std::remainder(p.z-36.f,80.f))>3.f) continue;
            if(!wet && !crop && !rng.chance(dry?.12f:woods?.36f:.25f)) continue;
            const auto growth=fbm(p.x*.028f,p.z*.033f,2,465);
            patch(p,rng.range(.78f,1.19f)*(wet?1.65f:crop?1.14f:1.f),!wet && !crop && growth>.12f);
        }
        chunk(w,b,!wet && !crop);
    }
}
