#include "battle.hpp"
#include <cmath>

namespace tc {
Weather weatherAt(Arena arena,int ticks) {
    using titan::smoothstep;
    const float seconds=float(ticks)/tickRate;
    // A front has distinct arrival, precipitation, thaw and drainage
    // phases. Small differences in its return time change how the front
    // lines up with the wind, even on a long match on a single map.
    const bool polar=arena==Arena::Polar, cape=arena==Arena::Wind;
    const bool cold=polar || cape;
    const bool desert=arena==Arena::Desert;
    const bool canyon=arena==Arena::Canyon;
    const float period=polar?269.f:cape?257.f:desert?287.f:canyon?275.f:251.f;
    const float t=std::fmod(seconds,period);
    const auto front=[&](float a,float b,float c,float d) {
        return smoothstep(a,b,t)*(1-smoothstep(c,d,t));
    };
    Weather w;
    const float overcast=front(13,60,78,123);
    const float broken=front(152,176,183,224);
    w.clouds=.18f+overcast*(desert?.32f:.76f)+broken*.33f;
    w.sun=1-smoothstep(.22f,.94f,w.clouds);
    const float precip=front(38,61,83,100);
    if(cold) {
        w.snowfall=precip;
        // Full accumulation outlasts the last flakes. Sun breaks through
        // first, then runoff peaks as the snow line recedes.
        const float blanket=front(42,93,102,165);
        w.snow=polar?.44f+.56f*blanket:blanket;
        w.water=front(102,151,157,226)*(polar?.88f:1.f);
    } else if(!desert) {
        const float amount=canyon?.63f:1.f;
        w.rain=precip*amount;
        w.water=front(60,92,107,canyon?158.f:201.f)*amount;
    }

    // Integrate the sinusoidal wind analytically. Multiplying the current
    // speed by time would make the cloud map jump when the wind changes.
    const float a=.119f*seconds+.82f*int(arena), b=.257f*seconds+1.35f;
    const float c=.098f*seconds+.5f*int(arena);
    const float strength=desert || cape?1.27f:1.f;
    w.wind=Vec3{4.8f+2.42f*std::cos(a)+1.08f*std::cos(b),0,-1.45f+2.78f*std::cos(c)}*strength;
    w.drift=Vec3{4.8f*seconds+(2.42f/.119f)*std::sin(a)+(1.08f/.257f)*std::sin(b),
                 0,-1.45f*seconds+(2.78f/.098f)*std::sin(c)}*strength;
    return w;
}
} // namespace tc
