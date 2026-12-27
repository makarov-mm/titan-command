// Keep tall scenery outside the camera overhang. The ruins use the same
// terrain-adjusted bounds as the simulation.
constexpr Vec3 sandstone{.95f,.56f,.23f}, limestone{.43f,.39f,.27f};
constexpr Vec3 fern{.13f,.46f,.047f}, forest{.034f,.19f,.057f};

Vec3 radial(float a) { return {std::cos(a),0,std::sin(a)}; }

// Bent blades with a folded midrib. Give the underside its own darker face
// so the silhouette survives back-face culling from below the canopy.
void fronds(Yard& b,Vec3 crown,float radius,int count,int segments,Rng& rng) {
    const float spin=rng.range(0,2*pi);
    for (int i=0;i<count;++i) {
        const Vec3 dir=radial(spin+2.4f*i);
        const Vec3 across=cross(dir,up);
        const float reach=radius*rng.range(.69f,1.1f);
        const float lift=rng.range(.54f,1.22f);
        const float drop=rng.range(.63f,1.18f);
        const Vec3 hue=lerp(forest,fern,rng.unit());
        const Vec3 tint=hue*rng.range(.78f,1.45f);
        Vec3 prev=crown, edges[2]{crown-across*.015f,crown+across*.015f};
        for (int j=1;j<=segments;++j) {
            const float t=float(j)/segments;
            const Vec3 p=crown+(dir*t+up*(lift*t-drop*t*t))*reach;
            const float width=reach*(j==segments?.008f:.135f*std::sin(pi*t));
            for (int k=0;k<2;++k) {
                const Vec3 e=p+(across*sides[k]+dir*.42f-up*.48f)*width;
                const Vec3 a=k?p:prev, c=k?prev:p;
                const Vec3 l=k?edges[k]:e, r=k?e:edges[k];
                b.paint(tint*(.68f+.48f*t),M::Concrete);
                b.quad(a,c,l,r);
                b.paint(tint*.55f,M::Concrete);
                b.quad(r,l,c,a);
                edges[k]=e;
            }
            prev=p;
        }
    }
}

void palm(Yard& b,Vec3 p,float height,Rng& rng,bool detail) {
    const Vec3 lean=radial(rng.range(0,2*pi))*height*rng.range(.08f,.32f);
    Vec3 last=p;
    for (int i=1;i<=6;++i) {
        const float t=i/6.f;
        const Vec3 next=p+up*(height*t)+lean*(t*(2-t));
        const float radius=height*(.024f-.012f*t);
        b.paint({.29f,.19f,.095f},M::Concrete);
        b.cylinder(last,next,radius*1.24f,radius,6,false);
        last=next;
    }
    fronds(b,last,height*.51f,13,detail?7:4,rng);
}

