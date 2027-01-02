// Keep tall scenery outside the camera overhang. The ruins use the same
// terrain-adjusted bounds as the simulation.
constexpr Vec3 sandstone{.60f,.455f,.30f}, limestone{.345f,.325f,.255f};
constexpr Vec3 fern{.150f,.235f,.055f}, forest{.040f,.088f,.030f};

Vec3 radial(float a) { return {std::cos(a),0,std::sin(a)}; }

// A curved spray carries several leaf tips on one stem. Meshes are rendered
// two-sided, so each blade needs only one set of triangles.
void spray(Yard& b,Vec3 stem,Vec3 reach,Vec3 half,Vec3 normal,Vec3 tint,M material) {
    const auto curl=normal*(.19f*length(reach));
    const auto bend=stem+reach*.49f+curl;
    const auto side=normalize(half)*.54f;
    b.paint(tint*.41f,material);
    const auto i=b.vertex(stem,normal,{});
    b.paint(tint*.88f,material);
    b.vertex(bend-half,normal-side,{});
    b.paint(tint*1.14f,material);
    b.vertex(bend+reach*.17f,normal+up*.35f,{});
    b.paint(tint*.71f,material);
    b.vertex(bend+half+reach*.12f,normal+side,{});
    b.paint(tint*1.07f,material);
    b.vertex(stem+reach,normal+side*.36f,{});
    b.triangle(i,i+1,i+2);
    b.triangle(i,i+2,i+3);
    b.triangle(i+1,i+4,i+2);
    b.triangle(i+2,i+4,i+3);
}

// A blade bends most at its tip. The buried base and the head use
// different colours and normals, so grazing light picks out patches.
void bladeMesh(Yard& b,Vec3 foot,Vec3 tip,Vec3 half,Vec3 tint) {
    const auto span=tip-foot;
    const auto lean=Vec3{span.x,0,span.z};
    const auto mid=foot+up*(span.y*.65f)+lean*.28f;
    const auto n=normalize(up*.31f-normalize(lean));
    b.paint(tint*.28f,M::Grass);
    const auto i=b.vertex(foot-half,n,{});
    b.vertex(foot+half,n,{});
    b.paint(tint*.86f,M::Grass);
    b.vertex(mid-half*.63f,n+up*.49f,{});
    b.vertex(mid+half*.63f,n+up*.49f,{});
    b.paint(tint*1.27f,M::Grass);
    b.vertex(tip,n+up*1.6f,{});
    b.triangle(i,i+1,i+2);
    b.triangle(i+2,i+1,i+3);
    b.triangle(i+2,i+3,i+4);
    b.wind(i,foot,span.y,1.52f);
}

// Low, branching scrub sits around boulders and under larger trees.
// It bends as a unit and does not add another source of falling leaves.
void shrub(Yard& b,Vec3 p,float r,Vec3 tint,Rng& rng) {
    const auto first=b.mesh.vertices.size();
    const float spin=rng.range(0,2*pi);
    for(int j=0;j<12;++j) {
        const auto axis=radial(spin+j*2.4f);
        const float tier=j/12.f;
        const auto reach=axis*(r*(.39f+.52f*tier)*rng.range(.83f,1.14f))+
                         up*(r*(1.16f-.85f*tier)*rng.range(.77f,1.23f));
        const auto half=cross(up,axis)*(r*rng.range(.25f,.54f));
        const auto n=normalize(axis+up*(1.45f-tier));
        spray(b,p,reach,half,n,tint*rng.range(.68f,1.39f),M::Broadleaf);
    }
    b.wind(first,p,r,1.27f);
}

