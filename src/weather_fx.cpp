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
        const bool sea=waterDepth(b.ground(),p)>1.5f;
        if(!sea) {
            if(w.water<.45f || b.currentSurface(p)!=Surface::Road) return false;
            p=onGround(b.ground(),p);
        }
        if(!onScreen(fx.camera,p) || (!sea && b.sheltered(p))) return false;
        const float opacity=w.rain*smoothstep(0.f,.14f,age)*(1-age)*(sea?.48f:.28f*w.water);
        const float radius=(.25f+age)*drop.range(.83f,1.42f);
        fx.ring(p+up*.06f,radius,{.51f,.72f,.81f},opacity,b.night?.38f:.75f,drop.unit());
        return true;
    });
}

// Match the travelling envelope in windPose, even as the camera turns.
float gustAt(Vec3 p,float seconds) {
    return .5f+.5f*std::sin(.037f*p.x+.022f*p.z-.83f*seconds);
}

// Petals start on the actual upper branches. The breeze sheds a few at a
// time. Evaluate a finite flight analytically so pauses and camera jumps
// never accumulate particles or make them change identity.
int fallingPetals(const Battle& b,const WorldData& world,const Sprites& fx,float breeze) {
    int count=0;
    for(std::size_t i=0;i<world.blossoms.size() && count<88;++i) {
        const auto crown=world.blossoms[i];
        if(!fx.visible(crown,48.f) || !b.canSee(0,crown)) continue;
        Rng rng(hash32(unsigned(i)+8403u));
        const float period=rng.range(4.2f,6.6f);
        const float phase=wrap(b.time/period+rng.unit(),1.f);
        const float angle=rng.range(0,6.28f)+b.time*2.7f;
        const float age=period*phase;
        const float gust=gustAt(crown,b.time-age);
        const float opacity=(.36f+.61f*gust)*smoothstep(0.f,.14f,phase)*
                            (1-smoothstep(.71f,1.f,phase))*(1-.56f*b.weather.rain);
        if(opacity<.04f) continue;
        // The small lateral eddy lets two adjacent trees shed separate
        // sprays while the dominant drift still follows the local wind.
        auto p=crown+b.weather.wind*(age*(.57f+.14f*gust));
        p.x+=1.17f*std::cos(angle);
        p.z+=1.94f*std::sin(.69f*angle);
        if(!onScreen(fx.camera,p) || !b.canSee(0,p)) continue;
        const float ground=std::max(0.f,groundHeight(b.ground(),p));
        p.y=lerp(crown.y+.54f,ground,phase)+.61f*std::sin(.93f*angle)+1.2f*gust*breeze;
        const auto hue=lerp(Vec3{1.f,.31f,.46f},Vec3{1.f,.87f,.9f},rng.unit());
        const float face=.59f+.41f*std::abs(std::cos(angle*1.52f));
        fx.billboard(Sprite::Chip,p,.39f*face,hue,opacity,0,rng.unit(),angle);
        ++count;
    }
    return count;
}

// Ground-hugging material travels more slowly than the high cloud layer.
// Maritime fog gathers along the banks. Dry winds lift soil in the fields
// and dunes, but never over the water or after the ground is saturated.
void banks(const Battle& b,const Sprites& fx,float gust,bool reduced) {
    const auto& w=b.weather;
    const bool arid=b.arena==Arena::Desert || b.arena==Arena::Canyon || b.arena==Arena::Breadbasket ||
                    b.arena==Arena::Giza;
    const bool humid=b.arena==Arena::Flooded || b.arena==Arena::Autumn || b.arena==Arena::Jungle ||
                     b.arena==Arena::Timberland || b.arena==Arena::Pripyat || b.arena==Arena::Blossom;
    const bool maritime=b.arena==Arena::Archipelago || b.arena==Arena::Wind || b.arena==Arena::Icebreaker;
    const bool yard=b.arena==Arena::Industrial || b.arena==Arena::Concrete || b.arena==Arena::Pripyat;
    const float dust=(arid?1.f:yard?.49f:0.f)*gust*(1-w.water)*(1-w.snow)*(1-w.rain);
    const float spray=maritime?gust:0.f;
    const float mist=(humid?.29f:0.f)+.38f*w.clouds+.37f*w.rain+.25f*w.water;
    const float spindrift=w.snow*gust;
    parcels(fx.camera,w.drift*.38f,reduced?83.f:61.f,28.f,reduced?16:48,[&](Vec3 p,Rng& rng) {
        if(!b.canSee(0,p)) return false;
        const float radius=rng.range(10.f,22.f);
        p=onGround(b.ground(),p)+up*rng.range(1.4f,5.5f);
        if(!fx.visible(p,radius)) return false;
        const float distance=waterDepth(b.ground(),p);
        const float bank=1-smoothstep(5.f,55.f,std::abs(distance));
        const float cycle=.5f+.5f*std::sin(b.time*rng.range(.21f,.54f)+rng.unit()*6.28f);
        const float dry=dust*smoothstep(0.f,20.f,-distance)*(.41f+1.12f*gustAt(p,b.time));
        const float wet=(mist*(humid?.55f:.22f)+bank*(mist*.47f+spray*.65f)+spindrift*.65f);
        const float valley=1.f-smoothstep(3.f,23.f,p.y);
        const float opacity=std::min(.24f,std::max(wet*(.8f+.7f*valley),dry)*cycle*.21f);
        if(opacity<.012f) return false;
        const Vec3 tint=dry>wet?(yard?Vec3{.42f,.39f,.344f}:Vec3{.63f,.44f,.24f}):Vec3{.67f,.76f,.81f};
        fx.gas(p,radius,tint,opacity,0,rng.unit());
        if(!reduced && wet>dry && valley>.35f)
            fx.gas(p+w.wind*1.6f+up*2.7f,radius*1.48f,tint,.39f*opacity,0,rng.unit());
        return true;
    });
}
}