void ruin(Yard& b,Arena arena,Vec3 h,int id,bool detail) {
    const bool jungle=arena==Arena::Jungle;
    const auto base=b.transform;
    const float top=2*h.y;
    const Vec3 stone=(jungle?limestone:sandstone)*(.8f+.1f*(id%3));
    b.paint(stone*.52f,M::Concrete);
    b.box({0,h.y,0},{h.x-.48f,h.y-.08f,h.z-.48f});
    // Projecting foundations, inset courses and a shadow line below the coping.
    for (int i=0;i<3;++i) {
        const float y=i==0?.58f:i==1?top-1.42f:top-.49f;
        const float trim=i==1?.24f:0.f;
        b.paint(i==1?stone*.65f:stone,M::Concrete);
        b.beveledBox({0,y,0},{h.x-trim,i==0?.58f:.49f,h.z-trim},.15f);
    }
    for (int face=0;face<4;++face) {
        b.transform=base*yaw({},face*pi*.5f)*Mat4::translation({0,0,face%2?h.x:h.z});
        const float span=face%2?h.z:h.x;
        Rng rng(id*519+face);
        const int rows=int((top-3)/1.3f);
        const float step=(top-3)/rows;
        if (detail) {
            for (int row=0;row<rows;++row) {
                for (float x=.4f-span;x<span-.5f;) {
                    float end=std::min(span-.4f,x+rng.range(2.2f,4.8f));
                    if (span-end<1.6f) end=span-.4f;
                    b.paint(stone*rng.range(.63f,1.05f),M::Concrete);
                    b.box({(x+end)*.5f,1.12f+step*(row+.5f),-.38f},
                          {(end-x)*.5f-.031f,step*.5f-.034f,rng.range(.13f,.24f)});
                    x=end;
                }
            }
        } else {
            b.paint(stone*.82f,M::Concrete);
            b.box({0,h.y-.4f,-.37f},{span-.4f,h.y-1.48f,.19f});
        }
        // Fluted gateways in the forest and engaged columns in the desert.
        const int columns=int(span/2.5f);
        for (int i=0;i<=columns;++i) {
            const float x=lerp(1.f-span,span-1.f,float(i)/columns);
            b.paint(stone*.95f,M::Concrete);
            if (jungle) b.box({x,h.y-.4f,-.4f},{.58f,h.y-1.5f,.4f});
            else b.cylinder({x,1,-.72f},{x,top-1.85f,-.72f},.72f,.55f,10);
            b.paint(stone*1.14f,M::Concrete);
            for (float y:{1.45f,top-2.24f})
                b.box({x,y,-.4f},{.81f,.36f,.4f});
        }
        Rng rubble(419*id+face);
        for (int i=0;i<9;++i) {
            const float x=rubble.range(-span,span);
            const float radius=rubble.range(.28f,1.1f);
            Vec3 foot{x,-.2f,rubble.range(.25f,1.25f)};
            foot.y+=groundHeight(arena,transformPoint(b.transform,foot));
            b.paint(stone*rubble.range(.56f,1.f),M::Concrete);
            b.cylinder(foot,foot+Vec3{.17f,radius,.06f},radius,radius*.61f,6);
            if (jungle && i%2==0) fronds(b,foot,2.1f+radius,9,detail?4:2,rubble);
        }
        if (!jungle) continue;
        if (detail) {
            // Low grasses along the foot of the wall leave firing lanes open.
            Rng grass(803*id+face);
            for (float x=-span;x<span;x+=.74f) {
                const float depth=grass.range(.9f,3.8f);
                for (int blade=0;blade<8;++blade) {
                    Vec3 root{x+grass.range(-.42f,.42f),0,depth+grass.range(-.38f,.38f)};
                    root.y=groundHeight(arena,transformPoint(b.transform,root));
                    const Vec3 lean=radial(2.4f*blade);
                    const Vec3 tip=root+up*grass.range(.36f,1.24f)+lean*.48f;
                    const Vec3 half=cross(up,lean)*.13f;
                    const Vec3 n=normalize(up-lean);
                    b.paint(forest,M::Concrete);
                    auto a=b.vertex(root-half,n,{});
                    b.vertex(root+half,n,{});
                    b.paint(fern*grass.range(.66f,1.48f),M::Concrete);
                    b.vertex(tip,n,{});
                    b.triangle(a,a+1,a+2);
                    b.triangle(a+2,a+1,a);
                }
            }
        }
        Rng vines(161*id+face);
        for (float x=1-span;x<span-1;x+=vines.range(1,4)) {
            const float len=vines.range(1.5f,top*.59f);
            const Vec3 tint=lerp(fern,forest,vines.unit());
            b.paint(tint*.72f,M::Concrete);
            b.cylinder({x,top-len,.11f},{x,top,.11f},.045f,.21f,4);
            for (float y=0;y<len;y+=.56f) {
                const float width=.65f*(1.25f-y/len);
                const Vec3 stem{x,top-y,.11f};
                const Vec3 reach{std::cos(y*6)*width,-.75f*width,.54f*width};
                b.paint(tint*(1.55f-.9f*y/len),M::Concrete);
                b.quad(stem,stem+reach*.4f-up*.42f,stem+reach,stem+reach*.61f+up*.21f);
                b.quad(stem,stem+reach*.61f+up*.21f,stem+reach,stem+reach*.4f-up*.42f);
            }
        }
    }
    b.transform=base;
    Rng plants(2443+id);
    if (jungle) {
        for (int i=0;i<2+id%4;++i) {
            const Vec3 foot{h.x*plants.range(-.86f,.86f),top-.3f,h.z*plants.range(-.86f,.86f)};
            palm(b,foot,plants.range(7,18),plants,detail);
        }
        for (int i=0;i<(detail?24:12);++i) {
            Vec3 p{plants.range(-h.x,h.x),top-.2f,plants.range(-h.z,h.z)};
            fronds(b,p,plants.range(2.8f,6.2f),7,detail?3:2,plants);
        }
    } else {
        // A broken parapet and scattered blocks vary each roofline.
        for (int i=0;i<13;++i) {
            const float x=plants.range(1.7f-h.x,h.x-1.7f);
            const float z=plants.range(1.4f-h.z,h.z-1.4f);
            b.transform=base*yaw({x,top,z},plants.range(-.48f,.48f));
            b.paint(stone*plants.range(.61f,1.12f),M::Concrete);
            const float height=plants.range(.18f,.61f);
            b.beveledBox({0,height-.1f,0},{1.35f,height,.81f},.12f);
        }
    }
}

