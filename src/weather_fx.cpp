#include "client.hpp"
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
}

void Client::drawWeather(const Battle& active,const Camera& cam) {
    const auto& w=active.weather;
    const float seconds=active.time;
    const float strength=smoothstep(3.2f,8.6f,length(w.wind));
    const float precip=w.snowfall+w.rain;
    if(precip>.01f) {
        const bool snow=w.snowfall>0;
        const float gap=cam.width<1600?12.f:9.6f;
        parcels(cam,w.drift*(snow?.71f:.55f),gap,88.f,2800,[&](Vec3 p,Rng& rng) {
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
            const float opacity=precip*fade*rng.range(.28f,.86f);
            if(opacity<.02f) return false;
            const auto tip=cam.screen(p);
            if(snow) {
                const float r=std::clamp(cam.ppm(p)*size*.21f,.76f,2.1f);
                const Vec2 across{r,0},vertical{r*.22f,r*1.3f};
                hud.tri(tip-across,tip-vertical,tip+across,alpha(white,opacity));
                hud.tri(tip-across,tip+vertical,tip+across,alpha(white,opacity*.72f));
            } else {
                const auto tail=p+(up*31.f-w.wind*.61f)*(.081f*size);
                hud.line(cam.screen(tail),tip,std::clamp(size*.17f*cam.ppm(p),.74f,1.6f),
                         alpha(rgb(0xd0e6f4),opacity*.56f));
            }
            return true;
        });
    }
    if(strength<.04f) return;
    const bool organic=active.arena==Arena::Jungle || active.arena==Arena::Canyon;
    parcels(cam,w.drift*.81f,48.f,18.f,80,[&](Vec3 p,Rng& rng) {
        const float t=seconds*rng.range(1.34f,2.68f)+rng.unit()*16;
        p.z+=std::sin(t*.72f)*1.8f;
        if(!onScreen(cam,p) || !active.canSee(0,p) || waterDepth(active.arena,p)>0 ||
           obstructed(active,p)) return false;
        const auto floor=onGround(active.arena,p);
        const float loft=.5f+.5f*std::sin(t*.84f);
        p=floor+up*(.43f+loft*loft*(1.f+strength*7.7f));
        const float visibility=strength*(1-.45f*precip)*(.51f+.45f*loft);
        const float size=rng.range(.44f,.98f);
        const Vec3 fold{std::cos(t)*size,.31f*size*std::sin(t*2),std::sin(t)*size};
        const Vec3 wing=normalize(cross(fold,up))*(.69f*size*std::cos(2.51f*t))+
                        up*(.74f*size*std::sin(t*2.51f));
        const bool leaf=organic || rng.unit()<.34f;
        const auto color=leaf?rgb(0xd29446):rng.unit()<.64f?rgb(0xf4f0dc):rgb(0x91b3c2);
        const auto shadow=cam.screen(floor);
        hud.line(shadow,cam.screen(floor+fold),.38f*cam.ppm(p),alpha(rgb(0x12202b),visibility*.32f));
        const auto a=cam.screen(p-fold),b=cam.screen(p+fold);
        hud.tri(a,b,cam.screen(p+wing),alpha(color,visibility));
        hud.tri(a,b,cam.screen(p-wing*.81f-up*.23f),alpha(leaf?rgb(0x79502c):rgb(0xbab9ad),visibility));
        return true;
    });
}
} // namespace tc
