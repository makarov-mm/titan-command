#pragma once
#include "water.hpp"

namespace titan {

constexpr bool hasTerrain(Arena arena) {
    return arena==Arena::Jungle || arena==Arena::Desert;
}

// Shared by battlefield deployment and the terrain mesh. Both bays face inward.
inline constexpr std::array<Vec3,2> foundrySites{{{0,0,104}, {33,0,-100}}};

// The mesh, foot placement and projectile sweeps use the same two triangles
// per cell. Build once per landscape, independently of renderer lifetime.
struct Terrain {
    static constexpr int cells=120;
    static constexpr float step=2*kLimit/cells;
    std::array<std::array<float,cells+1>,cells+1> grid{};
    float peak{};
    Layout cover;

    static float elevation(float x,float z,Arena arena) {
        if (arena==Arena::Desert) {
            // Wind bends long crests across the approaches. Skew the wave
            // towards the lee side and leave broad troughs between dunes.
            const float phase=.079f*(z+.29f*x+9*std::sin(.039f*x));
            const float ridge=.5f+.5f*std::cos(phase-2.67f+.23f*std::sin(phase-2.67f));
            const float amplitude=9.6f+2.6f*std::cos(x*.046f-z*.013f);
            return amplitude*ridge+1.6f*std::sin(x*.066f+z*.023f)-.65f;
        }
        // Separate round knolls with lower, damp passages in the forest.
        float y=-1.25f;
        for (const Vec3 hill : {Vec3{9,13,39}, {-63,11,9}, {67,12,79}, {-49,9,83},
                               {49,14,-49}, {-25,12,-70}, {95,8,-2}, {-85,9,-77}}) {
            const float r2=sq((x-hill.x)/23)+sq((z-hill.z)/20);
            y+=hill.y*std::exp(-.5f*r2);
        }
        return y+.78f*std::sin(.093f*x)*std::cos(.085f*z);
    }

    explicit Terrain(Arena arena):cover(layouts[std::size_t(arena)]) {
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
        for (Vec3 site:foundrySites) {
            const float rear=9+step;
            const float pad=std::min(height(site),.38f*(kLimit-std::abs(site.z)-rear));
            const float facing=site.z>0?-1.f:1.f;
            for (int j=0;j<=cells;++j) for (int i=0;i<=cells;++i) {
                const float x=i*step-kLimit,z=j*step-kLimit;
                const float forward=(z-site.z)*facing;
                const float outside=std::max({std::abs(x-site.x)-14-step,
                                              forward-18-step,-forward-rear});
                if (outside>=14) continue;
                const float target=std::min(pad,.38f*(kLimit-std::abs(z)));
                grid[j][i]=lerp(target,grid[j][i],smoothstep(0.f,14.f,outside));
            }
        }
        // Taper hills and dunes into a level foreshore. Two metres of flat
        // bank keep water level across both triangles of every shoreline cell.
        for(int j=0;j<=cells;++j) for(int i=0;i<=cells;++i) {
            const Vec3 p{i*step-kLimit,0,j*step-kLimit};
            grid[j][i]*=smoothstep(3.f,21.f,-waterDepth(arena,p));
        }
        for (const auto& row:grid) peak=std::max(peak,*std::max_element(row.begin(),row.end()));
        // Extend masonry into the hillside. A single level roof stays aligned
        // with its collision box even when opposite walls meet different grades.
        for (auto& c:cover) {
            float roof=height(c.center)+2*c.half.y;
            for (int j=0;j<=cells;++j) for (int i=0;i<=cells;++i)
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
    if (arena==Arena::Jungle) {
        static const Terrain jungle(Arena::Jungle);
        return jungle;
    }
    static const Terrain desert(Arena::Desert);
    return desert;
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

} // namespace titan