float terrainHeight(float x,float z,bool jungle) {
    const float distance=std::max(std::abs(x),std::abs(z))-kLimit;
    if (distance<=0) return groundHeight(jungle?Arena::Jungle:Arena::Desert,{x,0,z});
    const float scale=smoothstep(0.f,80.f,distance);
    if (jungle) return scale*(8+13*fbm(x*.028f,z*.028f,3,378));
    const float wave=.044f*x+.067f*z+2.4f*fbm(x/91,z/108,3,835);
    const float crest=1-std::abs(std::sin(wave*.5f));
    return scale*(5+19*crest+14*fbm(x/127,z/112,3,751));
}

// Short clumps break up grass on the brows without hiding a foot or a target.
void hillGrass(WorldData& w,int i,int j) {
    Yard blades;
    Rng rng(3571+13*i+71*j);
    for (int patch=0;patch<270;++patch) {
        const float x=kLimit*(i+rng.unit()),z=kLimit*(j+rng.unit());
        if (groundHeight(Arena::Jungle,{x,0,z})<1 || fbm(x/19,z/17,3,242)<-.08f) continue;
        const Vec3 tint=lerp(forest,fern,rng.unit());
        for (int blade=0;blade<27;++blade) {
            Vec3 p{x+rng.range(-2,2),0,z+rng.range(-2,2)};
            p=onGround(Arena::Jungle,p);
            const Vec3 direction=radial(blade*2.4f);
            const Vec3 half=cross(up,direction)*.105f;
            const Vec3 tip=p+up*rng.range(.31f,.79f)+direction*.27f;
            const Vec3 n=normalize(up-direction*.5f);
            blades.paint(tint*.55f,M::Concrete);
            const auto v=blades.vertex(p-half,n,{});
            blades.vertex(p+half,n,{});
            blades.paint(fern*1.41f,M::Concrete);
            blades.vertex(tip,n,{});
            blades.triangle(v,v+1,v+2);
            blades.triangle(v+2,v+1,v);
        }
    }
    chunk(w,blades,false);
}

