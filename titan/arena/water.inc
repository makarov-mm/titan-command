// Water tiles sample the navigation field directly. Three-metre spacing
// keeps the coast readable without tessellating millions of square metres.
// The signed distance travels in the normal's fourth component.
void channelSurface(WorldData& world, Ground ground) {
    constexpr int cells=40;
    constexpr float step=3.f, width=step*cells;
    const auto& coast=coasts[std::size_t(ground.arena)];
    for (float v=-kLimit;v<kLimit;v+=width) for (float u=-kLimit;u<kLimit;u+=width) {
        const float start=coast.side>0?u:-u-width;
        if (waterDepth(ground,{start+width*.5f,0,v+width*.5f}) < -width*.72f-6.f) continue;
        Yard water;
        water.color=Color{}.withAlpha(254);
        water.mesh.vertices.reserve((cells+1)*(cells+1));
        for (int row=0;row<=cells;++row) for (int col=0;col<=cells;++col) {
            const float x=start+col*step, z=v+row*step;
            const float depth=waterDepth(ground,{x,0,z});
            // Taper into the opaque ground only beyond the shore texture.
            const float y=std::clamp(.025f*(depth+1.65f),-.095f,.04f);
            // Reserve values below -.5 for wind. Faces end 6 m inland.
            water.ao=std::max(-.45f,depth/32.f);
            const auto i=water.vertex({x,y,z},up,{});
            if (!row || !col || depth < -6.f) continue;
            water.triangle(i-cells-2,i-1,i-cells-1);
            water.triangle(i-cells-1,i-1,i);
        }
        chunk(world,water,false);
    }
}

// Only the margins carry these details. They sit lower than the gun mounts
// and leave the middle of the islands clear for hovercraft.
void foreshore(WorldData& world, Ground ground) {
    const Arena arena=ground.arena;
    const auto& coast=coasts[std::size_t(arena)];
    const bool quay=arena==Arena::Pier || arena==Arena::Wind || arena==Arena::Industrial ||
                    arena==Arena::Concrete || arena==Arena::Flooded || arena==Arena::Pripyat;
    Yard bank;
    std::vector<Vec3> bollards;
    Rng rng(703+int(arena)*349);
    // Keep details in short runs along the bank for camera culling.
    auto flush=[&] {
        if (bank.mesh.indices.empty()) return;
        chunk(world,bank);
        bank.mesh.vertices.clear();
        bank.mesh.indices.clear();
    };
    auto decorate=[&](Vec3 p, Vec3 sea) {
        if (bank.mesh.vertices.size()>3800) flush();
        if (std::max(std::abs(p.x),std::abs(p.z))>kLimit-1 || std::abs(waterDepth(ground,p))>.65f) return;
        const float radius=quay?1.3f:3.6f;
        if(touchesRoad(arena,p) || displacedScenery(ground,p,{radius,0,radius})) return;
        if (quay) {
            const Vec3 foot=onGround(ground,p-.66f*sea);
            // The final sample around an island can land on the first fitting.
            for(auto other:bollards) if(length(foot-other)<1.24f) return;
            bollards.push_back(foot);
            bank.paint(ink);
            bank.cylinder(foot,foot+up*.24f,.56f,.49f,8);
            bank.paint(ochre);
            bank.cylinder(foot+up*.24f,foot+up*.61f,.24f,.28f,8);
            const Vec3 stem=foot+up*.59f, side=cross(up,sea)*.41f;
            bank.rod(stem-side,stem+side,.135f,8);
        } else {
            const bool polar=arena==Arena::Polar || arena==Arena::Icebreaker;
            const Vec3 rock=polar?frost:(arena==Arena::Jungle || arena==Arena::Archipelago)?limestone:sandstone;
            const int count=1+int(rng.range(0,3.8f));
            for (int j=0;j<count;++j) {
                const float size=rng.range(.17f,1.05f);
                const Vec3 foot=onGround(ground,p+sea*rng.range(-1.3f,polar?2.45f:.65f)
                                +cross(up,sea)*rng.range(-1.9f,1.9f))-up*.14f;
                const Vec3 high=foot+up*(.28f+(polar?.14f:.55f)*size);
                bank.paint(rock*rng.range(.58f,1.24f),M::Concrete);
                bank.cylinder(foot,high+sea*.08f,size,size*(polar?.91f:.68f),5+j%3);
            }
            if ((arena==Arena::Jungle || arena==Arena::Archipelago) && rng.chance(.79f))
                fronds(bank,onGround(ground,p-sea*.83f)+up*.34f,rng.range(1.1f,2.4f),9,4,rng);
        }
    };
    for (size_t i=1;i<coast.bank.size();++i) {
        const auto a=coast.bank[i-1], delta=coast.bank[i]-a;
        const float width=length(delta);
        const Vec3 sea{coast.side*delta.y/width,0,-delta.x/width};
        for (float end=3.5f;end<width;end+=quay?10.f:rng.range(2.f,8.f)) {
            const auto v=a+delta*(end/width);
            decorate({coast.side*v.x,0,v.y},sea);
        }
    }
    // Do not put bollards or rocks in a junction where channels meet.
    for(const auto cut:coast.inlets) if(cut.halfX>0) {
        for(float sign:sides) {
            for(float x=cut.radius-cut.halfX;x<cut.halfX-cut.radius;x+=8)
                decorate({coast.side*(cut.x+x),0,cut.z+sign*cut.halfZ},{0,0,-sign});
            for(float z=cut.radius-cut.halfZ;z<cut.halfZ-cut.radius;z+=8)
                decorate({coast.side*(cut.x+sign*cut.halfX),0,cut.z+z},{-sign*coast.side,0,0});
        }
    }
    for (auto island:coast.islands) if (island.y>0) {
        flush();
        const Vec3 center{island.x*coast.side,0,island.z};
        for (float a=0;a<2*pi;a+=(quay?8.f:rng.range(2.f,6.f))/island.y) {
            const Vec3 sea=radial(a);
            float radius=island.y;
            if(coast.floes) {
                // Reach each fracture face on the same field used for navigation.
                float lo=0,hi=radius;
                for(int k=0;k<8;++k) {
                    const float mid=.5f*(lo+hi);
                    if(waterDepth(ground,center+sea*mid)>0) hi=mid; else lo=mid;
                }
                radius=.5f*(lo+hi);
            }
            decorate(center+sea*radius,sea);
        }
    }
    flush();
    // A row of lit floats marks the chart boundary, including the open sides
    // of the two landscaped maps where there is no concrete retaining wall.
    auto buoy=[&](Vec3 p) {
        if (waterDepth(ground,p)<4) return;
        bank.paint(ink);
        bank.cylinder(p,p+up*.29f,.95f,.89f,10);
        bank.paint(orange);
        bank.cylinder(p+up*.29f,p+up*.58f,.91f,.83f,10);
        bank.cylinder(p+up*.58f,p+up*1.35f,.48f,.23f,8);
        bank.use(M::SignalAmber);
        bank.cylinder(p+up*1.35f,p+up*1.71f,.21f,.19f,8);
    };
    for (float i=20-kLimit;i<kLimit;i+=20.f) {
        buoy({coast.side*(kLimit-1.6f),0,i});
        for (auto s:sides) buoy({i,0,s*(kLimit-1.6f)});
    }
    flush();
}
