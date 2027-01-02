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

// Sample a fixed network of storm cells in world space. Branches keep
// their shape through the return stroke, including after a camera turn.
void discharge(const Sprites& fx,Vec3 start,Vec3 end,Rng& rng,float energy,bool reduced) {
    constexpr Vec3 blue{.27f,.49f,1.f},white{.83f,.94f,1.f};
    const int steps=reduced?18:24;
    auto segment=[&](Vec3 a,Vec3 b,float size,float power) {
        // Hold the longitudinal UV at the bright end of the streak.
        fx.ribbon(a,b,3.8f*size,blue,power*.71f,1,Sprite::Streak,{1,1});
        fx.ribbon(a,b,.62f*size,white,power*6.2f,1,Sprite::Streak,{1,1});
    };
    Vec3 p=start;
    const Vec3 kink{rng.range(-15,15),0,rng.range(-12,12)};
    for(int i=1;i<=steps;++i) {
        const float u=float(i)/steps;
        Vec3 q=lerp(start,end,u)+kink*std::sin(u*6.28f);
        q+=Vec3{rng.range(-3,3),rng.range(-1,1),rng.range(-3,3)};
        if(i==steps) q=end;
        segment(p,q,1.f,energy);
        if(i%6==5) {
            Vec3 fork=p;
            const float sign=(i/6)%2?1.f:-1.f;
            const Vec3 dir{sign*rng.range(3.f,6.f),-2.8f,-sign*rng.range(1.f,4.f)};
            for(int j=0;j<5;++j) {
                const auto next=fork+dir+Vec3{rng.range(-3,3),rng.range(-1,1),rng.range(-3,3)};
                if(next.y<start.y && end.y>start.y+40.f) break;
                segment(fork,next,.48f,energy*(.48f-.093f*j));
                fork=next;
            }
        }
        p=q;
    }
}

void storm(const Battle& b,const Sprites& fx,Uniforms& scene,bool reduced) {
    if(b.weather.rain<=.52f) return;
    const int cycle=int(b.time/13.f);
    Rng clock(hash32(cycle,int(b.arena),872u));
    const float t=b.time-13.f*cycle;
    const float strike=clock.range(2.2f,6.1f);
    const float sheet=strike+clock.range(3.6f,5.9f);
    if(t<strike-2.1f || t>sheet+.88f) return;
    const float intensity=smoothstep(.52f,.87f,b.weather.rain);
    constexpr Vec3 tint{.54f,.72f,1.f};
    // Keep the strongest local weather light even in a busy firefight.
    PointLight light{};
    float best=0;
    for(int z=-2;z<=2;++z) for(int x=-2;x<=2;++x) {
        // Stagger adjacent cells so a wide shot never shows a grid of bolts.
        const int slot=std::abs(x%2)+2*std::abs(z%2);
        const float local=t+.69f*slot;
        const bool cloud=local>strike+2.f;
        const float age=local-(cloud?sheet:strike);
        const unsigned seed=clock.next();
        if(age<0 || age>.88f) continue;
        const float pulse=cloud?smoothstep(0.f,.11f,age)*(1-smoothstep(.15f,.84f,age)):
            (1-smoothstep(.04f,.36f,age))+.43f*smoothstep(.12f,.18f,age)*(1-smoothstep(.2f,.57f,age));
        const float energy=pulse*intensity;
        if(energy<.015f) continue;
        Rng rng(hash32(x,z,seed));
        Vec3 p{x*258.f+rng.range(-81,81),0,z*258.f+rng.range(-81,81)};
        if(!b.canSee(0,p)) continue;
        p.y=std::max(0.f,groundHeight(b.ground(),p));
        const auto top=p+up*rng.range(69,92);
        const Vec3 end=top+Vec3{rng.range(-25,25),0,rng.range(-22,22)};
        const auto source=cloud?top:p+up*23.f;
        const float radius=cloud?255.f:152.f;
        if(!fx.visible(source,radius)) continue;
        const float score=energy*radius/(32.f+length(source-fx.camera.focus));
        if(score>best) {
            best=score;
            light={{source,radius},{tint*(energy*(cloud?6.6f:20.f)),(cloud?2.f:8.f)/(radius*radius)}};
        }
        if(cloud) {
            // Diffuse sheet lightning with a short, embedded horizontal channel.
            fx.glow(top,71.f,tint,energy*.56f);
            fx.glow(end+Vec3{39,0,-15},53.f,tint,energy*.38f);
            if(age<.4f && fx.visible(top,98.f))
                discharge(fx,top-Vec3{41,0,0},end+Vec3{53,7,-24},rng,energy*.23f,reduced);
        } else {
            fx.glow(p+up*2.f,13.f,tint,energy*2.2f);
            fx.glow(end,43.f,tint,energy*.8f);
            if(age<.32f && fx.visible(p+up*41.f,82.f))
                discharge(fx,p,end,rng,energy,reduced);
        }
    }
    if(best>0) {
        const int cap=reduced?int(reducedLamps):lampCount;
        const int index=std::min(int(scene.limits.x),cap-1);
        scene.lamps[index]=light;
        scene.limits.x=float(index+1);
    }
}