void soil(WorldData& w,bool jungle) {
    // Negative U suppresses concrete joints while retaining weather and tracks.
    for (int i=-4;i<4;++i) for (int j=-4;j<4;++j) {
        Yard b;
        const bool inside=(i==-1 || i==0) && (j==-1 || j==0);
        const int cells=inside?Terrain::cells/2:24;
        for (int a=0;a<=cells;++a) for (int d=0;d<=cells;++d) {
            const float x=kLimit/cells*(i*cells+d), z=kLimit/cells*(j*cells+a);
            const float y=terrainHeight(x,z,jungle);
            const Vec3 n=inside?groundNormal(jungle?Arena::Jungle:Arena::Desert,{x,y,z}):
                normalize(Vec3{terrainHeight(x-1,z,jungle)-terrainHeight(x+1,z,jungle),2,
                               terrainHeight(x,z-1,jungle)-terrainHeight(x,z+1,jungle)});
            const float patches=fbm(x/28,z/24,4,36);
            const float grain=fbm(x/6,z/9,2,69);
            const Vec3 tint=jungle?
                lerp(Vec3{.41f,.25f,.095f},Vec3{.13f,.49f,.048f},smoothstep(-.31f,.19f,patches+.51f*grain)):
                lerp(Vec3{.85f,.42f,.13f},Vec3{1,.84f,.49f},.46f+patches+.23f*grain);
            const float transition=smoothstep(kLimit,kLimit+28.f,std::max(std::abs(x),std::abs(z)));
            const float shade=inside?1.f:lerp(jungle?.33f:.61f,1.f,transition);
            const float crest=inside?smoothstep(3.f,11.f,y):0.f;
            const Vec3 high=jungle?Vec3{.39f,.63f,.083f}:Vec3{1,.84f,.52f};
            b.paint(lerp(tint,high,.52f*crest)*(1+.25f*grain)*shade,inside?M::Deck:M::Concrete);
            auto v=b.vertex({x,y,z},n,{jungle?-1.f:-2.f,0});
            if (a && d) {
                auto p=v-cells-2;
                b.triangle(p,v-1,p+1);
                b.triangle(p+1,v-1,v);
            }
        }
        chunk(w,b,inside);
        if (jungle && inside) hillGrass(w,i,j);
    }
}

// Irregular interlocking tree crowns fill the gap between palms and distant hills.
void canopy(Yard& b,Vec3 p,float r,Rng& rng) {
    const Vec3 tint=lerp(forest,fern,rng.range(0,.64f));
    constexpr int n=8;
    for (int j=0;j<4;++j) {
        const float angle=pi*(.002f+.332f*j);
        for (int i=0;i<n;++i) {
            Vec3 normal=radial(2*pi*i/n)*std::sin(angle)+up*std::cos(angle);
            b.paint(tint*(1.12f-.24f*j)*rng.range(.65f,1.31f),M::Concrete);
            Vec3 v=normal*r*rng.range(.79f,1.13f);
            v.y*=.71f;
            auto k=b.vertex(p+v,normal,{0,0});
            if (j) {
                auto l=i?k-1:k+n-1;
                b.triangle(l-n,k-n,k);
                b.triangle(l-n,k,l);
            }
        }
    }
}

