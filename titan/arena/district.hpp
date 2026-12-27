#pragma once
#include "arena/terrain.hpp"

namespace titan {
// Count only intact stories. Both the facade generator and the ballistic
// obstacle use these levels so an upper floor cannot keep blocking shots.
struct BlockLevels {
    float podium,rise,roof;
    int floors;
};
inline BlockLevels blockLevels(Arena arena,const Cover& c,int damage) {
    const float ground=groundHeight(arena,c.center),podium=.75f+ground;
    const int original=std::clamp(int((2*c.half.y-ground)/3.96f),2,7);
    const float rise=(2*c.half.y-podium)/original;
    const int floors=damage==2?std::max(1,original/3):damage==1?std::max(1,original-1):original;
    return {podium,rise,podium+rise*floors,floors};
}
inline Cover damagedPlot(Arena arena,Cover c,int damage,bool depot) {
    if(damage==0 || damage>=3) return c;
    if(depot) {
        if(damage==2) {
            const float floor=groundHeight(arena,c.center);
            c.center.y=c.half.y=.5f*(floor+.70f*(2*c.half.y-floor));
        }
    } else c.center.y=c.half.y=.5f*blockLevels(arena,c,damage).roof;
    return c;
}
} // namespace titan
