#include "client.hpp"
#include "sprites.hpp"
#include "core/random.hpp"

namespace tc {
namespace {
constexpr Vec3 up{0,1,0};
bool onScreen(const Camera& cam,Vec3 p) {
    if(cam.clipW(p)<Camera::minW) return false;
    const auto xy=cam.screen(p);
    return xy.x>=-16 && xy.x<=cam.width-cam.sidebar+16 && xy.y>=-16 && xy.y<=cam.height+16;
}

// Evaluate a jittered lattice in moving air coordinates. Every parcel has
// a stable identity while the camera pans or turns. No particle list grows
// with elapsed game time and an offscreen capture uses the same phase.
template<class Draw>
void parcels(const Camera& cam,Vec3 travel,float spacing,float altitude,int budget,Draw draw) {
    Aabb bounds;
    for(float x:{0.f,cam.width-cam.sidebar}) for(float y:{0.f,cam.height})
        for(float h:{-4.f,altitude}) bounds.add(cam.atHeight({x,y},h)-travel);
    const auto index=[&](float x){ return int(std::floor(x/spacing)); };
    const int zEnd=index(bounds.hi.z)+1,xEnd=index(bounds.hi.x)+1;
    for(int z=index(bounds.lo.z)-1;z<=zEnd && budget>0;++z)
        for(int x=index(bounds.lo.x)-1;x<=xEnd && budget>0;++x) {
            Rng rng(hash32(x,z,413u));
            const Vec3 p=travel+Vec3{(x+rng.unit())*spacing,0,(z+rng.unit())*spacing};
            if(draw(p,rng)) --budget;
        }
}

bool obstructed(const Battle& b,Vec3 p) {
    if(touchesCliff(b.arena,p)) return true;
    for(const auto& site:b.buildings) {
        const auto half=spec(site.type).half;
        if(std::abs(p.x-site.pos.x)<half.x && std::abs(p.z-site.pos.z)<half.z) return true;
    }
    const auto& lots=coverFor(b.arena);
    for(int i=0;i<citySiteCount;++i) {
        const auto& lot=lots[i];
        if(b.coverActive(i) && std::abs(p.x-lot.center.x)<lot.half.x &&
           std::abs(p.z-lot.center.z)<lot.half.z) return true;
    }
    return false;
}

// Water droplets spread from a fixed impact point even as the shower
// moves. Jitter the next impact within its cell to avoid a field of
// stationary blinking lights. The ground shader handles smaller puddles.
void impacts(const Battle& b,const Sprites& fx) {
    const auto& w=b.weather;
    if(w.rain<.08f) return;
    // Scale the spacing on open sea so a wide view does not exhaust
    // the budget on one side of the screen before reaching the other.
    const float gap=std::max(17.f,std::sqrt(fx.camera.span()*1.92f));
    parcels(fx.camera,{},gap,22.f,240,[&](Vec3 p,Rng& rng) {
        const float pulse=b.time*rng.range(1.34f,2.4f)+rng.unit();
        const float age=wrap(pulse,1.f);
        Rng drop(hash32(rng.next()^unsigned(pulse)));
        p.x+=drop.range(-6,6);
        p.z+=drop.range(-6,6);
        if(!b.canSee(0,p)) return false;
        const bool sea=waterDepth(b.arena,p)>1.5f;
        if(!sea) {
            if(w.water<.45f || b.currentSurface(p)!=Surface::Road) return false;
            p=onGround(b.arena,p);
        }
        if(!onScreen(fx.camera,p) || (!sea && obstructed(b,p))) return false;
        const float opacity=w.rain*smoothstep(0.f,.14f,age)*(1-age)*(sea?.48f:.28f*w.water);
        const float radius=(.25f+age)*drop.range(.83f,1.42f);
        fx.ring(p+up*.06f,radius,{.51f,.72f,.81f},opacity,b.night?.38f:.75f,drop.unit());
        return true;
    });
}

// Ground-hugging material travels more slowly than the high cloud layer.
// Maritime fog gathers along the banks. Dry winds lift soil in the fields
// and dunes, but never over the water or after the ground is saturated.
void banks(const Battle& b,const Sprites& fx,float gust) {
    const auto& w=b.weather;
    const bool arid=b.arena==Arena::Desert || b.arena==Arena::Canyon || b.arena==Arena::Breadbasket;
    const bool humid=b.arena==Arena::Flooded || b.arena==Arena::Autumn || b.arena==Arena::Jungle;
    const bool maritime=b.arena==Arena::Archipelago || b.arena==Arena::Wind;
    const float dust=arid?gust*(1-w.water)*(1-w.snow)*(1-w.rain):0.f;
    const float spray=maritime?gust:0.f;
    const float mist=(humid?.29f:0.f)+.38f*w.clouds+.37f*w.rain+.25f*w.water;
    const float spindrift=w.snow*gust;
    parcels(fx.camera,w.drift*.38f,61.f,28.f,48,[&](Vec3 p,Rng& rng) {
        if(!b.canSee(0,p)) return false;
        const float radius=rng.range(10.f,22.f);
        p=onGround(b.arena,p)+up*rng.range(1.4f,5.5f);
        if(!fx.visible(p,radius)) return false;
        const float distance=waterDepth(b.arena,p);
        const float bank=1-smoothstep(5.f,55.f,std::abs(distance));
        const float cycle=.5f+.5f*std::sin(b.time*rng.range(.21f,.54f)+rng.unit()*6.28f);
        const float dry=dust*smoothstep(0.f,20.f,-distance);
        const float wet=(mist*(humid?.55f:.22f)+bank*(mist*.47f+spray*.65f)+spindrift*.65f);
        const float opacity=std::max(wet,dry)*cycle*.17f;
        if(opacity<.012f) return false;
        const Vec3 tint=dry>wet?Vec3{.63f,.44f,.24f}:Vec3{.67f,.76f,.81f};
        fx.gas(p,radius,tint,opacity,0,rng.unit());
        return true;
    });
}
}

void Client::drawWeather(const Battle& active,const Camera& cam) {
    const auto& w=active.weather;
    const float seconds=active.time;
    const float strength=smoothstep(3.2f,8.6f,length(w.wind));
    const float precip=w.snowfall+w.rain;
    const Sprites fx(frame.sprites,cam);
    if(precip>.01f) {
        const bool snow=w.snowfall>0;
        const float gap=std::max(cam.width<1600?12.f:9.6f,std::sqrt(cam.span()*.22f));
        parcels(cam,w.drift*(snow?.71f:.55f),gap,88.f,2480,[&](Vec3 p,Rng& rng) {
            const float size=rng.range(.66f,1.42f);
            const float phase=wrap(rng.unit()+seconds*(snow?.069f:.42f)*size,1.f);
            const float t=seconds*1.67f+9.4f*rng.unit();
            p.y=(1-phase)*78.f;
            if(snow) {
                p.x+=.85f*std::sin(t);
                p.z+=.44f*std::cos(.71f*t);
            }
            if(!onScreen(cam,p) || !active.canSee(0,p)) return false;
            const float fade=smoothstep(0.f,.14f,phase)*(1-smoothstep(.82f,1.f,phase));
            const float opacity=precip*fade*rng.range(.28f,.86f)*(active.night?.55f:1.f);
            if(opacity<.02f) return false;
            if(snow) fx.glow(p,.52f*size,{.86f,.93f,1},2.1f*opacity);
            else fx.ribbon(p+(up*31.f-w.wind*.83f)*(.093f*size),p,.05f,{.60f,.74f,.86f},.78f*opacity,.5f);
            return true;
        });
    }
    impacts(active,fx);
    banks(active,fx,strength);
    const bool autumn=active.arena==Arena::Autumn;
    const bool straw=active.arena==Arena::Breadbasket;
    const float breeze=autumn?.33f+.67f*strength:strength;
    if(breeze<.04f) return;
    const bool organic=active.arena==Arena::Jungle || active.arena==Arena::Canyon;
    parcels(cam,w.drift*.81f,autumn?32.f:straw?39.f:48.f,24.f,160,[&](Vec3 p,Rng& rng) {
        const float t=seconds*rng.range(1.34f,2.68f)+rng.unit()*16;
        p.z+=std::sin(t*.72f)*1.8f;
        if(!onScreen(cam,p) || !active.canSee(0,p) || waterDepth(active.arena,p)>0 ||
           obstructed(active,p)) return false;
        const auto floor=onGround(active.arena,p);
        const float loft=.5f+.5f*std::sin(t*.84f);
        p=floor+up*(.43f+loft*loft*(1.f+breeze*7.7f));
        const float visibility=breeze*(1-.45f*precip)*(.51f+.45f*loft);
        const float size=rng.range(.44f,.98f);
        const bool leaf=organic || rng.unit()<.34f;
        const Vec3 tint=autumn?lerp(Vec3{.45f,.053f,.009f},Vec3{.91f,.52f,.044f},rng.unit()):
            straw?Vec3{.77f,.54f,.22f}:leaf?Vec3{.36f,.22f,.06f}:
            rng.unit()<.64f?Vec3{.62f,.60f,.54f}:Vec3{.24f,.32f,.36f};
        // A tumbling leaf or scrap of paper turns its edge to the viewer.
        const float face=.35f+.65f*std::abs(std::sin(t*2.51f));
        fx.billboard(Sprite::Chip,p,(autumn?.58f:straw?.32f:.42f)*size*face,tint,visibility,0,rng.unit(),t*1.7f);
        return true;
    });
}
} // namespace tc
