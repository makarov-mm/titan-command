#pragma once
#include "layout.hpp"
#include <algorithm>
#include <cmath>

namespace tc::obstacle_grid {
inline constexpr float binSize=32;
inline constexpr int binCount=int(2*titan::kLimit/binSize)+1;
inline int bin(float x) {return std::clamp(int((x+titan::kLimit)/binSize),0,binCount-1);}

// Visit bins crossed by the center line. Footprints include a hull margin
// on both sides of each seam. The predicate performs the exact 2D or 3D test.
template<class Blocks>
bool clear(const std::vector<std::vector<int>>& bins,titan::Vec3 a,titan::Vec3 b,Blocks blocks) {
    if(bins.empty()) return true;
    const auto delta=b-a;
    const float ax=std::abs(delta.x),az=std::abs(delta.z);
    const int sx=delta.x>0?1:-1, sz=delta.z>0?1:-1;
    int x=bin(a.x),z=bin(a.z);
    const int tx=bin(b.x),tz=bin(b.z);
    float toX=std::abs((x+(sx>0))*binSize-titan::kLimit-a.x);
    float toZ=std::abs((z+(sz>0))*binSize-titan::kLimit-a.z);
    for(;;) {
        for(int id:bins[z*binCount+x]) if(blocks(id)) return false;
        if(x==tx && z==tz) return true;
        if(x!=tx && (z==tz || toX*az<=toZ*ax)) {x+=sx;toX+=binSize;}
        else {z+=sz;toZ+=binSize;}
    }
}
} // namespace tc::obstacle_grid