// Each curved frond uses three shared vertices across the blade. The ridge
// and outer leaves have separate normals to catch the light from above.
void fronds(Yard& b,Vec3 crown,float radius,int count,int segments,Rng& rng) {
    const auto first=b.mesh.vertices.size();
    const float spin=rng.range(0,2*pi);
    for (int i=0;i<count;++i) {
        const Vec3 dir=radial(spin+2.4f*i);
        const Vec3 across=cross(dir,up);
        const float reach=radius*rng.range(.69f,1.1f);
        const float lift=rng.range(.54f,1.22f);
        const float drop=rng.range(.63f,1.18f);
        const Vec3 hue=lerp(forest,fern,rng.unit());
        const Vec3 tint=hue*rng.range(.78f,1.45f);
        for (int j=0;j<=segments;++j) {
            const float t=float(j)/segments;
            const Vec3 p=crown+(dir*t+up*(lift*t-drop*t*t))*reach;
            const float width=reach*std::max(.008f,.089f*std::sin(pi*t));
            const Vec3 n=normalize(up-dir*(lift-2*drop*t));
            const auto v=p+(dir*.42f-up*.48f)*width;
            b.paint(tint*(.54f+.36f*t),M::Broadleaf);
            const auto k=b.vertex(v-across*width,n-across*.47f,{});
            b.paint(tint*(.8f+.38f*t),M::Broadleaf);
            b.vertex(p,n,{});
            b.paint(tint*(.49f+.32f*t),M::Broadleaf);
            b.vertex(v+across*width,n+across*.47f,{});
            if (!j) continue;
            b.triangle(k-3,k,k-2);
            b.triangle(k-2,k,k+1);
            b.triangle(k-2,k+1,k-1);
            b.triangle(k-1,k+1,k+2);
        }
        // Split the vanes along the rachis. Keep the centre continuous
        // when individual pinnae become subpixel at the gameplay camera.
        if(reach>2.6f) for(int j=1;j<=segments;++j) {
            const float t=float(j)/(segments+1);
            const auto mid=crown+(dir*t+up*(lift*t-drop*t*t))*reach;
            const auto tangent=dir+up*(lift-2*drop*t);
            const float lengthScale=reach*std::sin(pi*t);
            for(float side:sides) {
                const auto n=normalize(up-dir*(lift-2*drop*t)+across*(.58f*side));
                const auto edge=mid+(across*(.17f*side)+tangent*.16f-up*.11f)*lengthScale;
                const auto join=mid+(across*(.036f*side)-up*.026f)*lengthScale;
                b.paint(tint*(.58f+.23f*t),M::Broadleaf);
                const auto k=b.vertex(join-tangent*(.062f*lengthScale),n,{});
                b.vertex(join+tangent*(.088f*lengthScale),n,{});
                b.paint(tint*(.86f+.34f*t),M::Broadleaf);
                b.vertex(edge,n+up*.35f,{});
                b.triangle(k,k+1,k+2);
            }
        }
    }
    b.wind(first,crown-up*(radius*.25f),radius*.69f);
}

void palm(Yard& b,Vec3 p,float height,Rng& rng,bool detail) {
    const auto first=b.mesh.vertices.size();
    const Vec3 lean=radial(rng.range(0,2*pi))*height*rng.range(.08f,.32f);
    Vec3 last=p;
    for (int i=1;i<=6;++i) {
        const float t=i/6.f;
        const Vec3 next=p+up*(height*t)+lean*(t*(2-t));
        const float radius=height*(.024f-.012f*t);
        b.paint({.29f,.19f,.095f},M::Bark);
        b.cylinder(last,next,radius*1.24f,radius,6,false);
        last=next;
    }
    b.crowns.push_back(transformPoint(b.transform,last));
    fronds(b,last,height*.51f,detail?11:8,detail?5:3,rng);
    b.wind(first,p,height*1.07f);
}