void Client::drawWeather(const Battle& active,const Camera& cam,bool reduced) {
    const auto& w=active.weather;
    const float seconds=active.time;
    const float strength=smoothstep(3.2f,8.6f,length(w.wind));
    const float precip=w.snowfall+w.rain;
    const Sprites fx(frame,cam);
    // A storm cell stays in world space, including across pauses and
    // camera turns. One short local discharge, no screen-wide whiteout.
    if(w.rain>.52f) {
        const int cycle=int(seconds/17.f);
        Rng rng(hash32(cycle,int(active.arena),872u));
        const float age=seconds-17.f*cycle-rng.range(3.f,13.f);
        if(age>=0 && age<.48f) {
            Vec3 p=onGround(active.ground(),{rng.range(-220.f,220.f),0,rng.range(-220.f,220.f)});
            if(active.canSee(0,p) && fx.visible(p,108.f)) {
                const Vec3 tint{.55f,.74f,1.f};
                const float energy=w.rain*(1.f-smoothstep(.02f,.48f,age));
                fx.glow(p+up*9.f,51.f,tint,energy*1.6f);
                if(int(frame.scene.limits.x)<lampCount) {
                    const int index=int(frame.scene.limits.x++);
                    frame.scene.lamps[index]={{p+up*19.f,94.f},{tint*(19.f*energy),12.f/(94.f*94.f)}};
                }
                for(int j=0;j<14 && age<.21f;++j) {
                    const auto q=p+Vec3{rng.range(-4.f,5.f),7.f,rng.range(-4.f,4.f)};
                    fx.ribbon(p,q,.38f,tint,energy*8.f,.92f);
                    p=q;
                }
            }
        }
    }
    banks(active,fx,strength,reduced);
    if(reduced) return;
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
    const bool autumn=active.arena==Arena::Autumn;
    const bool straw=active.arena==Arena::Breadbasket;
    const bool blossom=active.arena==Arena::Blossom;
    const bool city=active.arena==Arena::Concrete || active.arena==Arena::Industrial ||
                    active.arena==Arena::Pier || active.arena==Arena::Pripyat;
    const bool sand=active.arena==Arena::Canyon || active.arena==Arena::Desert || active.arena==Arena::Giza;
    const bool icy=active.arena==Arena::Icebreaker || active.arena==Arena::Polar || w.snow>.7f;
    const float breeze=autumn || blossom?.33f+.67f*strength:city?.12f+.88f*strength:strength;
    if(breeze<.04f) return;
    const int petals=blossom?fallingPetals(active,world,fx,breeze):0;
    const float spacing=blossom?34.f:autumn?29.f:straw?35.f:city?41.f:43.f;
    parcels(cam,w.drift*.81f,spacing,24.f,160-petals,[&](Vec3 p,Rng& rng) {
        const float t=seconds*rng.range(1.34f,2.68f)+rng.unit()*16;
        const float gust=gustAt(p,seconds);
        p.x+=std::cos(t)*(.58f+gust*1.17f);
        p.z+=std::sin(t*.72f)*(1.8f+gust*2.3f);
        if(!onScreen(cam,p) || !active.canSee(0,p) || waterDepth(active.ground(),p)>0 ||
           active.sheltered(p)) return false;
        const auto floor=onGround(active.ground(),p);
        const float loft=.5f+.5f*std::sin(t*.84f);
        const float lift=icy || sand?1.52f:straw?3.5f:7.7f;
        p=floor+up*(.31f+loft*loft*(.8f+breeze*lift*(.35f+.81f*gust)));
        const float visibility=breeze*(1-.55f*precip)*(.58f+.4f*loft)*(.44f+.56f*gust);
        const float size=rng.range(.44f,.98f);
        const bool paper=city && (active.arena!=Arena::Pripyat || rng.chance(.38f));
        const Vec3 tint=blossom?lerp(Vec3{1.f,.32f,.48f},Vec3{1.f,.86f,.91f},rng.unit()):
            icy?Vec3{.76f,.91f,.98f}:
            sand?lerp(Vec3{.39f,.24f,.069f},Vec3{.82f,.62f,.36f},rng.unit()):
            paper?(rng.chance(.67f)?Vec3{.65f,.63f,.57f}:Vec3{.24f,.32f,.36f}):
            autumn || city?lerp(Vec3{.45f,.053f,.009f},Vec3{.91f,.52f,.044f},rng.unit()):
            straw?Vec3{.77f,.54f,.22f}:lerp(Vec3{.095f,.177f,.047f},Vec3{.38f,.25f,.062f},rng.unit());
        // A tumbling leaf or scrap of paper turns its edge to the viewer.
        const float face=.35f+.65f*std::abs(std::sin(t*2.51f));
        const float radius=paper?.73f:autumn?.59f:sand || icy?.23f:straw?.32f:.44f;
        fx.billboard(Sprite::Chip,p,radius*size*face,tint,visibility,0,rng.unit(),t*1.7f);
        return true;
    });
}
} // namespace tc
