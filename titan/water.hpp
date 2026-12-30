#pragma once
#include "layout.hpp"
#include <limits>
#include <vector>
#include <utility>

namespace titan {
struct Inlet {
    // Metres in coastal coordinates. Rounded cuts form river mouths, canals
    // and sheltered basins on both sides of the centre line.
    float x,z,halfX,halfZ,radius;
};
// A coast is a north-to-south polyline. X is measured towards the seaward
// edge, so the same signed-distance query also describes the western shores.
struct Coast {
    float side;
    std::array<Vec2,10> bank;
    std::array<Vec3,10> islands; // Center X, radius, center Z in coastal coordinates.
    std::array<Inlet,5> inlets{};
    bool floes{};
};
// Banks and islands are charted in five-metre units. Inlets use world
// metres so their ends line up with streets and harbor buildings.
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
           {54,2},{39,18},{44,32},{66,62},{66,120}}}, {{{78,13,21},{89,7,44}}}},
    // Steelworks. Two loading arms and an enclosed turning basin.
    {-1, {{{68,-120},{68,-58},{81,-57},{81,-21},{62,-20},
           {62,16},{75,17},{75,59},{60,60},{60,120}}}, {{{91,10,3},{98,6,-82}}},
        {{{211,10,124,30,4},{260,-66,75,21,4}}}},
    // Autumn river: wooded bends and gravel spits.
    {1, {{{51,-120},{51,-75},{68,-42},{63,-25},{46,-12},
          {58,5},{74,23},{78,41},{63,76},{63,120}}}, {{{92,11,45},{86,8,-35},{76,6,-91}}}},
    // Inundated city blocks, with two side streets open to patrol boats.
    {1, {{{62,-120},{62,-71},{76,-70},{76,-17},{51,-16},
          {51,19},{68,20},{68,59},{56,60},{56,120}}}, {{{79,8,-4},{95,11,65}}},
        {{{52,26,267,26,5},{133,-310,282,29,6},{161,315,212,25,5},
          {-155,-43,23,76,6},{70,-236,21,80,5}}}},
    // Concrete embankments stepped around the canal district.
    {-1, {{{73,-120},{73,-60},{57,-59},{57,-23},{82,-22},
           {82,13},{69,14},{69,66},{75,67},{75,120}}}, {{{98,8,-1},{86,8,-44}}},
        {{{274,314,114,19,4},{266,-330,110,20,4}}}},
    // Low agricultural terraces overlooking a broad river.
    {-1, {{{62,-120},{62,-76},{78,-42},{74,-19},{56,-10},
           {52,5},{65,17},{79,38},{57,76},{57,120}}}, {{{80,9,0},{95,11,46},{86,7,88}}}},
    // Island chain. Three navigable sounds leave narrow land connections
    // between the four peninsulas and the western supply road.
    {1, {{{42,-120},{42,-76},{34,-53},{53,-30},{49,-17},
          {32,7},{52,28},{55,45},{40,77},{40,120}}},
        {{{78,13,8},{81,18,-41},{76,16,-92},{90,14,-85},{101,9,-11},
          {100,13,34},{80,15,54},{69,10,59},{79,18,95},{95,11,99}}},
        {{{20,35,245,39,39},{75,-322,170,41,41},{70,335,188,32,32}}}},
    // Blossom Pass. The temple lake wraps around a rocky island.
    {1, {{{55,-120},{55,-72},{73,-42},{64,-23},{40,-9},
          {36,6},{52,19},{77,40},{62,76},{62,120}}}, {{{72,14,0},{94,8,47},{91,7,-54}}}},
    // Giza Plateau. A channel separates the riverbank from two long sandbars.
    {-1, {{{62,-120},{62,-80},{69,-57},{64,-35},{57,-17},
          {60,4},{69,24},{72,50},{57,76},{57,120}}}, {{{87,10,8},{94,8,-33},{79,7,-64},{99,9,47}}}},
    // Timberland. The western log boom floats in a deep sawmill inlet.
    {-1, {{{50,-120},{50,-80},{76,-43},{70,-24},{54,-13},
           {49,8},{77,29},{74,49},{64,73},{64,120}}}, {{{87,12,16},{96,9,-38}}},
        {{{170,-28,152,23,20}}}},
    // Icebreaker. A sheltered sound winds through grounded glacier fragments.
    {1, {{{54,-120},{54,-73},{69,-48},{47,-29},{43,-17},
          {31,2},{53,19},{64,40},{48,74},{48,120}}},
        {{{79,11,-4},{90,11,-83},{72,7,-61},{99,8,-28},{65,8,18},
          {97,10,33},{81,9,59},{96,13,91},{65,6,103}}}},
    // Pripyat. A disused cooling canal ends below the apartment blocks.
    {1, {{{66,-120},{66,-75},{74,-58},{74,-28},{52,-27},
          {52,20},{78,21},{78,55},{61,71},{61,120}}}, {{{85,10,-3},{99,6,57}}},
        {{{142,36,140,21,5}}}}
    }};
    result[std::size_t(Arena::Icebreaker)].floes=true;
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
    for(auto cut:coast.inlets) {
        if(!cut.halfX) break;
        const float u=std::abs(p.x-cut.x)-cut.halfX+cut.radius;
        const float v=std::abs(p.y-cut.z)-cut.halfZ+cut.radius;
        const float edge=std::min(0.f,std::max(u,v))+length(Vec2{std::max(0.f,u),std::max(0.f,v)});
        distance=std::max(distance,cut.radius-edge);
    }
    unsigned index=0;
    for(Vec3 island:coast.islands) {
        if(!island.y) break;
        const auto d=p-Vec2{island.x,island.z};
        float edge=length(d)-island.y;
        // Fractured ice is clipped from the charted circle. Each fracture
        // is a unit half-plane so the distance bound in clearsShore holds.
        // Keep the channel at least as wide as the original survey.
        if(coast.floes && edge<distance) {
            constexpr Vec2 axes[]={{1,0},{.8f,.6f},{.28f,.96f},{-.6f,.8f},{-1,0},
                                   {-.8f,-.6f},{-.28f,-.96f},{.6f,-.8f}};
            constexpr float extent[]={.87f,.62f,.93f,.74f,.99f,.77f,.68f,.84f,.94f,.7f,.91f};
            unsigned face=index*5;
            for(auto axis:axes) edge=std::max(edge,dot(d,axis)-island.y*extent[face++%std::size(extent)]);
        }
        ++index;
        distance=std::min(distance,edge);
    }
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
inline ShoreField makeShore(Arena arena) {return ShoreField(coasts[std::size_t(arena)]);}
} // namespace detail

// Horizontal distance from the bank in metres. Positive is open water.
// Water surfaces are at world Y=0 on every landscape.
inline float waterDepth(Arena arena,Vec3 p) {
    return arenaData<detail::makeShore>(arena).sample(p);
}
// The shore is bilinear in each one-metre cell, so along a straight
// segment its signed distance is quadratic. Test the endpoints and interior
// minimum of each crossed interval. A fixed sample step misses grazing turns.
template<class Landscape>
inline bool clearsShore(Landscape arena,Vec3 a,Vec3 b,float sign,float radius) {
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