void canopy(Yard& b,Vec3 p,float r,Rng& rng,int leaves);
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
        const int rows=std::max(1,int((top-3)/1.6f));
        const float step=(top-3)/rows;
        if (detail) {
            for (int row=0;row<rows;++row) {
                for (float x=.4f-span;x<span-.5f;) {
                    float end=std::min(span-.4f,x+rng.range(2.2f,4.8f));
                    if (span-end<1.6f) end=span-.4f;
                    b.paint(stone*rng.range(.63f,1.05f),M::Concrete);
                    b.rect({(x+end)*.5f,1.12f+step*(row+.5f),rng.range(-.24f,-.13f)},
                           (end-x)*.5f-.031f,step*.5f-.034f);
                    x=end;
                }
            }
        } else {
            b.paint(stone*.82f,M::Concrete);
            b.box({0,h.y-.4f,-.37f},{span-.4f,h.y-1.48f,.19f});
        }
        // Fluted gateways in the forest and engaged columns in the desert.
        const int columns=std::max(1,int(span/3.3f));
        for (int i=0;i<=columns;++i) {
            const float x=lerp(1.f-span,span-1.f,float(i)/columns);
            b.paint(stone*.95f,M::Concrete);
            if (jungle) b.box({x,h.y-.4f,-.4f},{.58f,h.y-1.5f,.4f});
            else b.cylinder({x,1,-.72f},{x,top-1.85f,-.72f},.72f,.55f,10);
            b.paint(stone*1.14f,M::Concrete);
            for (float y:{1.45f,top-2.24f})
                b.box({x,y,-.4f},{.81f,face%2?.335f:.36f,.435f});
        }
        Rng rubble(419*id+face);
        for (int i=0;i<(detail?6:2);++i) {
            const float x=rubble.range(-span,span);
            const float radius=rubble.range(.28f,1.1f);
            Vec3 foot{x,-.2f,rubble.range(.25f,1.25f)};
            foot.y+=groundHeight(arena,transformPoint(b.transform,foot));
            b.paint(stone*rubble.range(.56f,1.f),M::Concrete);
            b.cylinder(foot,foot+Vec3{.17f,radius,.06f},radius,radius*.61f,6);
            if (jungle && detail && i%3==0) fronds(b,foot,2.1f+radius,7,3,rubble);
        }
        if (!jungle) continue;
        if (detail) {
            // Low grasses along the foot of the wall leave firing lanes open.
            Rng grass(803*id+face);
            for (float x=-span;x<span;x+=1.46f) {
                const float depth=grass.range(.9f,3.8f);
                for (int blade=0;blade<4;++blade) {
                    Vec3 root{x+grass.range(-.42f,.42f),0,depth+grass.range(-.38f,.38f)};
                    root.y=groundHeight(arena,transformPoint(b.transform,root));
                    const Vec3 lean=radial(2.4f*blade);
                    const Vec3 tip=root+up*grass.range(.36f,1.24f)+lean*.48f;
                    const Vec3 half=cross(up,lean)*.13f;
                    bladeMesh(b,root,tip,half,fern*grass.range(.66f,1.48f));
                }
            }
        }
        if (!detail) continue;
        Rng vines(161*id+face);
        for (float x=1-span;x<span-1;x+=vines.range(1,4)) {
            const float len=vines.range(1.5f,top*.59f);
            const Vec3 tint=lerp(fern,forest,vines.unit());
            b.paint(tint*.72f,M::Broadleaf);
            b.cylinder({x,top-len,.11f},{x,top,.11f},.045f,.21f,4);
            for (float y=0;y<len;y+=1.05f) {
                const float width=.65f*(1.25f-y/len);
                const Vec3 stem{x,top-y,.11f};
                const Vec3 reach{std::cos(y*6)*width,-.75f*width,.54f*width};
                const auto k=b.mesh.vertices.size();
                spray(b,stem,reach,normalize(cross(reach,out))*(width*.31f),out,
                      tint*(1.55f-.9f*y/len),M::Broadleaf);
                b.wind(k,stem-up*width,width*1.4f,1.8f);
            }
        }
    }
    b.transform=base;
    Rng plants(2443+id);
    if (jungle) {
        // Low tree crowns break up the bare roof without adding cover
        // outside the walls. Vary density to leave some terraces exposed.
        Rng grove(9928+id);
        for (int tree=0;tree<2+id%6;++tree) {
            const float radius=grove.range(.22f,.46f)*std::min(h.x,h.z);
            Vec3 root{grove.range(-.77f,.77f)*h.x,top,grove.range(-.77f,.77f)*h.z};
            canopy(b,root+up*radius*.15f,radius,grove,detail?150:40);
            if (tree%2==0) canopy(b,root+radial(tree*2.4f)*radius*.76f+up*radius*.37f,.85f*radius,grove,detail?120:30);
        }
        for (int i=0;i<2+id%3;++i) {
            const Vec3 foot{h.x*plants.range(-.86f,.86f),top-.3f,h.z*plants.range(-.86f,.86f)};
            palm(b,foot,plants.range(7,18),plants,detail);
        }
        for (int i=0;i<(detail?11:4);++i) {
            Vec3 p{plants.range(-h.x,h.x),top-.2f,plants.range(-h.z,h.z)};
            fronds(b,p,plants.range(2.8f,6.2f),6,detail?3:2,plants);
        }
    } else {
        // Broken steps and sunken roof courts distinguish the stone ruins.
        if (id%4!=0) {
            b.paint(stone*.47f,M::Concrete);
            b.box({0,top+.035f,0},{.69f*h.x,.036f,.69f*h.z});
            for(int tier=0;tier<id%4;++tier) {
                const float f=.61f-.125f*tier;
                b.paint(stone*(.78f+.08f*tier),M::Concrete);
                b.beveledBox({0,top+.31f+.64f*tier,0},{h.x*f,.35f,h.z*f},.13f);
            }
        }
        // A broken parapet and scattered blocks vary each roofline.
        for (int i=0;i<(detail?9:4);++i) {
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
    const float scale=smoothstep(0.f,120.f,distance);
    if (jungle) return scale*(8+10*fbm(x/192,z/192,2,378));
    const float wave=.013f*x+.019f*z+2.4f*fbm(x/173,z/191,2,835);
    const float crest=1-std::abs(std::sin(wave*.5f));
    return scale*(5+19*crest+14*fbm(x/127,z/112,3,751));
}

// Short clumps follow the ground on the brows without hiding a target.
void hillGrass(WorldData& w, Vec3 origin, float span, Ground ground) {
    Yard blades;
    Rng rng(hash32(int(origin.x),int(origin.z),3571));
    for (int patch=0;patch<128;++patch) {
        const float x=origin.x+span*rng.unit(), z=origin.z+span*rng.unit();
        if (groundHeight(ground,{x,0,z})<1 || fbm(x/19,z/17,3,242)<-.08f) continue;
        const Vec3 tint=lerp(forest,fern,rng.unit());
        for (int blade=0;blade<12;++blade) {
            Vec3 p{x+rng.range(-2,2),0,z+rng.range(-2,2)};
            p=onGround(ground,p);
            const Vec3 direction=radial(blade*2.4f);
            const Vec3 half=cross(up,direction)*.14f;
            const Vec3 tip=p+up*rng.range(.31f,.79f)+direction*.27f;
            bladeMesh(blades,p,tip,half,tint*1.36f);
        }
    }
    if (blades.mesh.indices.empty()) return;
    chunk(w,blades,false);
}

void soil(WorldData& w,bool jungle,Ground ground) {
    DrainCuts cuts(ground);
    // All playable tiles keep the simulation's triangle split, even in the
    // fixed view. Only the two rings beyond the map use coarser samples.
    constexpr int tiles=10;
    static_assert(Terrain::cells%tiles==0);
    constexpr float span=2*kLimit/tiles;
    struct Axis { float start,step; int cells; };
    auto axis=[](int tile) -> Axis {
        if (tile==-2) return {-kLimit-1240.f,35,32};
        if (tile==-1) return {-kLimit-120.f,8,15};
        if (tile==tiles) return {kLimit,8,15};
        if (tile>tiles) return {kLimit+120.f,35,32};
        return {tile*span-kLimit,Terrain::step,Terrain::cells/tiles};
    };
    for (int i=-2;i<tiles+2;++i) for (int j=-2;j<tiles+2;++j) {
        Yard b;
        const bool inside=i>=0 && i<tiles && j>=0 && j<tiles;
        const Axis u=axis(i),v=axis(j);
        b.mesh.vertices.reserve((u.cells+1)*(v.cells+1));
        for (int a=0;a<=v.cells;++a) for (int d=0;d<=u.cells;++d) {
            const float x=u.start+u.step*d, z=v.start+v.step*a;
            const float y=inside?groundHeight(ground,{x,0,z}):terrainHeight(x,z,jungle);
            const Vec3 n=inside?groundNormal(ground,{x,y,z}):
                normalize(Vec3{terrainHeight(x-1,z,jungle)-terrainHeight(x+1,z,jungle),2,
                               terrainHeight(x,z-1,jungle)-terrainHeight(x,z+1,jungle)});
            if (inside) {
                const float patches=fbm(x/28,z/24,4,36);
                const float grain=fbm(x/6,z/9,2,69);
                const float district=fbm(x/122,z/118,3,78);
                const Vec3 tint=jungle?
                    lerp(Vec3{.41f,.25f,.095f},Vec3{.13f,.49f,.048f},smoothstep(-.31f,.19f,patches+.51f*grain+.36f*district)):
                    lerp(Vec3{.85f,.42f,.13f},Vec3{1,.84f,.49f},.46f+patches+.23f*grain+.35f*district);
                const Vec3 high=jungle?Vec3{.39f,.63f,.083f}:Vec3{1,.84f,.52f};
                b.paint(lerp(tint,high,.52f*smoothstep(3.f,11.f,y))*(1+.25f*grain),M::Deck);
            } else {
                // Keep variation broader than the coarsest exterior grid interval.
                const Vec3 backdrop=jungle?Vec3{.062f,.092f,.034f}:Vec3{.78f,.51f,.28f};
                b.paint(backdrop*(1+.47f*fbm(x/163,z/178,2,78)),M::Concrete);
            }
            const auto k=b.vertex({x,y,z},n,{jungle?-1.f:-2.f,0});
            if (a && d && !(inside && cuts.clip(x,z,Terrain::step))) {
                const auto p=k-u.cells-2;
                b.triangle(p,k-1,p+1);
                b.triangle(p+1,k-1,k);
            }
        }
        chunk(w,b,inside);
        if (jungle && inside) hillGrass(w,{u.start,0,v.start},span,ground);
    }
    chunk(w,cuts.rim,false);
}

// Interleaved lobes hide the branches. Small folded sprays break up the
// silhouette without exposing the underlying hull from a low camera angle.
void leafCrown(Yard& b,Vec3 p,float r,Rng& rng,int leaves,Vec3 tint,Vec3 tips) {
    b.crowns.push_back(transformPoint(b.transform,p));
    const float spin=p.x*1.31f-p.z*.44f+p.y;
    const auto lobe=[&](float a) {
        return .92f+.13f*std::sin(5*a+spin)+.087f*std::sin(3*a-spin);
    };
    for(int i=0;i<leaves;++i) {
        const float y=1-1.6f*(i+.5f)/leaves;
        const float a=2.39996f*i+rng.range(-.4f,.4f);
        const auto axis=radial(a);
        const auto outward=axis*std::sqrt(1-y*y)+up*y;
        const auto at=p+Vec3{outward.x,y*.81f,outward.z}*(r*lobe(a)*rng.range(.85f,1.16f));
        const auto across=normalize(cross(up,axis)+up*rng.range(-.38f,.38f));
        const auto reach=normalize(axis+up*(y+rng.range(-.68f,.31f)));
        const float size=rng.range(.55f,1.10f)*std::min(r*.52f,3.8f);
        const auto n=normalize(outward+up*.51f+across*rng.range(-.47f,.47f));
        const auto hue=lerp(tint,tips,rng.range(.07f,.63f))*(rng.range(.79f,1.3f)*(.83f+.38f*y));
        spray(b,at-reach*(size*.63f),reach*size,across*(size*.48f),n,hue,M::Broadleaf);
    }
    constexpr int count=8;
    for(int j=0;j<4;++j) {
        const float angle=pi*(.058f+.291f*j);
        for(int i=0;i<count;++i) {
            const float a=2*pi*(i+.25f*(j%2))/count;
            const auto normal=radial(a)*std::sin(angle)+up*std::cos(angle);
            b.paint(tint*(.94f-.21f*j)*rng.range(.69f,1.19f),M::Broadleaf);
            Vec3 v=normal*(r*lobe(a)*rng.range(.82f,1.04f));
            v.y*=.79f;
            const auto k=b.vertex(p+v,normal+up*.24f,{});
            const auto l=i?k-1:k+count-1;
            if(j) {
                b.triangle(l-count,k-count,k);
                b.triangle(l-count,k,l);
            }
            if(i>=2 && (j==0 || j==3)) {
                if(j==0) b.triangle(k-i,k,k-1);
                else b.triangle(k-i,k-1,k);
            }
        }
    }
}

void canopy(Yard& b,Vec3 p,float r,Rng& rng,int leaves) {
    const auto first=b.mesh.vertices.size();
    leafCrown(b,p,r,rng,leaves,lerp(forest,fern,rng.range(0,.64f)),fern);
    b.wind(first,p-up*r*1.36f,r*2.f);
}

// Staggered fans hang from a tapered leader. The gaps between them stay
// open, especially at the bottom of the tree and on the lee side.
void spruce(Yard& b,Vec3 p,float height,float width,Rng& rng,bool snow) {
    const auto first=b.mesh.vertices.size();
    b.paint({.125f,.066f,.034f},M::Bark);
    b.cylinder(p,p+up*(height*.95f),width*.093f,width*.018f,6);
    const auto green=lerp(Vec3{.018f,.062f,.048f},Vec3{.087f,.177f,.061f},rng.unit());
    const float spin=p.x*.92f+p.z*.37f;
    for(int tier=0;tier<6;++tier) {
        const float t=tier/5.f;
        const auto root=p+up*(height*(.35f+.65f*t));
        const float span=width*(1.15f-.87f*t);
        const float fall=height*(.205f-.076f*t);
        const float offset=spin+tier*2.39f;
        for(int j=0;j<8;++j) {
            const auto dir=radial(offset+pi*.25f*j+rng.range(-.11f,.11f));
            const auto side=cross(up,dir);
            const auto reach=dir*(span*rng.range(.73f,1.16f));
            const auto sag=up*(fall*rng.range(.63f,1.14f));
            const auto bend=root+reach*rng.range(.42f,.57f)-sag*.71f;
            const auto end=root+reach-sag+side*(span*rng.range(-.11f,.11f));
            const auto half=side*(span*rng.range(.19f,.33f));
            const auto n=normalize(dir*fall+up*span);
            const auto tint=green*((.74f+.46f*t)*rng.range(.7f,1.17f));
            const auto bright=snow?lerp(tint,frost,rng.range(.48f,.94f)):tint*1.25f;
            const auto lip=snow?lerp(tint,bright,rng.range(.23f,.71f)):tint;
            b.paint(tier==5?bright:tint*.44f,M::Needles);
            const auto k=b.vertex(root,n,{});
            b.paint(tint*.78f,M::Needles);
            b.vertex(bend-half,n-side*.77f,{});
            b.vertex(bend+half,n+side*.77f,{});
            b.paint(bright,M::Needles);
            b.vertex(bend+up*(fall*.22f),n+up*.29f,{});
            b.paint(lip,M::Needles);
            b.vertex(end,n,{});
            b.vertex(lerp(bend,end,rng.range(.44f,.67f))-half*1.17f,n-side*.58f,{});
            b.vertex(lerp(bend,end,.72f)+half*.89f,n+side*.72f,{});
            b.triangle(k,k+1,k+3);
            b.triangle(k,k+3,k+2);
            b.triangle(k+1,k+5,k+3);
            b.triangle(k+3,k+6,k+2);
            b.triangle(k+3,k+5,k+4);
            b.triangle(k+3,k+4,k+6);
        }
    }
    b.wind(first,p,height,snow?1.32f:1.04f);
}

bool grove(Yard& b,Arena arena,const Cover& c,int id) {
    if(arena==Arena::Jungle || arena==Arena::Desert) return false;
    Rng rng(hash32(id,int(arena),1127));
    const bool snow=arena==Arena::Polar;
    const bool dry=arena==Arena::Canyon;
    const float ground=groundHeight(arena,c.center);
    const float height=2*c.half.y-ground;
    if(height<6 || !rng.chance(snow?.31f:dry?.13f:.24f)) return false;
    const float x=c.half.x,z=c.half.z;
    // Raised retaining walls explain why this green lot is impassable.
    const auto crest=std::max(ground+.71f,district::slab(arena,c)+.47f);
    if(2*c.half.y-crest<5) return false;
    b.transform=Mat4::translation({c.center.x,0,c.center.z});
    b.paint(dry?sandstone:district::cement*.66f,M::FacadeConcrete);
    b.beveledBox({0,crest*.5f,0},{x,crest*.5f,z},.21f);
    b.paint(snow?frost*.7f:dry?sandstone*.62f:forest*.75f,M::Concrete);
    b.box({0,crest,0},{x-.41f,.15f,z-.41f});
    const int nx=std::max(2,int(x/3.2f)),nz=std::max(2,int(z/3.2f));
    const auto width=std::min(x/nx,z/nz);
    for(int i=0;i<nx;++i) for(int j=0;j<nz;++j) {
        if((i||j) && rng.chance(dry?.36f:.16f)) continue;
        const auto root=Vec3{x*(2*(i+rng.range(.38f,.62f))/nx-1),crest+.05f,
                             z*(2*(j+rng.range(.38f,.62f))/nz-1)};
        const auto high=(2*c.half.y-crest)*((i||j)?rng.range(.57f,.98f):1.f);
        if(snow || dry || rng.chance(.38f)) spruce(b,root,high,width*rng.range(.64f,.95f),rng,snow);
        else {
            const auto first=b.mesh.vertices.size();
            const auto crown=std::min(width*.79f,high*.43f);
            const auto fork=root+up*(high*.47f);
            b.paint({.138f,.091f,.059f},M::Bark);
            b.cylinder(root,fork,.27f,.16f,6);
            for(int k=0;k<3;++k) {
                const auto tip=root+radial(i+2.1f*k)*(crown*.57f)+up*(high-crown*(.66f+.31f*k));
                b.paint({.112f,.07f,.041f},M::Bark);
                b.cylinder(fork,tip,.154f,.062f,5);
                canopy(b,tip,crown*.78f,rng,29);
            }
            b.wind(first,root,high);
        }
    }
    return true;
}

void rainforest(WorldData& w) {
    // Terraced stone sanctuaries rise through the distant tree line.
    Yard temples;
    for (int i=-1;i<=1;++i) {
        const float h=i==0?1.f:.64f;
        temples.transform=yaw({i*49.f,0,-kLimit-131.f},.22f);
        temples.paint(limestone*.61f,M::Concrete);
        temples.box({0,14*h,0},{22.16f,16*h,22.16f});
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
        for (int row=0;row<3;++row) for (int j=-39;j<=39;++j) {
            const float x=j*17.f+rng.range(-5,5), z=-70-row*27+rng.range(-8,8);
            float h=rng.range(16,35)+row*8;
            b.paint({.22f,.13f,.052f},M::Bark);
            b.cylinder({x,-4,z},{x,h,z},2.1f,1.3f,6,false);
            for (int k=0;k<4;++k) {
                Vec3 p{x+rng.range(-7,7),h+rng.range(-9,6),z+rng.range(-7,7)};
                canopy(b,p,rng.range(9,17),rng,22);
            }
        }
        chunk(w,b,false);
        for (float start=-kLimit;start<kLimit;start+=120.f) {
            Yard edge;
            edge.transform=quaySide(side);
            for (float j=6;j<120;j+=12) {
                const float x=start+j+rng.range(-5,5);
                const float depth=rng.range(26,42), height=rng.range(9,17);
                palm(edge,{x,-1,-depth},height,rng,false);
                canopy(edge,{x,3,-24},rng.range(6,11),rng,40);
            }
            for (float j=2;j<120;j+=5) {
                const float depth=rng.range(1,5), radius=rng.range(2,5);
                fronds(edge,{start+j,0,-depth},radius,7,3,rng);
            }
            chunk(w,edge);
        }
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
    pyramid(monuments,{-68,0,-kLimit-203},92,.48f);
    pyramid(monuments,{116,0,-kLimit-159},67,.48f);
    pyramid(monuments,{-223,0,-kLimit-143},49,.48f);
    pyramid(monuments,{kLimit+179,0,96},76,.21f);
    pyramid(monuments,{-kLimit-171,0,195},65,.62f);
    chunk(w,monuments,false);
    for (int side=0;side<4;++side) {
        Rng rng(321+side*7);
        Yard b;
        b.transform=quaySide(side);
        // Fragments of a processional avenue stand above the dunes.
        for (int j=-45;j<=45;++j) {
            if (rng.chance(.42f)) continue;
            const Vec3 p{j*13.f,-1,-36};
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
        for (int j=-150;j<=150;++j) {
            const Vec3 p{j*4.f,-.3f,rng.range(-8,-2)};
            b.paint(sandstone*rng.range(.4f,.86f),M::Concrete);
            const float h=rng.range(.65f,2.4f), base=rng.range(1,4), top=rng.range(.4f,1.4f);
            b.cylinder(p,p+up*h,base,top,6);
        }
        chunk(w,b);
    }
}

void landscape(WorldData& w,Ground arena) {
    const bool jungle=arena==Arena::Jungle;
    soil(w,jungle,arena);
    if (jungle) rainforest(w);
    else necropolis(w);
}
