#pragma once
#include "arena/sector.hpp"
#include "core/random.hpp"
#include <utility>
#include <memory>

namespace titan {

constexpr bool hasTerrain(Arena arena) {
    return arena!=Arena::Pier && arena!=Arena::Count;
}

// The mesh, foot placement and projectile sweeps use the same two triangles
// per cell. Build once per landscape, independently of renderer lifetime.
struct Terrain {
    static constexpr int cells=int(kLimit/2);
    static constexpr float step=2*kLimit/cells;
    std::array<std::array<float,cells+1>,cells+1> grid{};
    float peak{};
    Layout cover;

    static float elevation(float x,float z,Arena arena) {
        // Keep the quays, markings and road beds level. Away from the cut
        // shoulders the same ridges drive shading, cursor picks and ballistics.
        if (arena==Arena::Polar || arena==Arena::Canyon || arena==Arena::Wind || arena>=Arena::Industrial) {
            const float dx=std::abs(std::remainder(x-13.f*int(arena),200.f));
            const float dz=std::abs(z)>400 ? std::abs(z-std::copysign(460.f,z)-13.f)
                                          : std::abs(std::remainder(z-roadOffsetZ(arena),160.f));
            const float verge=smoothstep(12.f,37.f,std::min(dx,dz));
            const float u=.8f*x+.6f*z,v=.8f*z-.6f*x;
            // The urban ground is graded into shallow embankments. Glacial
            // hills, loess and volcanic ridges break up the rural horizons.
            if (arena==Arena::Industrial)
                return verge*(1.3f+3.1f*ridged(x/72,z/34,3,259));
            if (arena==Arena::Autumn)
                return verge*(3.f+6.4f*fbm(u/88,v/55,4,126));
            if (arena==Arena::Flooded)
                return verge*(.46f+.61f*fbm(u/35,v/40,2,193));
            if (arena==Arena::Concrete)
                return verge*(.68f+.84f*fbm(x/120,z/64,3,27));
            if (arena==Arena::Breadbasket)
                return verge*(1.8f+1.57f*titan::syncmath::cos(.019f*u+.012f*v)+1.2f*fbm(u/78,v/81,3,71));
            if (arena==Arena::Archipelago)
                return verge*(.81f+7.4f*ridged(u/65,v/53,3,29));
            if (arena==Arena::Polar)
                return verge*(2.25f+4.4f*fbm(u/96,v/28,3,259)+.68f*titan::syncmath::cos(v*.23f));
            if (arena==Arena::Wind) return verge*(1.9f+3.2f*fbm(x/63,z/47,3,14));
            return verge*(.48f+6.6f*ridged(u/83,v/49,3,824)+1.2f*fbm(x/41,z/64,3,583));
        }
        if (arena==Arena::Desert) {
            // Wind bends long crests across the approaches. Skew the wave
            // towards the lee side and leave broad troughs between dunes.
            const float phase=.079f*(z+.29f*x+9*titan::syncmath::sin(.039f*x));
            const float ridge=.5f+.5f*titan::syncmath::cos(phase-2.67f+.23f*titan::syncmath::sin(phase-2.67f));
            const float amplitude=9.6f+2.6f*titan::syncmath::cos(x*.046f-z*.013f);
            return amplitude*ridge+1.6f*titan::syncmath::sin(x*.066f+z*.023f)-.65f;
        }
        // Interleave ridges and clearings across the whole jungle. The
        // different wavelengths keep neighboring valleys from lining up.
        float y=3.f+3.1f*titan::syncmath::cos(.025f*x+.014f*z)
            +2.7f*titan::syncmath::sin(.042f*z+.012f*x)+1.6f*titan::syncmath::cos(.046f*x-.052f*z);
        for(Vec3 hill:{Vec3{9,9,39},{-324,9,-146},{165,10,277},{-401,8,309},
                       {113,12,-260},{-214,10,-329},{-95,10,211},{-515,6,-432}}) {
            const float r2=sq((x-hill.x)/39)+sq((z-hill.z)/36);
            y+=hill.y*syncmath::falloff(-.5f*r2);
        }
        return y+.78f*titan::syncmath::sin(.093f*x)*titan::syncmath::cos(.085f*z);
    }

