#pragma once
#include "arena/terrain.hpp"
#include <vector>

namespace titan {
enum class StreetKind { Light, Pole, Car, Fence };
struct StreetProp {
    StreetKind kind{};
    Vec3 pos{},half{};
    float side{};
    int cableTo=-1;
    bool omitted{}; // Preserve this slot even if an edit has displaced the prop.
    Vec3 head() const { return pos+Vec3{-side*2.7f,8.55f,0}; }
    float durability() const {
        return kind==StreetKind::Car ? 145.f : kind==StreetKind::Pole ? 110.f : 65.f;
    }
};

// Preserve shallow-water reeds and shoreline details on the stock coast.
// A new inlet, road or solid object takes priority over automatic scenery.
inline bool displacedScenery(Ground g,Vec3 p,Vec3 half) {
    if(!g.layer) return false;
    if(touchesPaintedRoad(g,p,half)) return true;
    if(g.layer->water) {
        const float depth=waterDepth(g,p);
        if(depth>-std::max(half.x,half.z) && depth>waterDepth(g.arena,p)) return true;
    }
    const auto overlaps=[&](const Cover& c) {
        return std::abs(c.center.x-p.x)<half.x+c.half.x &&
               std::abs(c.center.z-p.z)<half.z+c.half.z;
    };
    const auto& lots=coverFor(g);
    const auto& original=coverFor(g.arena);
    for(size_t i=0;i<lots.size();++i)
        if(lots[i].kind!=original[i].kind && overlaps(lots[i])) return true;
    const auto& rocks=cliffsFor(g);
    for(size_t i=cliffsFor(g.arena).size();i<rocks.size();++i)
        if(overlaps(rocks[i])) return true;
    return false;
}

// Street furniture is breakaway scenery. It has a ballistic target but
// never closes a lane in the traffic graph. Every backend and the simulation
// use the same positions and ordering, independently of camera or match seed.
inline std::vector<StreetProp> streetPlan(Ground ground) {
    // Select utility runs against the original map. Saves store the state
    // of each slot in this order, without a count or per-prop coordinates.
    const Arena arena=ground.arena;
    std::vector<StreetProp> result;
    const auto starts=deploymentSites(arena);
    // Keep breakable street object IDs and positions stable across objective edits.
    const auto wells=drillClearings(arena);
    const auto ores=mineralClearings(arena);
    const auto& lots=coverFor(arena);
    for(int lane=-2;lane<=2;++lane) for(int row=-3;row<3;++row) {
        const float axis=lane*200.f+13*int(arena);
        if(lane==0) continue; // Reserved for freight rails.
        const float z0=row*160.f+roadOffsetZ(arena)+75.f;
        const auto v=hash32(lane+3,row+4,int(arena)+17);
        for(float side:{-1.f,1.f}) {
            const float x=axis+side*11.9f;
            const Vec3 c{x,0,z0};
            auto closeTo=[&](Vec3 p,float w,float d) {
                return std::abs(c.x-p.x)<w+3.4f && std::abs(c.z-p.z)<d+29;
            };
            bool free=true;
            for(const auto& l:lots) if(closeTo(l.center,l.half.x+2,l.half.z+2)) free=false;
            for(auto p:starts) if(closeTo(p,54,55)) free=false;
            for(auto p:wells) if(closeTo(p,14,14)) free=false;
            for(auto p:ores) if(closeTo(p,21,21)) free=false;
            for(int i=-30;i<=30;i+=5) if(waterDepth(arena,{x,0,z0+i})>-5) free=false;
            if(!free) continue;
            auto add=[&](StreetKind kind,float z,Vec3 half,int wire=-1) {
                const auto p=onGround(ground,{x,0,z0+z});
                result.push_back({kind,p,half,side,wire,displacedScenery(ground,p,half)});
            };
            // A short utility span, yard fence, parked wreck and road light.
            const float sign=(v&1)?1.f:-1.f;
            const int next=int(result.size())+1;
            add(StreetKind::Pole,-25,{1.27f,5.55f,1.27f},next);
            add(StreetKind::Pole,25,{1.27f,5.55f,1.27f});
            add(StreetKind::Car,sign*14,{1.52f,1.17f,2.95f});
            add(StreetKind::Light,sign*2,{1.31f,4.52f,1.31f});
            add(StreetKind::Fence,-sign*12,{.71f,1.25f,6});
            break;
        }
    }
    return result;
}
} // namespace titan
