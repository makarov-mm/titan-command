#pragma once
#include "layout.hpp"
#include <limits>
#include <vector>

namespace titan {
// A coast is a north-to-south polyline. X is measured towards the seaward
// edge, so the same signed-distance query also describes the western shores.
struct Coast {
    float side;
    std::array<Vec2,10> bank;
    std::array<Vec3,2> islands; // Center X, radius, center Z in coastal coordinates.
};
// The chart coordinates are in five-metre units. Keep the same headlands
// and island outlines when changing the size of the playable square.
inline constexpr auto coasts=[] {
    std::array<Coast,arenaCount> result{{
    // Pier 07: dredged basins and a long container quay.
    {1, {{{62,-120},{62,-53},{76,-52},{76,-24},{54,-23},
          {54,11},{80,12},{80,47},{64,48},{64,120}}}, {{{91,9,-9},{0,0,0}}}},
    // Red Canyon: a reservoir wraps the tips of the sandstone spurs.
    {-1, {{{44,-120},{43,-76},{71,-49},{73,-34},{46,-17},
           {49,1},{66,24},{72,38},{56,66},{56,120}}}, {{{88,10,-16},{91,8,66}}}},
    // Polar Station: a narrow sound opens into a split channel between floes.
    {1, {{{63,-120},{63,-71},{76,-46},{69,-26},{54,-15},
          {49,16},{57,34},{80,49},{59,72},{59,120}}}, {{{83,13,10},{94,8,-63}}}},
    // Jungle Ruins: two peninsulas shelter the mouths of an inland lagoon.
    {1, {{{60,-120},{62,-72},{79,-43},{70,-24},{56,-9},
          {54,15},{37,40},{43,53},{62,73},{62,120}}}, {{{86,12,35},{92,9,-4}}}},
    // Wind Cape: a headland breaks up the western approach to the batteries.
    {-1, {{{44,-120},{44,-79},{63,-66},{75,-40},{74,-22},
           {50,-7},{48,14},{78,44},{62,72},{58,120}}}, {{{85,10,5},{88,9,-86}}}},
    // Sahara: a flooded wadi with a sandbar and a shallow southern elbow.
    {-1, {{{46,-120},{46,-77},{71,-51},{81,-35},{62,-18},
           {54,2},{39,18},{44,32},{66,62},{66,120}}}, {{{78,13,21},{89,7,44}}}}
    }};
    for(auto& c:result) {
        for(auto& p:c.bank) p=p*(kLimit/120.f);
        for(auto& p:c.islands) p=p*(kLimit/120.f);
    }
    return result;
}();

namespace detail {
inline float shoreDistance(const Coast& coast,float x,float z) {
    Vec2 p{coast.side*x,z};
    float nearest=std::numeric_limits<float>::max();
    bool wet=false;
    Vec2 a=coast.bank[0];
    for(size_t i=1;i<coast.bank.size();++i) {
        const auto b=coast.bank[i],d=b-a;
        const Vec2 delta=p-a;
        const float t=saturate(dot(delta,d)/dot(d,d));
        const Vec2 off=delta-d*t;
        nearest=std::min(nearest,dot(off,off));
        if(z>=a.y && z<=b.y) wet=p.x>lerp(a.x,b.x,(z-a.y)/d.y);
        a=b;
    }
    float distance=std::sqrt(nearest)*(wet?1.f:-1.f);
    for(Vec3 island:coast.islands) if(island.y>0)
        distance=std::min(distance,length(p-Vec2{island.x,island.z})-island.y);
    return distance;
}
// The one-metre scalar field is shared by the mesh, pathfinder, HUD and
// placement. Interpolation also rounds the inside edges of sharp dock cuts.
struct ShoreField {
    static constexpr int n=int(2*kLimit)+1;
    std::vector<float> values;
    explicit ShoreField(const Coast& coast):values(n*n) {
        for(int z=0;z<n;++z) for(int x=0;x<n;++x)
            values[z*n+x]=shoreDistance(coast,x-kLimit,z-kLimit);
    }
    float sample(Vec3 p) const {
        const float u=std::clamp(p.x+kLimit,0.f,2*kLimit);
        const float v=std::clamp(p.z+kLimit,0.f,2*kLimit);
        const int x=std::min(int(u),n-2), z=std::min(int(v),n-2);
        const float* q=&values[z*n+x];
        return lerp(lerp(q[0],q[1],u-x),lerp(q[n],q[n+1],u-x),v-z);
    }
};
} // namespace detail

// Horizontal distance from the bank in metres. Positive is open water.
// Water surfaces are at world Y=0, including in the two heightfield maps.
inline float waterDepth(Arena arena,Vec3 p) {
    static const std::array<detail::ShoreField,arenaCount> fields{
        detail::ShoreField(coasts[0]),detail::ShoreField(coasts[1]),detail::ShoreField(coasts[2]),
        detail::ShoreField(coasts[3]),detail::ShoreField(coasts[4]),detail::ShoreField(coasts[5])};
    return fields[std::size_t(arena)].sample(p);
}
// The shore is bilinear in each one-metre cell, so along a straight
// segment its signed distance is quadratic. Test the endpoints and interior
// minimum of each crossed interval. A fixed sample step misses grazing turns.
inline bool clearsShore(Arena arena,Vec3 a,Vec3 b,float sign,float radius) {
    Vec3 d=b-a;
    d.y=0;
    const float span=length(d);
    const float start=sign*waterDepth(arena,a)-radius;
    if(start<-.00002f) return false;
    if(span<.0001f) return sign*waterDepth(arena,b)-radius>=-.00002f;
    const Vec3 v=d/span;
    auto gap=[&](float t){return sign*waterDepth(arena,a+v*t)-radius;};
    auto exitDistance=[](float pos,float speed) {
        if(std::abs(speed)<.000001f) return 1.e6f;
        const float edge=speed>0?std::floor(pos+.00002f)+1:std::ceil(pos-.00002f)-1;
        return (edge-pos)/speed;
    };
    float t=0,lo=start;
    while(t<span) {
        // Each component of the interpolated distance gradient is at most
        // one. Away from the bank, skip whole cells conservatively.
        if(lo>2.f) {
            t+=lo*.65f;
            if(t>=span) return true;
            lo=gap(t);
            continue;
        }
        const Vec3 p=a+v*t;
        const float step=std::min(exitDistance(p.x,v.x),exitDistance(p.z,v.z));
        const float end=std::min(span,t+std::max(.0001f,step));
        const float hi=gap(end);
        if(hi<-.00002f) return false;
        const float mid=gap((t+end)*.5f);
        const float quadratic=2*(lo+hi-2*mid);
        const float slope=hi-lo-quadratic;
        if(quadratic>0 && slope<0 && -slope<2*quadratic &&
           lo-slope*slope/(4*quadratic)<0) return false;
        t=end;
        lo=hi;
    }
    return true;
}
} // namespace titan