    explicit Terrain(const Layout& lots):cover(lots) {}
    explicit Terrain(Arena arena):cover(layoutFor(arena)) {
        for (int j=0;j<=cells;++j) for (int i=0;i<=cells;++i) {
            const float x=i*step-kLimit,z=j*step-kLimit;
            const float edge=kLimit-std::max(std::abs(x),std::abs(z));
            grid[j][i]=std::clamp(elevation(x,z,arena),0.f,.38f*edge);
        }
        // Round the transitions at the perimeter and at the waterline.
        for (int pass=0;pass<3;++pass) {
            const auto prev=grid;
            for (int j=1;j<cells;++j) for (int i=1;i<cells;++i)
                grid[j][i]=.25f*prev[j][i]+.1875f*(prev[j][i-1]+prev[j][i+1]+prev[j-1][i]+prev[j+1][i]);
        }
        // Grade the foundry and the apron in front of its doors. An extra
        // cell keeps triangles at the edge under the whole foundation level.
        // Round outwards to keep the complete smooth transition at each edge.
        auto bounds=[](float center,float extent) {
            return std::pair{std::max(0,int(std::floor((center-extent+kLimit)/step))),
                             std::min(cells,int(std::ceil((center+extent+kLimit)/step)))};
        };
        for (Vec3 site:deploymentSites(arena)) {
            const auto [left,right]=bounds(site.x,76+42);
            const auto [top,bottom]=bounds(site.z,66+42);
            for (int j=top;j<=bottom;++j) for (int i=left;i<=right;++i) {
                const float x=i*step-kLimit,z=j*step-kLimit;
                const float outside=std::max(std::abs(x-site.x)-76,std::abs(z-site.z)-66);
                grid[j][i]*=smoothstep(0.f,42.f,outside);
            }
        }
        // Taper hills and dunes into a level foreshore. Six metres of flat
        // bank keep water level across both triangles of every shoreline cell.
        for(int j=0;j<=cells;++j) for(int i=0;i<=cells;++i) {
            const Vec3 p{i*step-kLimit,0,j*step-kLimit};
            // These samples lie exactly on integer shore nodes. Atlas
            // previews need no full-resolution navigation field.
            grid[j][i]*=smoothstep(6.f,31.f,-detail::shoreDistance(coasts[int(arena)],p.x,p.z));
        }
        // Grade the earth beneath the paired approach ramps. Their deck
        // ends must line up across the gap, including on the desert dunes.
        for (const auto& c:cover) if(c.kind==CoverKind::WestApproach) {
            const auto [left,right]=bounds(c.center.x+34,55+20);
            const auto [top,bottom]=bounds(c.center.z,13+20);
            for (int j=top;j<=bottom;++j) for (int i=left;i<=right;++i) {
                const float x=i*step-kLimit,z=j*step-kLimit;
                float outside=std::max(std::abs(x-c.center.x-34)-55,std::abs(z-c.center.z)-13);
                grid[j][i]*=smoothstep(0.f,20.f,outside);
            }
        }
        // Cut a level terrace under each city block. Long rows can straddle
        // an entire dune. Blend back to the hillside inside the street verge
        // so a ground-floor shop or the roof of a ruin never meets the slope.
        for(const auto& c:cover) if(c.kind==CoverKind::Tenement) {
            const float floor=height(c.center);
            constexpr float transition=11.f;
            const auto [left,right]=bounds(c.center.x,c.half.x+transition);
            const auto [top,bottom]=bounds(c.center.z,c.half.z+transition);
            for(int j=top;j<=bottom;++j) for(int i=left;i<=right;++i) {
                const float dx=std::abs(i*step-kLimit-c.center.x)-c.half.x;
                const float dz=std::abs(j*step-kLimit-c.center.z)-c.half.z;
                grid[j][i]=lerp(floor,grid[j][i],smoothstep(2.f,transition,std::max(dx,dz)));
            }
        }
        for (const auto& row:grid) peak=std::max(peak,*std::max_element(row.begin(),row.end()));
        // Extend masonry into the hillside. A single level roof stays aligned
        // with its collision box even when opposite walls meet different grades.
        for (auto& c:cover) {
            float roof=height(c.center)+2*c.half.y;
            const auto [left,right]=bounds(c.center.x,c.half.x+step);
            const auto [top,bottom]=bounds(c.center.z,c.half.z+step);
            for (int j=top;j<=bottom;++j) for (int i=left;i<=right;++i)
                if (std::abs(i*step-kLimit-c.center.x)<=c.half.x+step &&
                    std::abs(j*step-kLimit-c.center.z)<=c.half.z+step)
                    roof=std::max(roof,grid[j][i]+4.f);
            c.center.y=c.half.y=roof*.5f;
        }
    }

