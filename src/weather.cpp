#include "battle.hpp"
#include <cmath>

namespace tc {
namespace {
// Times in simulation seconds. A second shower only develops where there
// is moisture left in the returning band of cloud over the lowlands.
struct Climate {
    float period, arrival, rain, drainage, shower, wind, sky;
};
constexpr Climate climate(Arena arena) {
    switch(arena) {
        case Arena::Polar:       return {269,38,0,226,0,1,.18f};
        case Arena::Wind:        return {257,38,0,226,0,1.27f,.18f};
        case Arena::Desert:      return {287,38,0,0,0,1.27f,.18f};
        case Arena::Canyon:      return {275,38,.63f,158,0,1,.18f};
        case Arena::Industrial:  return {263,29,.81f,196,0,.89f,.34f};
        case Arena::Autumn:      return {291,22,.72f,221,.32f,1.14f,.29f};
        case Arena::Flooded:     return {249,18,1,230,.66f,.81f,.36f};
        case Arena::Concrete:    return {271,41,.92f,184,0,.77f,.24f};
        case Arena::Breadbasket: return {307,51,.77f,168,0,1.19f,.12f};
        case Arena::Archipelago: return {241,47,1,170,.92f,1.3f,.14f};
        case Arena::Blossom:     return {272,31,.74f,196,0,.93f,.18f};
        case Arena::Giza:        return {289,43,0,180,0,1.4f,.12f};
        case Arena::Timberland:  return {263,25,.86f,215,.46f,1.03f,.25f};
        case Arena::Icebreaker:  return {284,28,0,226,0,1.29f,.19f};
        case Arena::Pripyat:     return {253,18,.96f,228,.37f,.87f,.39f};
        default:                 return {251,38,1,201,0,1,.18f};
    }
}
}

Weather weatherAt(Arena arena,int ticks,WeatherMode mode) {
    using titan::smoothstep;
    const auto local=climate(arena);
    const float seconds=float(ticks)/tickRate;
    // Sample the clock directly. Joining a game or restoring a checkpoint
    // never needs to replay an accumulator or restore a random seed.
    const float t=std::fmod(seconds,local.period);
    const auto front=[&](float a,float b,float c,float d) {
        return smoothstep(a,b,t)*(1-smoothstep(c,d,t));
    };
    const bool polar=arena==Arena::Polar || arena==Arena::Icebreaker, cape=arena==Arena::Wind;
    const bool cold=polar || cape;
    const bool desert=arena==Arena::Desert || arena==Arena::Giza;
    Weather w;
    const float overcast=front(std::max(0.f,local.arrival-25),60,78,123);
    const float broken=front(152,176,183,224);
    const float band=overcast+.67f*broken;
    if(mode==WeatherMode::Clear) {
        w.clouds=.07f+.11f*band;
    } else if(mode==WeatherMode::Rain || mode==WeatherMode::Snow) {
        // A fixed forecast starts in progress. Vary the density and
        // lag the surface response behind the strongest gusts.
        w.clouds=.68f+.30f*band;
        const float amount=.63f+.37f*band;
        const float cover=.72f+.28f*(front(30,89,102,151)+.55f*front(158,194,203,236));
        if(mode==WeatherMode::Rain) {
            w.rain=amount;
            w.water=cover;
        } else {
            w.snowfall=amount;
            w.snow=cover;
        }
    } else {
        w.clouds=local.sky+overcast*(desert?.32f:.94f-local.sky)+broken*(.33f+.28f*local.shower);
        const float precip=front(local.arrival,61,83,100);
        if(cold) {
            w.snowfall=precip;
            // Full accumulation outlasts the last flakes. Sun breaks through
            // first, then runoff peaks as the snow line recedes.
            const float blanket=front(42,93,102,165);
            w.snow=polar?.44f+.56f*blanket:blanket;
            w.water=front(102,151,157,226)*(polar?.88f:1.f);
        } else if(!desert) {
            w.rain=precip*local.rain+local.shower*front(158,175,182,199);
            // Renew puddles from their current level. Adding the two
            // amounts directly would over-saturate a slow-draining plain.
            const float wet=front(60,92,107,local.drainage)*local.rain;
            w.water=wet+(1-wet)*local.shower*front(167,189,193,232);
        }
    }
    w.sun=1-smoothstep(.22f,.94f,w.clouds);

    // Integrate the sinusoidal wind analytically. Multiplying the current
    // speed by time would make the cloud map jump when the wind changes.
    const float a=.119f*seconds+.82f*int(arena), b=.257f*seconds+1.35f;
    const float c=.098f*seconds+.5f*int(arena);
    const float strength=local.wind;
    w.wind=Vec3{4.8f+2.42f*titan::syncmath::cos(a)+1.08f*titan::syncmath::cos(b),0,-1.45f+2.78f*titan::syncmath::cos(c)}*strength;
    w.drift=Vec3{4.8f*seconds+(2.42f/.119f)*titan::syncmath::sin(a)+(1.08f/.257f)*titan::syncmath::sin(b),
                 0,-1.45f*seconds+(2.78f/.098f)*titan::syncmath::sin(c)}*strength;
    return w;
}
} // namespace tc