// Release leaves from authored crowns. Subtract the integrated wind at
// takeoff so a change of wind speed never teleports a leaf in flight.
int leaves(const Battle& b,const WorldData& world,const Sprites& fx,float gust,bool reduced) {
    if(world.crowns.empty() || b.weather.snow>.54f || b.arena==Arena::Blossom) return 0;
    const bool autumn=b.arena==Arena::Autumn || b.arena==Arena::Pripyat;
    const int budget=reduced?24:72;
    int count=0;
    for(auto crown:world.crowns) {
        if(count>=budget) break;
        if(!fx.visible(crown,42) || !b.canSee(0,crown)) continue;
        Rng rng(hash32(int(crown.x*23),int(crown.z*23),7123));
        const float density=(autumn?.69f:.29f)+.28f*gust;
        const float visibility=smoothstep(0.f,.16f,density-rng.unit());
        if(visibility==0) continue;
        const float period=rng.range(3.8f,6.2f);
        const float phase=wrap(b.time/period+rng.unit(),1.f);
        const float age=period*phase, a=age*3.1f+rng.range(0,6.28f);
        const int takeoff=std::max(0,int((b.time-age)*tickRate));
        const auto launch=weatherAt(b.arena,takeoff);
        Vec3 drift=b.weather.drift-launch.drift;
        if(age>b.time) drift+=launch.wind*(age-b.time);
        Vec3 p=crown+drift*rng.range(.54f,.86f);
        p.x+=1.38f*std::cos(a);
        p.z+=1.9f*std::sin(a*.71f);
        const float floor=std::max(0.f,groundHeight(b.ground(),p));
        p.y=lerp(crown.y,floor,phase)+.61f*std::sin(a*1.3f);
        if(p.y<floor || !onScreen(fx.camera,p) || !b.canSee(0,p)) continue;
        const float alpha=visibility*smoothstep(0.f,.1f,phase)*(1-smoothstep(.82f,1.f,phase));
        const Vec3 tint=autumn?lerp(Vec3{.63f,.09f,.012f},Vec3{1,.67f,.06f},rng.unit()):
                              lerp(Vec3{.073f,.24f,.024f},Vec3{.54f,.48f,.073f},rng.unit());
        fx.billboard(Sprite::Chip,p,.65f*(.36f+.64f*std::abs(std::cos(a))),tint,alpha,0,rng.unit(),a);
        ++count;
    }
    return count;
}

// Small travelling columns of entrained sand. A dense low skirt and
// a widening, wind-sheared spiral share the same moving ground contact.
void dustDevils(const Battle& b,const Sprites& fx,float gust,bool reduced) {
    if(b.arena!=Arena::Desert && b.arena!=Arena::Giza && b.arena!=Arena::Canyon) return;
    const auto& w=b.weather;
    const float lift=gust*(1-w.water)*(1-w.rain)*(1-w.snowfall)*(1-w.snow);
    if(lift<.1f) return;
    parcels(fx.camera,w.drift*.68f,149.f,42.f,reduced?2:4,[&](Vec3 p,Rng& rng) {
        const float speed=rng.range(.22f,.33f);
        const float phase=b.time*speed+6.28f*rng.unit();
        const float amount=lift*smoothstep(-.52f,.72f,std::sin(phase));
        if(amount<.09f || !fx.visible(p,49) || !b.canSee(0,p) ||
           waterDepth(b.ground(),p)>0 || b.sheltered(p)) return false;
        p=onGround(b.ground(),p);
        const float size=rng.range(.72f,1.31f);
        const int steps=reduced?9:16;
        for(int i=0;i<steps;++i) {
            const float u=wrap(float(i)/steps+b.time*.21f,1.f);
            const float a=9.4f*u-3.f*b.time+phase;
            const float r=size*(1.9f+u*5.7f);
            auto q=p+Vec3{r*std::cos(a),(.7f+21.f*u)*size,r*std::sin(a)}+w.wind*(u*u*1.32f);
            const float fade=smoothstep(0.f,.12f,u)*(1-smoothstep(.57f,1.f,u));
            fx.gas(q,4.3f*size+r,{.68f,.39f,.136f},.41f*amount*fade,0,rng.unit());
        }
        for(int i=0;i<5;++i) {
            const float a=phase+i*1.257f;
            fx.gas(p+Vec3{8*std::cos(a),1.5f,6*std::sin(a)},11*size,
                   {.72f,.48f,.23f},.29f*amount,0,rng.unit());
        }
        return true;
    });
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
    storm(active,fx,frame.scene,reduced);
    banks(active,fx,strength,reduced);
    dustDevils(active,fx,strength,reduced);
    const int foliage=leaves(active,world,fx,strength,reduced);
    if(precip>.01f) {
        const bool snow=w.snowfall>0;
        const float gap=(reduced?1.86f:1.f)*std::max(cam.width<1600?12.f:9.6f,std::sqrt(cam.span()*.22f));
        parcels(cam,w.drift*(snow?.71f:.55f),gap,88.f,reduced?780:2130,[&](Vec3 p,Rng& rng) {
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
    if(reduced) {
        if(active.arena==Arena::Blossom) fallingPetals(active,world,fx,.33f+.67f*strength);
        return;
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
    parcels(cam,w.drift*.81f,spacing,24.f,160-petals-foliage,[&](Vec3 p,Rng& rng) {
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