    float height(Vec3 p) const {
        const float u=(p.x+kLimit)/step,v=(p.z+kLimit)/step;
        if (!(u>=0 && u<cells && v>=0 && v<cells)) return 0;
        const int i=int(u),j=int(v);
        const float a=u-i,b=v-j;
        const float x=grid[j][i+1],z=grid[j+1][i];
        if (a+b<=1) return grid[j][i]*(1-a-b)+x*a+z*b;
        return grid[j+1][i+1]*(a+b-1)+x*(1-b)+z*(1-a);
    }
};

inline const Terrain& terrainFor(Arena arena) {
    switch(arena) {
        case Arena::Canyon: { static const Terrain t(Arena::Canyon); return t; }
        case Arena::Polar:  { static const Terrain t(Arena::Polar); return t; }
        case Arena::Wind:   { static const Terrain t(Arena::Wind); return t; }
        case Arena::Jungle: { static const Terrain t(Arena::Jungle); return t; }
        case Arena::Industrial: { static const Terrain t(Arena::Industrial); return t; }
        case Arena::Autumn: { static const Terrain t(Arena::Autumn); return t; }
        case Arena::Flooded: { static const Terrain t(Arena::Flooded); return t; }
        case Arena::Concrete: { static const Terrain t(Arena::Concrete); return t; }
        case Arena::Breadbasket: { static const Terrain t(Arena::Breadbasket); return t; }
        case Arena::Archipelago: { static const Terrain t(Arena::Archipelago); return t; }
        default: { static const Terrain t(Arena::Desert); return t; }
    }
}

inline float groundHeight(Arena arena,Vec3 p) {
    return hasTerrain(arena)?terrainFor(arena).height(p):0.f;
}

inline Vec3 onGround(Arena arena,Vec3 p) {
    p.y=groundHeight(arena,p);
    return p;
}

inline Vec3 groundNormal(Arena arena,Vec3 p,float span=Terrain::step) {
    if (!hasTerrain(arena)) return {0,1,0};
    const auto& terrain=terrainFor(arena);
    const Vec3 dx{span,0,0},dz{0,0,span};
    return normalize(Vec3{terrain.height(p-dx)-terrain.height(p+dx),2*span,
                          terrain.height(p-dz)-terrain.height(p+dz)});
}

enum class TerrainTool { Raise, Lower, Water, Road, Rock, House, Erase };
struct TerrainStamp {
    TerrainTool tool{};
    int x{},z{};
    Vec3 pos() const { return {float(x),0,float(z)}; }
    bool operator==(const TerrainStamp&) const = default;
};

// A custom sector owns its immutable copy. Stock arenas keep sharing all
// cached data. Borrow a Ground only for the duration of a query or a draw.
struct TerrainLayer {
    Terrain mesh;
    std::vector<Cover> cliffs;
    std::vector<TerrainStamp> stamps;
    std::unique_ptr<const detail::ShoreField> water;
    static constexpr int side=int(kLimit/5)+1;
    std::array<bool,side*side> roads{};
    explicit TerrainLayer(Arena a):mesh(coverFor(a)),cliffs(cliffsFor(a)) {
        if(hasTerrain(a)) mesh=terrainFor(a);
    }
    bool road(Vec3 p) const {
        const int x=int(std::round(p.x/10))+side/2,z=int(std::round(p.z/10))+side/2;
        return unsigned(x)<side && unsigned(z)<side && roads[z*side+x];
    }
};
struct Ground {
    Arena arena;
    const TerrainLayer* layer;
    constexpr Ground(Arena a,const TerrainLayer* data=nullptr):arena(a),layer(data) {}
    constexpr operator Arena() const { return arena; }
};
inline bool hasTerrain(Ground g) { return g.layer || hasTerrain(g.arena); }
inline const Terrain& terrainFor(Ground g) { return g.layer?g.layer->mesh:terrainFor(g.arena); }
inline const Layout& coverFor(Ground g) { return g.layer?g.layer->mesh.cover:coverFor(g.arena); }
inline const std::vector<Cover>& cliffsFor(Ground g) { return g.layer?g.layer->cliffs:cliffsFor(g.arena); }
inline bool touchesCliff(Ground g,Vec3 center,Vec3 half={}) {
    if(touchesCliff(g.arena,center,half)) return true;
    if(g.layer) for(size_t i=cliffsFor(g.arena).size();i<g.layer->cliffs.size();++i) {
        const auto& box=g.layer->cliffs[i];
        if(std::abs(center.x-box.center.x)<=half.x+box.half.x &&
           std::abs(center.z-box.center.z)<=half.z+box.half.z) return true;
    }
    return false;
}
inline float groundHeight(Ground g,Vec3 p) { return g.layer?g.layer->mesh.height(p):groundHeight(g.arena,p); }
inline Vec3 onGround(Ground g,Vec3 p) { p.y=groundHeight(g,p); return p; }
inline float waterDepth(Ground g,Vec3 p) {
    return g.layer && g.layer->water?g.layer->water->sample(p):waterDepth(g.arena,p);
}
inline Vec3 groundNormal(Ground g,Vec3 p,float span=Terrain::step) {
    if(!g.layer) return groundNormal(g.arena,p,span);
    const auto& terrain=g.layer->mesh;
    const Vec3 dx{span,0,0},dz{0,0,span};
    return normalize(Vec3{terrain.height(p-dx)-terrain.height(p+dx),2*span,
                          terrain.height(p-dz)-terrain.height(p+dz)});
}
} // namespace titan
