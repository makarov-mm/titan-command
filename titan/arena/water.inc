// The shore is sampled at the same one-metre spacing as the navigation field.
// The scenery pipeline carries signed distance in the normal's fourth component.
// A narrow bank dips below the opaque terrain so no per-pixel discard is needed.
void channelSurface(WorldData& world, Arena arena) {
    constexpr int width=int(kLimit)+1;
    const auto& coast=coasts[std::size_t(arena)];
    Yard water;
    water.color=Color{}.withAlpha(254);
    water.mesh.vertices.reserve(width*(2*width-1));
    for (int row=0; row<2*width-1; ++row) for (int col=0; col<width; ++col) {
        const float x=col-(coast.side<0?kLimit:0.f), z=row-kLimit;
        const float depth=waterDepth(arena,{x,0,z});
        // Clear the painted deck by four centimetres. The waterline itself
        // remains flat so picking, keel height and shoreline crossings agree.
        const float y=.04f*std::clamp(2*(depth+1.65f),-1.f,1.f);
        water.ao=depth/32.f;
        const auto i=water.vertex({x,y,z},up,{});
        if (!row || !col || depth < -4.f) continue;
        water.triangle(i-width-1,i-1,i-width);
        water.triangle(i-width,i-1,i);
    }
    chunk(world,water,false);
}

// Only the margins carry these details. They sit lower than the gun mounts
// and leave the middle of the islands clear for hovercraft.
void foreshore(WorldData& world, Arena arena) {
    const auto& coast=coasts[std::size_t(arena)];
    const bool quay=arena==Arena::Pier || arena==Arena::Wind;
    Yard bank;
    Rng rng(703+int(arena)*349);
    auto decorate=[&](Vec3 p, Vec3 sea) {
        if (std::max(std::abs(p.x),std::abs(p.z))>kLimit-1 || std::abs(waterDepth(arena,p))>.65f) return;
        if (quay) {
            const Vec3 foot=p-.66f*sea;
            bank.paint(ink);
            bank.cylinder(foot,foot+up*.24f,.56f,.49f,8);
            bank.paint(ochre);
            bank.cylinder(foot+up*.24f,foot+up*.61f,.24f,.28f,8);
            const Vec3 stem=foot+up*.59f, side=cross(up,sea)*.41f;
            bank.rod(stem-side,stem+side,.135f,8);
        } else {
            const bool polar=arena==Arena::Polar;
            const Vec3 rock=polar?frost:arena==Arena::Jungle?limestone:sandstone;
            const int count=1+int(rng.range(0,3.8f));
            for (int j=0;j<count;++j) {
                const float size=rng.range(.17f,1.05f);
                const Vec3 foot=p+sea*rng.range(-1.3f,polar?2.45f:.65f)
                                +cross(up,sea)*rng.range(-1.9f,1.9f)-up*.14f;
                const Vec3 high=foot+up*(.28f+(polar?.14f:.55f)*size);
                bank.paint(rock*rng.range(.58f,1.24f),M::Concrete);
                bank.cylinder(foot,high+sea*.08f,size,size*(polar?.91f:.68f),5+j%3);
            }
            if (arena==Arena::Jungle && rng.chance(.79f))
                fronds(bank,p-sea*.83f+up*.34f,rng.range(1.1f,2.4f),9,4,rng);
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
    for (auto island:coast.islands) if (island.y>0) {
        const Vec3 center{island.x*coast.side,0,island.z};
        for (float a=0;a<2*pi;a+=(quay?8.f:rng.range(2.f,6.f))/island.y) {
            const Vec3 sea=radial(a);
            decorate(center+sea*island.y,sea);
        }
    }
    // A row of lit floats marks the chart boundary, including the open sides
    // of the two landscaped maps where there is no concrete retaining wall.
    auto buoy=[&](Vec3 p) {
        if (waterDepth(arena,p)<4) return;
        bank.paint(ink);
        bank.cylinder(p,p+up*.29f,.95f,.89f,10);
        bank.paint(orange);
        bank.cylinder(p+up*.29f,p+up*.58f,.91f,.83f,10);
        bank.cylinder(p+up*.58f,p+up*1.35f,.48f,.23f,8);
        bank.use(M::SignalAmber);
        bank.cylinder(p+up*1.35f,p+up*1.71f,.21f,.19f,8);
    };
    for (int i=-5;i<=5;++i) {
        buoy({coast.side*(kLimit-1.6f),0,i*20.f});
        for (auto s:sides) buoy({i*20.f,0,s*(kLimit-1.6f)});
    }
    chunk(world,bank);
}