void rainforest(WorldData& w) {
    relief(w,{},384,30,920,184,520,[](float x,float z,float r) {
        return -9+smoothstep(185.f,380.f,r)*(49+119*ridged(x/159,z/165,3,84)+62*fbm(x/124,z/130,4,43));
    });
    // Terraced stone sanctuaries rise through the distant tree line.
    Yard temples;
    for (int i=-1;i<=1;++i) {
        const float h=i==0?1.f:.64f;
        temples.transform=yaw({i*49.f,0,-203},.22f);
        temples.paint(limestone*.61f,M::Concrete);
        temples.box({0,14*h,0},{22,16*h,22});
        for (int tier=0;tier<12;++tier) {
            const float r=(22-tier*1.52f)*h;
            const float y=(tier*4.6f+32)*h;
            temples.paint(limestone*.63f,M::Concrete);
            temples.box({0,y,0},{r,2.5f*h,r});
            temples.paint(limestone,M::Concrete);
            temples.box({0,y+1.5f*h,0},{r+1,.63f*h,r+1});
            for (float x:sides) for (float z:sides)
                temples.cylinder({x*r,y,z*r},{x*r,y+7*h,z*r},2*h,.3f*h,5);
        }
        temples.cylinder({0,85*h,0},{0,98*h,0},4*h,.24f,8);
    }
    chunk(w,temples,false);
    for (int side=0;side<4;++side) {
        Yard b;
        b.transform=quaySide(side);
        Rng rng(703*side+107);
        for (int row=0;row<3;++row) for (int j=-15;j<=15;++j) {
            const float x=j*13.f+rng.range(-5,5), z=-34-row*27+rng.range(-8,8);
            float h=rng.range(16,35)+row*8;
            b.paint({.22f,.13f,.052f},M::Concrete);
            b.cylinder({x,-4,z},{x,h,z},2.1f,1.3f,6,false);
            for (int k=0;k<4;++k) {
                Vec3 p{x+rng.range(-7,7),h+rng.range(-9,6),z+rng.range(-7,7)};
                canopy(b,p,rng.range(9,17),rng);
            }
        }
        chunk(w,b,false);
        Yard edge;
        edge.transform=quaySide(side);
        for (int j=-12;j<=12;++j) {
            const float x=j*11.f+rng.range(-5,5);
            const float depth=rng.range(15,27), height=rng.range(15,38);
            palm(edge,{x,-1,-depth},height,rng,false);
            canopy(edge,{x,3,-18},rng.range(6,11),rng);
        }
        for (int j=-34;j<=34;++j) {
            const float x=j*3.6f;
            const float depth=rng.range(1,5), radius=rng.range(2,5);
            fronds(edge,{x,0,-depth},radius,7,3,rng);
        }
        chunk(w,edge);
    }
}

void pyramid(Yard& b,Vec3 foot,float size,float spin) {
    b.transform=yaw(foot,spin);
    constexpr int courses=76;
    for (int i=0;i<courses;++i) {
        const float r=size*(1-float(i)/courses);
        const float step=size*1.28f/courses;
        b.paint(sandstone*(i>68?1.32f:.84f+.18f*unitFloat(hash32(i))),M::Concrete);
        b.box({0,(i+.5f)*step,0},{r,step*.5f,r});
    }
}

void necropolis(WorldData& w) {
    Yard monuments;
    pyramid(monuments,{-68,0,-323},92,.48f);
    pyramid(monuments,{116,0,-279},67,.48f);
    pyramid(monuments,{-223,0,-263},49,.48f);
    pyramid(monuments,{299,0,96},76,.21f);
    pyramid(monuments,{-291,0,195},65,.62f);
    chunk(w,monuments,false);
    for (int side=0;side<4;++side) {
        Rng rng(321+side*7);
        Yard b;
        b.transform=quaySide(side);
        // Fragments of a processional avenue stand above the dunes.
        for (int j=-9;j<=9;++j) {
            if (rng.chance(.42f)) continue;
            const Vec3 p{j*13.f,-1,-27};
            const bool intact=rng.chance(.48f);
            const int drums=intact?10:2+int(rng.range(0,6));
            for (int i=0;i<drums;++i) {
                b.paint(sandstone*rng.range(.68f,1.f),M::Concrete);
                b.cylinder(p+up*(2.5f*i),p+up*(2.5f*i+2.5f),2.51f,2.38f,12);
            }
            if (intact) {
                b.cylinder(p+up*25,p+up*28,2.54f,3.8f,12);
                b.box(p+up*28.5f,{3.7f,.55f,3.7f});
            }
        }
        for (int j=-30;j<=30;++j) {
            const Vec3 p{j*4.f,-.3f,rng.range(-8,-2)};
            b.paint(sandstone*rng.range(.4f,.86f),M::Concrete);
            const float h=rng.range(.65f,2.4f), base=rng.range(1,4), top=rng.range(.4f,1.4f);
            b.cylinder(p,p+up*h,base,top,6);
        }
        chunk(w,b);
    }
}

void landscape(WorldData& w,Arena arena) {
    const bool jungle=arena==Arena::Jungle;
    soil(w,jungle);
    if (jungle) rainforest(w);
    else necropolis(w);
}
