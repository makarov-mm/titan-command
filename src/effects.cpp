#include "client.hpp"
#include "outpost.hpp"
#include "sprites.hpp"
#include "core/random.hpp"

namespace tc {
namespace {
constexpr Vec3 up{0,1,0};
constexpr float tau=2*kPi<float>;
constexpr Vec3 fire{1,.40f,.095f}, spark{1,.62f,.25f}, soot{.040f,.037f,.035f}, steam{.74f,.77f,.80f};

Vec3 radial(float a) { return {std::cos(a),0,std::sin(a)}; }
float fadeOut(float age,float from,float to) { return 1-smoothstep(from,to,age); }
Vec3 linear(Ink ink) {
    const auto channel=[&](int shift){const float v=float((ink>>shift)&255)/255.f; return v*v;};
    return {channel(0),channel(8),channel(16)};
}
Vec3 dustOf(Arena arena,float snow) {
    constexpr Vec3 soils[]{{.30f,.285f,.265f},{.46f,.265f,.155f},{.80f,.84f,.90f},{.21f,.165f,.115f},
                           {.29f,.275f,.245f},{.60f,.46f,.30f},{.26f,.19f,.15f},{.40f,.25f,.12f},
                           {.17f,.20f,.16f},{.34f,.33f,.31f},{.56f,.40f,.18f},{.55f,.49f,.31f},
                           {.27f,.25f,.19f},{.68f,.48f,.23f},{.17f,.16f,.105f},{.70f,.86f,.91f},
                           {.28f,.27f,.20f}};
    static_assert(std::size(soils)==titan::arenaCount);
    return lerp(soils[int(arena)],soils[2],smoothstep(.2f,.7f,snow));
}

float blastSize(const Effect& e) {
    if(e.kind==Fx::Explosion && e.phase>0) return .55f*std::min(e.extent.x,e.extent.z);
    if(e.kind==Fx::Explosion) return e.role==Role::Minelayer?5.2f:4.3f;
    if(e.kind!=Fx::Wreck) return 4.1f;
    if(e.structure!=Structure::Count) return .49f*buildCell*footprint(e.structure)+1.5f;
    if(infantry(e.role)) return 1.77f;
    if(isVehicle(e.role)) return e.design.hull?8.f:6.7f;
    return e.role==Role::Harvester || e.role==Role::Gunboat ? 6.1f : 5.41f;
}
// Everything a blast throws around stays within this radius.
float blastReach(const Effect& e) {
    return e.kind==Fx::Explosion && e.phase>0 ? length(e.extent)+30.f : 5.f*blastSize(e);
}
bool airborne(const Effect& e) {
    return e.role==Role::Helicopter || e.role==Role::Bomber || e.role==Role::Carrier || e.role==Role::Dropship;
}
constexpr Vec3 plasma{.18f,.18f,1}, corona{.50f,.12f,1}, molten{1,.14f,.012f};
constexpr Vec3 pressure{.012f,.75f,1.f},echo{.37f,.045f,1.f};
constexpr Vec3 weldArc{.16f,.86f,1.f};
Vec3 servicePoint(const Effect& e,float t) {
    // Sweep the tool across the top plate, or work close to ground level on a wreck.
    return e.to+up*(e.phase>0?.94f:2.24f)+radial(t*2.7f+e.to.z)*1.12f;
}

// Each effect uses the simulation clock and a seed fixed at emission. A pause,
// a camera turn or a slow frame cannot change the path of a spark.
struct Particles {
    const Sprites& fx;
    Vec3 owner{.09f,.72f,1};
    Vec3 breeze{4.3f,0,-1.95f};
    Vec3 dust{.30f,.285f,.265f};

    void flash(Vec3 p,Vec3 dir,float strength,float size,Vec3 tint=spark) const {
        if(strength<=0) return;
        fx.glow(p+dir*(size*.3f),size*(1.9f+strength),tint,9.f*strength*strength);
        fx.ribbon(p+dir*(size*(1.1f+1.6f*strength)),p,size*.75f,tint,15.f*strength,.1f);
        // Two side jets of a muzzle brake.
        const Vec3 side=normalize(cross(dir,up),{1,0,0});
        for(const float s:{-1.f,1.f})
            fx.ribbon(p+(side*s+dir*.45f)*(size*(.5f+.7f*strength)),p,size*.42f,tint,8.f*strength,.1f);
    }
    void sparks(Vec3 source,float t,float scale,Rng& rng,int count,Vec3 tint=spark) const {
        for(int i=0;i<count;++i) {
            const float life=t/rng.range(.45f,1.08f);
            const Vec3 v=radial(rng.range(0,tau))*rng.range(.30f,1.38f)+up*rng.range(.28f,1.36f);
            if(life>=1) continue;
            // White hot at first, a dull red before it goes out.
            const float heat=1-life;
            fx.spark(source,v,scale,life,lerp(Vec3{1,.16f,.02f},tint,heat),1.5f+13.f*heat*heat);
        }
    }
    // Fragments of armor or concrete on ballistic arcs.
    void debris(Vec3 source,float seconds,float speed,Rng& rng,int count,float size,Vec3 tint,float floor,float heat=.75f) const {
        for(int i=0;i<count;++i) {
            const float a=rng.range(0,tau), lift=rng.range(.55f,1.35f)*speed, out=rng.range(.25f,1.f)*speed;
            const float chip=size*rng.range(.45f,1.3f), spin=rng.range(-9.f,9.f), life=rng.range(.8f,1.5f);
            Vec3 p=source+radial(a)*(out*seconds)+up*(lift*seconds-9.6f*seconds*seconds);
            if(p.y<floor || seconds>life) continue;
            fx.billboard(Sprite::Chip,p,chip,tint*rng.range(.6f,1.3f),1,heat*fadeOut(seconds,0.f,.45f),0,spin*seconds);
        }
    }

    // Steam is emitted continuously rather than tied to the render rate.
    // Wind and turbulence increase with a parcel's height above its stack.
    void exhaust(Vec3 outlet,float time,float seed,float scale,bool smoke,float heat=0) const {
        const Vec3 wind=breeze*.26f;
        const int count=smoke?15:10;
        for(int i=0;i<count;i++) {
            const float phase=time*(smoke?.30f:.44f)+seed-i/float(count);
            const float u=phase-std::floor(phase);
            const float wave=seed*15.3f+i*9.41f+u*3.2f;
            const float fade=smoothstep(0.f,.08f,u)*(1-smoothstep(.30f,1.f,u));
            const Vec3 tint=smoke?lerp(soot,Vec3{.17f,.165f,.16f},u):steam;
            fx.exhaust(outlet,wind,scale,smoke?14.5f:9.5f,u,wave,tint,fade*(smoke?.74f:.40f),
                       heat*fadeOut(u,.02f,.22f),seed+i*.29f);
        }
    }
    void blaze(Vec3 p,float time,float size,float seed) const {
        for(int i=0;i<6;++i) {
            const float u=wrap(time*1.35f+seed+i/6.f,1.f);
            const Vec3 at=p+radial(seed*31.f+i*2.4f)*(size*.42f*(1-.6f*u))+up*(u*size*1.9f)+breeze*(.05f*u*size);
            fx.gas(at,size*(.62f-.28f*u),soot,.85f*smoothstep(0.f,.15f,u)*(1-u),1.05f-.55f*u,seed+i*.37f+std::floor(time*1.35f+seed+i/6.f)*.61f);
        }
        fx.glow(p+up*(size*.5f),size*3.1f,fire,1.05f+.25f*std::sin(time*17.f+seed*9.f));
    }

    void arc(Vec3 a,Vec3 b,float clock,int seed) const {
        const float pulse=std::sin(clock*6.7f+seed)+.5f*std::sin(clock*14.f+seed);
        if(pulse<.37f) return;
        Rng rng(hash32(int(clock*22),seed));
        constexpr Vec3 blue{.10f,.40f,1};
        const float bright=saturate(pulse+.1f);
        Vec3 prev=a;
        for(int i=1;i<=9;i++) {
            const float t=i/9.f;
            const Vec3 kink{rng.range(-.29f,.29f),rng.range(.24f,.89f),rng.range(-.17f,.17f)};
            const Vec3 q=lerp(a,b,t)+kink*(4*t*(1-t));
            fx.ribbon(prev,q,.16f,lerp(blue,Vec3{1,1,1},.35f),9.f*bright,1.f,Sprite::Streak,{.9f,1},{1,1});
            prev=q;
        }
        for(const auto point:{a,b}) fx.glow(point,1.3f,blue,4.5f*bright);
    }

    void industry(const Building& b,const Battle& battle) const {
        if(b.progress<1.f) return;
        const float time=battle.time,seed=.073f*b.id;
        const float sign=std::cos(b.yaw);
        if(b.repairing && b.hp<b.maxHp) {
            // Short welds alternate between the two exposed faces of the structure.
            const float beat=(time+seed)*3.1f;
            Rng rng(hash32(b.id,int(beat)));
            const auto half=spec(b.type).half;
            const float across=rng.range(-.68f,.68f);
            const float height=rng.range(.47f,1.52f);
            const auto face=int(beat)%2 ? Vec3{.93f,height,across} : Vec3{across,height,.93f};
            const float t=wrap(beat,1.f);
            constexpr Vec3 plasma{.30f,1,.72f};
            fx.glow(b.pos+half*face,2.8f,plasma,8.f*(1.f-t));
            sparks(b.pos+half*face,t,3.8f,rng,11,plasma);
        }
        if(!b.disabled) switch(b.type) {
        case Structure::Forge:
            if(!battle.lowPower(b.team)) {
                const Vec3 facing{sign,1,sign};
                exhaust(b.pos+art::forgeFlues[0]*facing,time,seed,.78f,true,.22f);
                exhaust(b.pos+art::forgeFlues[1]*facing,time,seed+.34f,.64f,false);
                // Match the bottom of the ram's stroke in Models::draw.
                const float travel=wrap((time+b.id*.43f)*2.15f-.5f*tau,tau);
                if(travel<.82f) {
                    Rng rng(hash32(b.id,37));
                    const auto billet=b.pos+Vec3{0,3.2f,2.65f*sign};
                    fx.glow(billet,3.1f,fire,4.f*(1-travel/.82f));
                    sparks(billet,travel/.82f,4.1f,rng,11);
                }
            }
            break;
        case Structure::Reactor:
            for(float side:{-1.f,1.f}) exhaust(b.pos+Vec3{side*7.f,15.95f,3.8f},time,seed+side*.4f,1.8f,false);
            break;
        case Structure::Power:
            exhaust(b.pos+up*11.74f,time,seed,1.42f,false);
            for(int j:{-1,1}) {
                const auto pole=b.pos+Vec3{4.48f*j,5.91f,0};
                for(int k:{-1,1}) arc(pole,pole+Vec3{0,0,2.f*k},time,7*b.id+3*j+k);
            }
            break;
        case Structure::Refinery:
            for(int i=0;i<3;i++) {
                const auto stack=b.pos+Vec3{-.04f+i*3.1f,i==1?14.86f:12.93f,2.38f};
                exhaust(stack,time,seed+.39f*i,i==1?1.05f:.78f,true,i==1?.34f:0.f);
            }
            break;
        case Structure::HQ:
            for(int i:{-1,1}) exhaust(b.pos+Vec3{10.45f*i,9.23f,4.58f*i},time,seed+i*.27f,.72f,false);
            break;
        case Structure::Factory:
            exhaust(b.pos+Vec3{0,10.96f,-2.1f*sign},time,seed,b.queue.empty()?.66f:1.16f,false);
            break;
        default: break;
        }
        if(b.hp<b.maxHp*.5f) {
            const auto half=spec(b.type).half;
            const float wear=1-b.hp/(b.maxHp*.5f);
            exhaust(b.pos+half*Vec3{.45f,1.5f,.32f},time,seed+7.f,1.1f+.8f*wear,true,.4f*wear);
            if(wear>.35f) blaze(b.pos+half*Vec3{-.38f,1.35f,-.22f},time,1.2f+1.9f*wear,seed+3.f);
        }
    }

    void damage(const Unit& u,float time,float wear) const {
        const float seed=.618034f*u.id;
        const Vec3 rear{-std::sin(u.baseYaw),0,std::cos(u.baseYaw)};
        const Vec3 flank=Vec3{rear.z,0,-rear.x}*(u.id%2?1.42f:-1.42f);
        const Vec3 outlet=centerOfUnit(u)+up*.52f+rear*1.89f+flank;
        const Vec3 drift=breeze+up*(6.6f+6.9f*wear)-u.velocity*.83f;
        // The stream grows darker and longer as the hull deteriorates.
        for(int i=9;i>=0;--i) {
            const float phase=time*.72f+seed+i/10.f;
            const float age=wrap(phase,1.f);
            const float noise=std::floor(phase)*.38197f+.113f*i;
            const Vec3 plume=outlet+(drift+radial(noise*19.7f+age*2.7f)*1.32f)*age;
            fx.gas(plume,(1.15f+age*3.5f)*(.80f+.45f*wear),lerp(Vec3{.20f,.19f,.18f},soot,wear),
                   (.42f+.45f*wear)*(1-age*age)*smoothstep(0.f,.08f,age),0,noise);
        }
        // Keep burst timing independent of health changes during repairs.
        const float clock=time*.63f+seed;
        const float t=wrap(clock,1.f)/.16f;
        if(t<1) {
            Rng rng(hash32(u.id,int(clock)));
            sparks(outlet,t,4.24f,rng,5+int(wear*6));
            fx.glow(outlet,2.2f,spark,5.f*(1-t));
        }
        if(wear>.62f) blaze(outlet,time,.8f+1.5f*(wear-.62f),seed);
    }

    void work(const Unit& u,const Battle& battle) const {
        const bool harvest=u.role==Role::Harvester && u.extraction>0 && u.gathering;
        if(!u.servicing && !harvest) return;
        const bool crane=u.role==Role::RepairTruck;
        const float yaw=harvest?u.baseYaw:u.yaw;
        const Vec3 dir{std::sin(yaw),0,-std::cos(yaw)},side=cross(dir,up);
        const float t=battle.time+.41f*u.id;
        if(harvest) {
            // Gem fragments follow the collecting teeth back into the chute.
            for(int i=0;i<16;i++) {
                const float f=wrap(2.94f*t+i*.283f,1.f);
                const auto point=u.pos+dir*(6.73f-2.95f*f)+side*(3.74f*std::sin(5.2f*i))
                                +up*(.68f+2.02f*f+5.4f*f*(1-f));
                fx.ribbon(point+dir*.5f,point,.24f,{1,.55f,.09f},7.f*(1-f),.2f);
            }
            for(int i=0;i<5;++i) {
                const float f=wrap(.9f*t+i*.2f,1.f);
                const Vec3 at=u.pos+dir*(6.2f+f)+side*(3.2f*std::sin(9.1f*i+std::floor(.9f*t+i*.2f)))+up*(.4f+1.8f*f);
                fx.gas(at,.9f+1.6f*f,dust,.34f*smoothstep(0.f,.2f,f)*(1-f),0,i*.31f+std::floor(.9f*t+i*.2f)*.17f);
            }
            return;
        }
        const Vec3 tip=u.pos+(crane?dir*6.6f+up*5.f:dir*1.78f+up*2.36f+side*.58f);
        const float light=.49f+.5f*std::abs(std::sin(t*53.f));
        const Vec3 plasma=u.capturing?Vec3{1,.56f,.14f}:Vec3{.34f,.82f,1};
        fx.glow(tip,crane?2.6f:1.9f,plasma,9.f*light);
        Rng rng(hash32(u.id,int(t*4)));
        sparks(tip,wrap(t*4,1.f),crane?3.7f:2.08f,rng,crane?9:5,plasma);
    }

    // Fuel leaves the nozzle as a thin white core, atomizes into rolling
    // orange lobes, then clings to the ground around the target.
    void flamethrower(const Effect& e,float t,Rng& rng) const {
        const auto side=normalize(cross(e.to-e.from,up),{1,0,0});
        const float reach=std::min(1.f,t/.34f);
        const float tail=saturate((t-.52f)/.38f);
        const float live=fadeOut(t,.70f,.96f);
        const float range=length(e.to-e.from);
        const float spread=std::clamp(range*.066f,.66f,1.9f);
        const float theta=t*19.f+rng.range(0,tau), seed=rng.unit();
        const auto at=[&](float u) {
            const float twist=theta-7.f*u;
            const auto drift=side*(.29f*std::sin(twist))+up*(.17f+.3f*std::cos(twist));
            return lerp(e.from,e.to,u)+drift*(u*spread)+up*(1.9f*u*(1-u));
        };
        const float opacity=live*saturate((reach-tail)*6.f);
        // Short segments follow the sag of the stream.
        for(int i=0;i<8;++i) {
            const float a=lerp(tail,reach,i/8.f),b=lerp(tail,reach,(i+1)/8.f);
            const float wa=.18f+a,wb=.18f+b;
            fx.ribbon(at(a),at(b),2*spread*2.1f*wb,fire,1.f,wa/wb,Sprite::Jet,{a,wa},{b,wb},opacity,seed);
        }
        flash(e.from,normalize(e.to-e.from),fadeOut(t,.30f,.58f)*.8f,.9f);
        for(int i=1;i<=10;i++) {
            const float u=lerp(tail,reach,i/10.f);
            const Vec3 flick=up*rng.range(.1f,1.5f)+side*rng.range(-1.2f,1.2f);
            fx.gas(at(u)+flick*(u*spread),(.35f+spread*u*1.15f)*rng.range(.85f,1.35f),soot,
                   .62f*opacity,1.12f-.42f*u,rng.unit());
        }
        for(int i=0;i<6;i++) {
            const auto p=at(rng.range(.5f,.995f))+up*(1.4f+t*t*6.2f)+side*rng.range(-1.3f,1.3f);
            fx.gas(p,1.2f+t*2.9f,soot,.42f*smoothstep(.25f,.60f,t)*fadeOut(t,.72f,1.f),0,rng.unit());
        }
        if(t>.32f) {
            const float hit=(t-.32f)/.68f;
            for(int i=0;i<8;i++) {
                const auto p=e.to+radial(i*2.4f)*(spread*rng.range(.6f,2.1f)*std::sqrt(hit))
                             +up*(hit*rng.range(.6f,4.2f));
                fx.gas(p,spread*rng.range(.85f,1.5f),soot,.85f*fadeOut(hit,.55f,1.f),1.1f-.75f*hit,rng.unit());
            }
            fx.glow(e.to+up,spread*5.f,fire,2.2f*(1-hit));
            sparks(e.to,hit,spread*2.62f,rng,11);
        }
    }

    // One detonation. The flash lasts a few frames, burning gas expands
    // against the drag of the air and turns into a rising smoke cap.
    void fireball(Vec3 origin,float s,float radius,Rng& rng,float heat=1) const {
        const float k=std::clamp(radius/4.f,.7f,1.9f); // larger blasts are slower
        const float early=s/(.42f*k);
        fx.glow(origin,radius*(2.4f+2.f*early),{1,.70f,.38f},17.f*sq(std::max(0.f,1-early*3.4f)));
        fx.glow(origin,radius*3.6f,fire,5.f*heat*fadeOut(s,0.f,.55f*k));
        const float burst=1-std::exp(-7.5f*s/k);
        for(int i=0;i<9;i++) {
            const Vec3 off=radial(i*2.4f)*rng.range(.25f,1.05f)+up*rng.range(-.25f,1.15f);
            const float life=rng.range(.50f,.95f)*k, size=radius*rng.range(.52f,.86f);
            const float cool=s/life, seed=rng.unit();
            if(cool>=1) continue;
            const Vec3 p=origin+off*(radius*.95f*burst)+up*(1.6f*s*s)+breeze*(.12f*s);
            fx.gas(p,size*(.55f+.62f*burst),soot,fadeOut(cool,.55f,1.f),heat*(1.25f-1.32f*smoothstep(0.f,.85f,cool)),seed);
        }
        for(int i=0;i<9;i++) {
            const Vec3 off=radial(i*2.4f+1.f)*rng.range(.30f,1.25f)+up*rng.range(.1f,1.35f);
            const float start=rng.range(.06f,.22f)*k, life=rng.range(1.15f,1.95f)*k;
            const float u=(s-start)/life, size=radius*rng.range(.58f,1.f), seed=rng.unit();
            if(u<=0 || u>=1) continue;
            const Vec3 p=origin+off*(radius*(.55f+.65f*u)*burst)+up*(radius*1.25f*u)+breeze*(.42f*life*u);
            fx.gas(p,size*(.75f+1.05f*u),lerp(soot,Vec3{.20f,.19f,.18f},u),
                   .72f*smoothstep(0.f,.14f,u)*(1-smoothstep(.28f,1.f,u)),.22f*heat*fadeOut(u,0.f,.22f),seed);
        }
    }
    void shockwave(Vec3 origin,float s,float radius,float seed) const {
        const float t=s/.46f;
        if(t<1) fx.ring(origin+up*.25f,radius*(.5f+2.6f*std::sqrt(t)),{1,.80f,.58f},.85f*sq(1-t),1.1f*sq(1-t),seed);
        for(int i=0;i<14;++i) {
            const float u=s/(.75f+.45f*(i%3));
            if(u>=1) break;
            const Vec3 p=origin+radial(i*tau/14+seed)*(radius*(.55f+1.75f*std::sqrt(u)))+up*(.4f+1.3f*u)+breeze*(.3f*s);
            fx.gas(p,radius*(.26f+.46f*u),dust,.44f*smoothstep(0.f,.08f,u)*(1-smoothstep(.2f,1.f,u)),0,seed+i*.213f);
        }
    }

    // Floors that give way push their dust out through every side of the
    // block. The last ones leave a cloud over the whole footprint.
    void collapse(const Effect& e,Rng& rng) const {
        const float s=e.age;
        const bool last=e.phase>=3;
        const float height=(e.to.y-e.from.y)/(.76f-.19f*e.phase);
        const Vec3 powder=lerp(dust,{.47f,.445f,.41f},.55f);
        if(!last) fireball(e.to,s,.95f*blastSize(e),rng,.8f);
        for(int i=0;i<(last?64:34);++i) {
            const float x=rng.range(-1.f,1.f), z=rng.range(-1.f,1.f), start=rng.range(0,last?.55f:.24f);
            const float push=rng.range(.35f,1.25f), high=rng.range(.1f,1.f), scale=rng.range(3.2f,6.f), seed=rng.unit();
            const float age=s-start, f=age/(e.duration-start);
            if(f<=0 || f>=1) continue;
            // Two thirds roll outwards over the ground, the rest rises.
            const bool front=i%3!=0;
            const float out=(last?13.f:7.f)*push*(front?1.f:.35f)*(1-std::exp(-2.4f*age));
            Vec3 p=(last?e.from:e.to)+Vec3{x*e.extent.x,0,z*e.extent.z}*.92f+normalize(Vec3{x,0,z},{1,0,0})*out+breeze*(.42f*age);
            p.y+=front?1.6f+2.2f*high*f:height*high*(last?.62f*fadeOut(age,.1f,1.6f)+.30f:.25f)+3.5f*f;
            fx.gas(p,scale*(last?1.f:.72f)*(.62f+1.05f*std::sqrt(f)),powder,
                   .84f*smoothstep(0.f,.07f,f)*(1-smoothstep(.34f,1.f,f)),0,seed);
        }
        for(int i=0;i<4;++i)
            debris(e.to+Vec3{e.extent.x*(.5f*i-.75f),0,0},s,11.f,rng,last?14:7,.36f,{.26f,.25f,.235f},e.from.y+.15f,0);
    }

    void explosion(const Effect& e,Rng& rng) const {
        const float s=e.age, t=saturate(e.age/e.duration);
        if(e.fallenSoldier()) {
            // A small impact and the fall replace the vehicle fireball.
            fx.gas(e.to,.6f+1.25f*t,dust,.5f*(1.f-t),0,rng.unit());
            return;
        }
        if(e.kind==Fx::Explosion && e.phase>0) {
            collapse(e,rng);
            return;
        }
        const bool structure=e.structure!=Structure::Count;
        const bool wreck=e.kind==Fx::Wreck;
        const float size=blastSize(e);
        const float floor=e.from.y+.15f;
        if(!airborne(e) || !wreck) shockwave(e.from,s,.62f*size,rng.unit());
        fireball(e.to,s,.80f*size,rng);
        sparks(e.to,s/(.85f+.05f*size),size*2.4f,rng,structure?60:wreck?42:25);
        debris(e.to,s,7.f+.75f*size,rng,structure?46:wreck?23:12,wreck?.24f:.17f,wreck?Vec3{.055f,.055f,.058f}:dust*.6f,floor);
        // Second, cooler layer rolls over the rising core. Keep a separate
        // seed so this detail never changes the later magazine bursts.
        if(size>=3.f && s>.12f && s<1.72f) {
            const float age=(s-.12f)/1.6f;
            const float density=smoothstep(0.f,.2f,age)*fadeOut(age,.42f,1.f);
            for(int j=0;j<6;++j) {
                const auto axis=radial(j*tau/6.f+e.to.x);
                const float roll=age*3.7f+.31f*j;
                const auto p=e.to+(axis*(.68f-.28f*std::cos(roll))+
                    up*(.23f+1.55f*age+.21f*std::sin(roll)))*size+breeze*(.42f*s);
                fx.gas(p,size*(.37f+.53f*age),lerp(soot,dust,.38f*age),
                       .55f*density,.32f*fadeOut(age,0.f,.35f),j*.17f+e.to.z);
            }
        }
        if(!wreck || size<3.f) return;
        // Fuel cells and secondary magazines cook off in a rolling cascade.
        const int charges=structure?footprint(e.structure)+2:2;
        for(int i=0;i<charges;i++) {
            const float late=s-(.11f+.17f*i);
            const auto center=e.from+(radial(2.4f*i)*.70f+up*(.20f+.16f*(i%3)))*size;
            if(late<=0) continue;
            fireball(center,late,size*(structure?.46f:.38f),rng,.92f);
            sparks(center,late/.8f,size*1.5f,rng,10);
        }
    }
    // Wreckage burns on after the blast itself is over.
    void remains(const Effect& e) const {
        if(e.fallenSoldier()) return;
        const float s=e.age, live=smoothstep(.5f,1.4f,s)*fadeOut(s,e.restLifetime()-1.7f,e.restLifetime());
        if(live<=0) return;
        const float size=blastSize(e), seed=wrap(e.to.x*.371f+e.to.z*.173f,1.f);
        const Vec3 base=onGroundOf(e)+up*(.25f*size);
        const int count=e.structure!=Structure::Count?3:1;
        for(int k=0;k<count;++k) {
            const Vec3 spot=base+radial(seed*9.f+2.1f*k)*(count>1?.55f*size:.08f*size);
            for(int i=0;i<12;++i) {
                const float phase=s*.36f+i/12.f+seed+.3f*k, u=wrap(phase,1.f);
                const float noise=std::floor(phase)*.381f+i*.113f+.27f*k;
                const Vec3 p=spot+up*(u*(8.f+1.1f*size))+breeze*(1.7f*u*u)+radial(noise*17.f+u*2.f)*(.2f+1.2f*u);
                fx.gas(p,(.18f+.02f*size)*size*(.55f+1.45f*u),lerp(soot,Vec3{.13f,.125f,.12f},u),
                       .72f*live*smoothstep(0.f,.08f,u)*(1-smoothstep(.35f,1.f,u)),.55f*live*fadeOut(u,0.f,.14f),noise);
            }
            const float flames=live*fadeOut(s,2.6f,e.restLifetime()-1.f);
            if(flames>.05f) blaze(spot,s,.22f*size*flames,seed+.4f*k);
        }
    }
    static Vec3 onGroundOf(const Effect& e) { return e.from; }

    void missile(const Effect& e,float t,Rng& rng) const {
        const bool shell=e.kind==Fx::Shell;
        const bool atlas=shell && e.role==Role::AtlasLauncher;
        const float flight=e.flightFraction();
        const float u=std::min(t/flight,1.f);
        const auto at=[&](float progress) {return e.trajectory(std::max(0.f,progress));};
        const Vec3 head=at(u), dir=normalize(head-at(u-.025f),up);
        if(shell && e.role==Role::Crucible) {
            flash(e.from,normalize(at(.04f)-e.from,up),fadeOut(e.age,0,.18f),2.6f,molten);
            fx.glow(head,3.8f,molten,5.f);
            fx.glow(head,1.34f,spark,9.f);
            for(int i=1;i<=16;++i) {
                const float f=i/16.f, past=u-f*.24f;
                if(past<0) break;
                const auto p=at(past);
                fx.ribbon(p,at(past+.015f),1.85f*(1-.82f*f),molten,4*(1-f),.85f);
                const auto offset=radial(4*i+u*18)*f*2.7f-up*(f*f*4);
                fx.ribbon(p+offset-dir*f,p+offset,.46f,spark,3.f*(1-f));
                if(i%2==0) fx.gas(p+up*f,1+2*f,soot,.42f*(1-f),.32f*(1-f),rng.unit());
            }
            return;
        }
        if(shell && e.role==Role::Grenadier) {
            fx.ribbon(at(u-.045f),head,.43f,{.16f,.14f,.09f},1.f,.06f);
            fx.glow(head,.55f,spark,1.3f);
            return;
        }
        const float fade=flight==1.f?1.f:fadeOut(t,flight,1.f);
        const float launch=1-saturate(e.age/.13f);
        if(launch>0) {
            flash(e.from,normalize(at(.05f)-e.from,up),launch,shell?2.1f:.8f);
            for(int i=0;i<(shell?6:3);++i)
                fx.gas(e.from+radial(i*2.4f)*(.6f+2.2f*(1-launch))+up*(.4f*i*(1-launch)),1.f+1.8f*(1-launch),dust,.5f*launch,0,rng.unit());
        }
        // Leave the vapor at the positions the round has already crossed.
        const float trail=atlas?.36f:shell?.15f:.62f;
        const int puffs=atlas?32:shell?9:21;
        for(int i=puffs;i>0;--i) {
            const float back=i/float(puffs), s=u-back*trail;
            if(s<=0) continue;
            const float age=std::max(0.f,e.age-s*e.flightTime());
            const auto drift=shell?up*(.5f*back):
                (breeze*.56f+up*2.7f)*age+radial(29.f*s+e.from.x)*(.68f*back);
            fx.gas(at(s)+drift,(atlas?.72f:shell?.30f:.42f)+(atlas?2.45f:shell?.7f:1.48f)*back,
                   lerp(steam,dust,.22f+.4f*back),fade*(1-back)*(shell?.34f:.67f),
                   back<.12f && !shell?.7f:0.f,s*3.f+e.from.z);
        }
        if(u<1) {
            fx.ribbon(at(u-(shell?.035f:.075f)),head,shell?.52f:.40f,shell?spark:fire,shell?9.f:12.f,.1f);
            fx.glow(head-dir*.3f,shell?1.5f:1.7f,fire,shell?3.2f:5.5f);
            if(atlas) {
                fx.ribbon(head-dir*5.f,head,1.35f,{.73f,.78f,.81f},1.6f,.06f);
                fx.glow(head-dir*5.f,3.8f,fire,7.f);
            }
        } else if(flight<1.f) {
            const float hit=(t-flight)/(1-flight);
            flash(e.to,-dir,1-hit,1.3f);
            sparks(e.to,hit,3.2f,rng,9);
        }
    }

    // Direct-fire emplacements have a flatter, faster shot than mortar shells.
    // Each channel holds its shape for several ticks. The white core, violet
    // corona and short leaders share endpoints even on steep anti-air shots.
    void arc(Vec3 a,Vec3 b,float width,float spread,float energy,Rng& rng,int n) const {
        const auto axis=normalize(b-a,up);
        const auto side=normalize(cross(axis,up),{1,0,0}),normal=cross(axis,side);
        const auto strand=[&](Vec3 p,Vec3 q,float w,float k) {
            fx.ribbon(p,q,w*4,plasma,k*.81f,1,Sprite::Glow,{0,1},{0,1});
            fx.ribbon(p,q,w,{.56f,.76f,1},k*3.1f,1,Sprite::Glow,{0,1},{0,1});
        };
        Vec3 last=a;
        const float bow=rng.range(-1,1);
        for(int i=1;i<=n;++i) {
            const float f=float(i)/n, taper=4*f*(1-f);
            const auto v=side*(bow+rng.range(-.69f,.69f))+normal*rng.range(-.74f,.74f);
            const auto p=lerp(a,b,f)+v*(spread*taper);
            strand(last,p,width,energy);
            if(i%4==2 && n>=10 && i<n) {
                const auto fork=p+v*spread+axis*1.6f;
                strand(p,fork,width*.55f,energy*.56f);
                strand(fork,fork+axis*2.4f+normal*rng.range(-1,1),width*.4f,energy*.25f);
            }
            last=p;
        }
    }
    void discharge(const Effect& e,float t) const {
        const auto dir=normalize(e.to-e.from,up);
        const float k=fadeOut(t,.48f,1.f)*(.83f+.17f*std::cos(24*t));
        Rng rng(hash32(int(e.age*23),int(e.to.x*31),int(e.from.z*87)));
        flash(e.from,dir,k*.73f,1.85f,corona);
        arc(e.from,e.to,.84f,2.5f,k,rng,19);
        arc(e.from,e.to,.51f,3.6f,k*.73f,rng,16);
        fx.glow(e.to,6.2f,plasma,1.68f*k);
        fx.glow(e.to,2.4f,{.6f,.87f,1},6*k);
    }
    void overload(const Unit& u,int ticks) const {
        const int remaining=u.stunnedUntil-ticks;
        const float k=saturate(remaining/13.f)*(robotInfantry(u.role)?.55f:.84f);
        Rng rng(hash32(u.id,remaining/5));
        const auto center=centerOfUnit(u);
        const float radius=unitSize(u)*modelScale(u);
        for(int j=0;j<4;++j) {
            const float a=j*tau/4+rng.range(-.48f,.48f);
            const auto start=center+radial(a)*radius+up*rng.range(-.4f,.9f);
            const auto peak=center+radial(a+.75f)*radius*.84f+up*(radius*rng.range(.67f,1.38f));
            const auto end=center+radial(a+1.6f)*radius*1.2f;
            arc(start,peak,.57f,radius*.48f,k,rng,4);
            arc(peak,end,.49f,radius*.48f,k,rng,4);
            fx.glow(start,1.65f,corona,2.2f*k);
            if(j%2==0 && mobility(u)!=Mobility::Air)
                arc(end,u.pos+radial(a+1.6f)*radius*1.73f,.5f,1.2f,.74f*k,rng,5);
        }
        fx.glow(center,radius*2,plasma,k*.66f);
    }
    void slag(const Effect& e,const Battle& battle,Rng& rng) const {
        const float s=e.age, heat=fadeOut(s,1.87f,slagLifetime);
        const float radius=slagRadius*(.24f+.76f*smoothstep(0.f,.35f,s));
        const auto p=e.to;
        if(s<.9f) {
            fx.glow(p+up*2,14.f,molten,9*std::exp(-s*6));
            sparks(p+up,s*1.2f,11,rng,32,spark);
            debris(p,s,14.f,rng,9,.54f,soot,p.y,1.6f);
        }
        // Fixed channels on the ground, with cooling banks and hot seams.
        Rng bed(hash32(int(p.x*11),int(p.z*11)));
        const auto surface=[&](Vec3 q){return onGround(battle.ground(),q)+up*.52f;};
        Vec3 first{},previous{};
        for(int j=0;j<16;++j) {
            const float angle=j*tau/16+bed.range(-.15f,.15f);
            const auto dir=radial(angle);
            const float reach=radius*bed.range(.76f,1.f);
            const auto mid=surface(p+radial(angle+.24f)*(.52f*reach));
            const auto end=surface(p+dir*reach);
            const float live=heat*(.79f+.21f*std::sin(s*16+j*5));
            // The liquid coalesces along the rim. Dark islands break up the
            // interior and expose wider glowing seams as the melt cools.
            const Vec3 lava{1,.063f,.006f};
            if(j==0) first=end;
            else fx.ribbon(previous,end,3.6f,lava,live*.91f,1,Sprite::Glow,{0,1},{0,1});
            if(j==15) fx.ribbon(end,first,3.6f,lava,live*.91f,1,Sprite::Glow,{0,1},{0,1});
            previous=end;
            fx.ribbon(p,mid,4.7f,lava,live*.51f,1,Sprite::Glow,{0,1},{0,1});
            fx.ribbon(mid,end,4.9f,lava,live*.89f,1,Sprite::Glow,{0,1},{0,1});
            fx.ribbon(lerp(mid,end,.62f),end,.51f,molten,live*.85f,1);
            fx.glow(end,3.03f,lava,live*.7f);
            fx.billboard(Sprite::Chip,mid+up*.21f,bed.range(.85f,2.14f),{.057f,.02f,.01f},
                         .91f*heat,.15f*live,bed.unit(),angle);
            const float life=wrap(s*1.47f+bed.unit(),1.f);
            const auto drop=end+dir*(life*2)+up*(16*life*(1-life));
            fx.ribbon(drop-up*(.9f-1.8f*life),drop,.58f,spark,3*live);
            if(j%2) {
                const float rise=wrap(s*.65f+j*.212f,1.f);
                const auto flame=mid+dir*1.61f;
                const float height=(3.8f+1.79f*std::sin(s*12+j*4))*heat;
                fx.ribbon(flame,flame+up*height+breeze*.31f,1.4f,molten,live*1.84f,2.f,
                          Sprite::Jet,{0,1},{1,.1f},.84f,bed.unit());
                fx.gas(mid+up*(2.3f+13*rise)+breeze*rise,3.1f+rise*5,soot,
                       .94f*(1-rise)*smoothstep(0.f,.18f,s)*heat,.61f*live*sq(1-rise),bed.unit());
            }
        }
        fx.ring(p,radius,molten,.69f*heat,1.38f,bed.unit());
    }
    void sonic(const Effect& e,const Battle& battle) const {
        const auto axis=normalize(e.to-e.from,{0,0,-1});
        const auto side=normalize(cross(axis,up),{1,0,0});
        const auto vertical=cross(side,axis);
        const float span=length(e.to-e.from);
        const float front=e.sonicProgress()*span;
        const float charge=saturate(e.age/sonicCharge);
        const bool local=battle.allied(0,e.team);
        const auto seen=[&](Vec3 p){ return local || battle.canSee(0,p); };
        const float launch=charge*charge*fadeOut(e.age,sonicCharge,sonicCharge+.12f);
        if(launch>0 && seen(e.from)) {
            fx.glow(e.from,3.8f+launch*4,pressure,6*launch);
            for(int i=0;i<8;++i) {
                const float a=tau*i/8.f+charge*1.6f;
                const auto arm=side*std::cos(a)+vertical*std::sin(a);
                fx.ribbon(e.from+arm*2.7f,e.from+arm*(2.5f-2.15f*charge),.49f,pressure,3*launch);
            }
        }
        // Three coaxial compression fronts. They separate as they travel.
        // Each rim lies in the actual firing plane and sinks into the soil.
        for(int wave=0;wave<3;++wave) {
            const float distance=front-wave*(3.4f+front*.067f);
            if(distance<=0) break;
            const auto center=e.from+axis*distance;
            if(!seen(center)) continue;
            const float radius=sonicWidth(distance)*(1.f-.09f*wave);
            const float k=saturate(distance/3.f)*(1.f-.29f*wave);
            const auto hue=lerp(pressure,echo,.5f*wave);
            // Use the radial glow profile across the crest. A conventional
            // projectile ribbon would add a white core on every segment.
            const auto rim=[&](int i) {
                const float a=tau*i/24.f;
                const float ripple=std::sin(5*a-e.age*35.f+wave);
                return center+(side*std::cos(a)+vertical*(.85f*std::sin(a)))*(radius+.13f*ripple)
                       +axis*(.24f*ripple);
            };
            auto last=rim(0);
            for(int i=1;i<=24;++i) {
                const auto p=rim(i);
                fx.ribbon(last,p,.86f,hue,k*1.35f,1,Sprite::Glow,{0,1},{0,1});
                if(!wave) fx.ribbon(last,p,3.8f,hue,k*.29f,1,Sprite::Glow,{0,1},{0,1});
                if(i%3==0 && distance>6.f) {
                    const auto tail=lerp(center,p,.84f)-axis*(4.5f+.31f*i);
                    fx.ribbon(tail,p,.72f,hue,k*.37f,.05f,Sprite::Glow,{-1,1},{0,1});
                }
                last=p;
            }
            fx.glow(center,radius*1.32f,hue,.47f*k);
            if(wave) continue;
            // Dust breaks out sideways at the foot of the wave.
            for(float sign:{-1.f,1.f}) for(int j=0;j<5;++j) {
                const float d=distance-j*2.6f;
                if(d<1.f) break;
                auto p=e.from+axis*d+side*(sign*(sonicWidth(d)+j*.55f));
                if(!seen(p)) continue;
                p.y=groundHeight(battle.ground(),p)+.54f+j*.27f;
                fx.gas(p,1.3f+j*.44f,waterDepth(battle.ground(),p)>.2f?steam:dust,
                       (.42f-.075f*j)*k,0,.13f*j);
            }
        }
    }

    void resonance(const Effect& e,float t,Rng& rng) const {
        const float k=sq(1-t);
        fx.glow(e.to,6.f+5*t,pressure,1.9f*k);
        fx.ring(e.to-up*1.2f,3.f+8.f*std::sqrt(t),echo,.85f*k,3.2f*k,.3f);
        sparks(e.to,t,10.f,rng,8,pressure);
    }

    void cannon(const Effect& e,float t,Rng& rng) const {
        const Vec3 dir=normalize(e.to-e.from,up);
        const float blast=fadeOut(t,.02f,.40f);
        flash(e.from,dir,blast,2.0f);
        const Vec3 side=normalize(cross(dir,up),{1,0,0});
        for(const float sign:{-1.f,1.f}) for(int i=0;i<3;++i) {
            const auto plume=e.from+(dir*(.6f+.5f*i)+side*sign)*(.5f+(2.4f-.3f*i)*std::sqrt(t));
            fx.gas(plume,.7f+1.5f*t,{.36f,.34f,.32f},.55f*smoothstep(0.f,.1f,t)*(1-t),.8f*fadeOut(t,0.f,.2f),rng.unit());
        }
        const float flight=e.flightFraction();
        if(t<flight) {
            const auto head=e.trajectory(t/flight);
            fx.ribbon(head-dir*std::min(length(head-e.from),13.f),head,.34f,spark,17.f,.1f);
            fx.glow(head,1.1f,spark,6.f);
        } else {
            const float hit=(t-flight)/(1-flight);
            flash(e.to,-dir,1-hit,1.7f);
            sparks(e.to,hit,4.4f,rng,13);
        }
    }
    // Smoke and dirt that hang over the point of impact.
    void impact(const Effect& e,Rng& rng) const {
        const float s=e.age, scale=e.phase>0?e.phase:.95f;
        fx.glow(e.to,2.6f*scale,fire,6.f*sq(std::max(0.f,1-s/.16f)));
        for(int i=0;i<7;++i) {
            const float life=rng.range(.55f,1.f)*e.duration, u=s/life, a=i*2.4f, seed=rng.unit();
            const float out=rng.range(.3f,1.3f), high=rng.range(.5f,2.4f);
            if(u>=1) continue;
            const Vec3 p=e.to+(radial(a)*(out*std::sqrt(u)*1.5f)+up*(high*std::sqrt(u)*1.2f))*scale+breeze*(.35f*s);
            fx.gas(p,(.45f+1.25f*u)*scale,i%2?dust:Vec3{.11f,.105f,.10f},.66f*smoothstep(0.f,.06f,u)*(1-smoothstep(.15f,1.f,u)),
                   .9f*fadeOut(s,0.f,.13f),seed);
        }
        debris(e.to,s,5.5f*scale,rng,5,.12f*scale,dust*.7f,e.to.y-1.2f);
    }

    void laser(const Effect& e,float t,Rng& rng) const {
        const float beam=fadeOut(e.age/e.laserBeamTime(),.10f,1.f);
        fx.ribbon(e.from,e.to,1.25f,owner,3.2f*beam,1.f,Sprite::Streak,{.92f,1},{1,1});
        fx.ribbon(e.from,e.to,.26f,lerp(owner,Vec3{1,1,1},.22f),11.f*beam,1.f,Sprite::Streak,{.95f,1},{1,1});
        fx.glow(e.from,2.1f,owner,9.f*beam);
        if(e.shotPower<=0 || !fx.visible(e.to,16.f)) return;

        // The beam ends inside the hull. Lift the hot spot onto the visible plate.
        const Vec3 point=e.to+up*.5f+fx.eye*2.f;
        const float hot=fadeOut(e.age,.025f,.155f);
        fx.glow(point,5.f,{1,.22f,.035f},5.f*hot+1.6f*(1-t));
        fx.glow(point,2.1f,{1,.9f,.62f},12.f*hot);
        for(int i=0;i<11;++i) {
            const float life=rng.range(.17f,.33f);
            const Vec3 v=radial(i*2.4f+rng.range(-.3f,.3f))*rng.range(23.f,47.f)+up*rng.range(18.f,39.f);
            if(e.age>=life) continue;
            const float heat=1-e.age/life;
            const auto at=[&](float s) { return point+v*s-up*(64.f*s*s); };
            const float s=e.age+.055f;
            fx.ribbon(at(s-.055f),at(s),.42f,lerp(Vec3{1,.12f,.01f},spark,heat),19.f*heat,.15f);
        }
    }

    void bullet(const Effect& e,float t,Rng& rng) const {
        const Vec3 dir=normalize(e.to-e.from,up);
        const float muzzle=fadeOut(t,0.f,.60f);
        fx.glow(e.from+dir*.4f,1.15f,spark,7.f*muzzle);
        fx.ribbon(e.from+dir*(.9f+1.1f*muzzle),e.from,.42f,spark,11.f*muzzle,.1f);
        const float u=std::min(1.f,.17f+1.33f*t);
        const Vec3 head=lerp(e.from,e.to,u);
        fx.ribbon(head-dir*std::min(length(head-e.from),8.f),head,.13f,{1,.70f,.32f},15.f*fadeOut(t,.55f,.81f),.1f);
        if(t>=.58f) {
            const float h=(t-.58f)/(1-.58f);
            fx.glow(e.to,1.1f,spark,6.f*(1-h));
            sparks(e.to,h,1.7f,rng,4);
            fx.gas(e.to+up*(.4f*h),.35f+.75f*h,dust,.42f*(1-h),0,rng.unit());
        }
    }

    void service(const Effect& e,float t,Rng& rng) const {
        const auto tip=servicePoint(e,t);
        const float pulse=(.81f+.19f*std::cos(42*t))*fadeOut(t,.53f,.95f);
        fx.ribbon(e.from,tip,.41f,weldArc,1.35f*pulse,1.f,Sprite::Streak,{.92f,1},{1,1});
        fx.glow(tip,2.57f,weldArc,4.4f*pulse);
        sparks(servicePoint(e,0),t,2.77f,rng,7,weldArc);
        if(e.phase>0) {
            // Return a few bright metal chips to the crane as the wreck is stripped.
            for(int i=0;i<3;i++) {
                const float u=saturate(t*1.25f-i*.12f);
                const auto p=lerp(e.to,e.from,u)+up*(6.f*u*(1-u));
                fx.glow(p,.73f,spark,15.f*u*(1-u));
            }
        }
    }

    void spawn(const Effect& e,float t,Rng& rng) const {
        fx.ring(e.to+up*.2f,6.2f*(.4f+.6f*std::sqrt(t)),owner,.8f*(1-t),2.4f*(1-t),.3f);
        for(int i=0;i<16;++i) {
            const float u=saturate((t-rng.range(0,.27f))/.73f);
            const Vec3 point=e.to+radial(i*tau/16)*rng.range(3.43f,4.76f)+up*(u*9);
            fx.ribbon(point-up*2.2f,point,.16f,owner,22.f*u*(1-u),.1f);
        }
    }
};

// An enemy round appears where it enters the player's view. The gun that
// fired it stays hidden, but a hit on a visible target is never silent.
bool reveal(const Battle& battle,Effect& e) {
    if(battle.allied(0,e.team)) return true;
    if(e.kind==Fx::Sonic) return battle.canSee(0,e.trajectory(e.sonicProgress()));
    if(!battle.canSee(0,e.to)) return false;
    if(battle.canSee(0,e.from)) return true;
    if(e.kind==Fx::Service || e.kind==Fx::CounterPing) return false;
    const bool round=e.kind==Fx::Bullet || e.kind==Fx::Laser || e.kind==Fx::Cannon ||
                     e.kind==Fx::Rocket || e.kind==Fx::Arc || e.kind==Fx::Flame;
    if(e.kind==Fx::Shell) return battle.canSee(0,e.trajectory(saturate(e.age/e.duration)));
    if(!round) return true;
    // Keep only the visible stretch ending at the target. A jammer may
    // separate two visible areas, or the target may sit right on the edge.
    const auto source=e.from;
    e.from=e.to;
    for(int i=15;i>0;--i) {
        const Vec3 p=lerp(source,e.to,i/16.f);
        if(!battle.canSee(0,p)) break;
        e.from=p;
    }
    return true;
}
unsigned seedOf(const Effect& e) {
    return hash32(int(e.to.x*64),int(e.to.z*64),uint32_t(e.kind)+31u*uint32_t(e.team));
}
} // namespace

// The strongest visible sources light the scene. Order by the light that
// reaches the player, so a distant muzzle flash never displaces a fire.
void illuminate(Uniforms& scene,const Camera& camera,const Battle& battle) {
    struct Candidate {PointLight light; float weight;};
    std::vector<Candidate> found;
    const auto frustum=Frustum::fromMatrix(camera.matrix());
    const auto add=[&](Vec3 p,float reach,Vec3 tint,float power) {
        if(power<.05f || !frustum.intersects(p,reach)) return;
        const Vec3 c=tint*power;
        found.push_back({{{p,reach},{c,12.f/(reach*reach)}},power*reach*reach});
    };
    for(Effect e:battle.effects) {
        if(e.duration<=0 || e.age>=e.duration || !reveal(battle,e)) continue;
        const float t=saturate(e.age/e.duration), s=e.age;
        const float flicker=.88f+.12f*std::sin(battle.time*61.f+e.to.x);
        switch(e.kind) {
        case Fx::Explosion: case Fx::Wreck:
            if(e.fallenSoldier()) break;
            if(e.phase<3 || e.kind==Fx::Wreck) {
                const float size=blastSize(e), k=std::clamp(size/5.f,.7f,1.9f);
                add(e.to+up*(.55f*size),9.f+6.2f*size,{1,.58f,.26f},
                    (34.f*std::exp(-s/(.055f*k))+15.f*std::exp(-s/(.26f*k)))*flicker);
            }
            break;
        case Fx::Flame:
            add(lerp(e.from,e.to,.35f+.6f*smoothstep(0.f,.4f,t))+up*2.f,27.f,{1,.46f,.14f},13.f*fadeOut(t,.55f,1.f)*flicker);
            break;
        case Fx::Arc:
            for(int i=0;i<4;++i)
                add(lerp(e.from,e.to,i/3.f)+up,15.f,plasma,10*flicker*fadeOut(t,.48f,1.f));
            break;
        case Fx::Slag:
            add(e.to+up*3,24.f,molten,(10+24*std::exp(-s*7))*flicker*fadeOut(s,2.f,slagLifetime));
            break;
        case Fx::Sonic:
            add(e.trajectory(e.sonicProgress()),13.f,pressure,4.f*saturate(s/sonicCharge)); break;
        case Fx::Resonance:
            add(e.to,12.f,pressure,3.8f*sq(1-saturate(s/.36f))); break;
        case Fx::Cannon:
            add(e.from+up,21.f,{1,.66f,.34f},16.f*fadeOut(t,0.f,.45f));
            break;
        case Fx::Impact: add(e.to+up,15.f,{1,.58f,.26f},13.f*std::exp(-s/.06f)); break;
        case Fx::Rocket: case Fx::Shell:
            if(e.kind==Fx::Shell && e.role==Role::Grenadier) break;
            add(e.trajectory(std::min(1.f,t/e.flightFraction())),15.f,{1,.55f,.22f},
                e.kind==Fx::Shell?3.f+10.f*std::exp(-s/.07f):7.f*fadeOut(t,.6f,1.f));
            break;
        case Fx::Laser:
            add(e.from+up,14.f,linear(faction(battle.color(e.team))),10.f*(1-s/e.laserBeamTime()));
            if(e.shotPower>0 && s<e.laserBeamTime()) {
                const auto tint=lerp(linear(faction(battle.color(e.team))),Vec3{1,1,1},.14f);
                const int points=std::clamp(int(length(e.to-e.from)/13.f),1,4);
                for(int i=0;i<points;++i) {
                    const auto p=lerp(e.from,e.to,(i+.5f)/points);
                    if(battle.canSee(0,p)) add(p+up*.7f,15.f,tint,6.8f*(1-s/e.laserBeamTime()));
                }
            }
            if(e.shotPower>0) add(e.to+up*2.7f,14.f,fire,7.f*fadeOut(s,.02f,.19f));
            break;
        case Fx::Bullet: add(e.from+up*.6f,10.f,{1,.66f,.34f},4.5f*fadeOut(t,0.f,.6f)); break;
        case Fx::CounterPing: break; // HUD only, including through fog.
        case Fx::Service:
            add(servicePoint(e,t),9.f,weldArc,3.3f*flicker*fadeOut(t,.53f,.95f));
            break;
        case Fx::Spawn: case Fx::Refit:
            add(e.to+up*3.f,18.f,linear(faction(battle.color(e.team))),6.f*(1-t));
            break;
        }
    }
    for(const auto& e:battle.remains) {
        if(e.fallenSoldier() || !battle.canSee(0,e.to)) continue;
        const float size=blastSize(e), live=smoothstep(.5f,1.2f,e.age)*fadeOut(e.age,2.8f,e.restLifetime()-1.f);
        add(e.from+up*(.5f*size),6.f+2.3f*size,{1,.42f,.12f},6.f*live*(.8f+.2f*std::sin(e.age*23.f+e.to.x)));
    }
    for(const auto& u:battle.units) if(battle.canSeeUnit(0,u)) {
        if(u.stunned(battle.ticks))
            add(centerOfUnit(u)+up,11.f,plasma,4.7f+1.7f*std::sin(battle.time*51+u.id));
        if(u.servicing && !u.stunned(battle.ticks)) add(centerOfUnit(u)+up,13.f,{.45f,.80f,1},6.f*(.45f+.55f*std::abs(std::sin((battle.time+.41f*u.id)*53.f))));
        if(damageWear(u)>.62f) add(centerOfUnit(u)+up*1.5f,12.f,{1,.42f,.12f},3.6f*(.8f+.2f*std::sin(battle.time*21.f+u.id)));
    }
    for(const auto& b:battle.buildings) if(b.progress>=1 && b.hp<.32f*b.maxHp &&
        (battle.allied(0,b.team) || battle.canSee(0,b.pos)))
        add(b.pos+up*(2.f*spec(b.type).half.y+2),24.f,{1,.42f,.12f},5.f*(.8f+.2f*std::sin(battle.time*19.f+b.id)));
    const auto count=std::min(found.size(),size_t(lampCount));
    std::partial_sort(found.begin(),found.begin()+count,found.end(),
        [](const Candidate& a,const Candidate& b){return a.weight>b.weight;});
    for(size_t i=0;i<count;++i) scene.lamps[i]=found[i].light;
    scene.limits.x=float(count);
}

// Replay the most recent contacts from the exact same ground samples used
// for tracks. A planted foot produces one kick, a crawler two rolling plumes.
// Wind keeps them moving after the unit stops or changes direction.
void Client::drawDust(const Battle& active,const Camera& cam,bool title,bool reduced) {
    if(active.winner>=0) return;
    const auto& history=qualityScene?qualityScene->tracks:title?menuTrails:trails;
    const auto frustum=Frustum::fromMatrix(cam.matrix());
    const Sprites fx(frame,cam);
    const bool snow=active.weather.snow>.4f;
    const bool desert=active.arena==Arena::Desert || active.arena==Arena::Canyon || active.arena==Arena::Giza;
    const Vec3 soil=dustOf(active.arena,active.weather.snow);
    int budget=reduced?96:900;
    for(auto it=history.rbegin();it!=history.rend() && budget>0;++it) {
        const auto& trail=*it;
        const float age=(active.ticks-trail.tick)/float(tickRate);
        if(age<0) continue;
        if(age>(reduced?.75f:1.7f)) break;
        if(trail.drive==3 || !frustum.intersects(trail.mid,16.f) || !active.canSee(0,trail.mid)) continue;
        const bool foot=trail.drive==2, road=trail.strength<.5f;
        const float life=age/(reduced?.75f:foot?1.3f:road?1.1f:1.7f);
        if(life>=1) continue;
        const float opacity=smoothstep(0.f,.08f,life)*(1-smoothstep(.12f,1.f,life))*(foot?.62f:.42f)*
                            (road && !snow?.40f:desert?1.f:.80f)*(1.f-.82f*active.weather.water);
        Rng rng(hash32(int(trail.mid.x*13),int(trail.mid.z*13),trail.tick));
        const auto fwd=normalize(trail.delta);
        const Vec3 side{fwd.z,0,-fwd.x};
        const Vec3 center=trail.mid+active.weather.wind*(age*.4f)+up*(.29f+age*(foot?2.2f:1.5f))
                          -fwd*(foot?.21f:3.28f+age);
        for(int i=0;i<(foot?1:2) && budget>0;++i) {
            const float edge=foot?0.f:(i?-1.f:1.f)*(trail.drive==1?2.64f:3.23f);
            const Vec3 p=center+side*(edge+rng.range(-.43f,.43f)+age*edge*.33f);
            if(cam.clipW(p)<Camera::minW) continue;
            fx.gas(p,(foot?1.5f:1.2f)*(1.f+1.9f*std::sqrt(life)),road && !snow?lerp(soil,Vec3{.24f,.23f,.22f},.6f):soil,
                   opacity,0,rng.unit());
            --budget;
        }
    }
}

void drawEffects(Frame& frame,const Camera& camera,const Battle& battle,const WorldData& world) {
    const auto frustum=Frustum::fromMatrix(camera.matrix());
    const Sprites fx(frame,camera);
    const Particles air{fx,{.09f,.72f,1},battle.weather.wind,dustOf(battle.arena,battle.weather.snow)};
    const auto& lots=coverFor(battle.ground());
    if(battle.night) for(int i=0;i<int(battle.street.size());++i) if(battle.streetLightOn(i)) {
        const auto p=battle.street[i].prop.head();
        if(!frustum.intersects(p,5.f) || !battle.canSee(0,p)) continue;
        const Vec3 tint=battle.arena==Arena::Polar?Vec3{.66f,.86f,1}:Vec3{1,.68f,.3f};
        fx.glow(p,2.4f,tint,3.8f);
    }
    // Flame jets rise from the same broken panes as the surviving geometry.
    for(const auto& lot:world.cityLots) {
        const auto& site=battle.city[lot.index];
        const int stage=site.stage();
        if(!stage || stage==3 || site.depot || !frustum.intersects(lots[lot.index].center,46.f) ||
           !battle.cityVisible(0,lot.index)) continue;
        for(int j=0;j<stage;++j) {
            const auto outlet=lot.vents[stage-1][j];
            if(outlet.y==0) continue;
            const auto seed=lot.index*.42f+j*.79f;
            air.blaze(outlet,battle.time,stage==1?1.32f:2.f,seed);
            air.exhaust(outlet,battle.time,seed,.61f,true,.53f);
        }
    }
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=battle.city[i];
        const bool fixing=site.depot && site.worker>=0 && site.hp>0;
        if(!fixing && !(site.bridge && site.progress>0 && !site.open) &&
           !(!site.bridge && site.hp>0 && site.stage()>0)) continue;
        const auto& plot=lots[i];
        if(!battle.cityVisible(0,i) || !frustum.intersects(plot.center,38.f)) continue;
        const auto floor=onGround(battle.ground(),plot.center);
        if(fixing) {
            if(auto u=battle.find(site.worker);u && battle.canSeeUnit(0,*u)) {
                const float t=battle.time;
                const float scale=std::clamp((2*plot.half.y-floor.y)/14.3f,.62f,1.7f);
                if(site.depot==Hospital) {
                    const auto pulse=.5f+.5f*std::sin(t*6);
                    const auto cross=centerOfUnit(*u)+up*(3.3f+pulse);
                    for(auto axis:{camera.down(),camera.right()})
                        fx.ribbon(cross-axis,cross+axis,.6f,{.20f,1,.62f},2.f,1.f,Sprite::Streak,{.9f,1},{1,1});
                    fx.glow(cross,2.6f,{.20f,1,.62f},1.f+pulse);
                } else {
                    const Vec3 source=floor+Vec3{3.4f*.099f*plot.half.x,(site.stage()==2?9.5f:14.4f)*scale,
                        5.7f*.099f*plot.half.z*std::sin(t*.58f)};
                    const Vec3 tip=centerOfUnit(*u)+radial(4*t)*1.3f+up*2.7f;
                    constexpr Vec3 mint{.20f,1,.62f};
                    fx.ribbon(source,tip,.70f,mint,1.8f,1.f,Sprite::Streak,{.9f,1},{1,1});
                    fx.ribbon(source,tip,.18f,{.75f,1,.90f},11.f,1.f,Sprite::Streak,{.9f,1},{1,1});
                    fx.glow(source,2.f,mint,5.f);
                    fx.glow(tip,3.f,mint,6.f+1.5f*std::sin(t*42));
                    Rng rng(hash32(i,int(t*7)));
                    air.sparks(tip,wrap(t*7,1.f),5.2f,rng,11,mint);
                }
            }
            if(!site.stage()) continue;
        }
        if(site.bridge) {
            const auto tip=floor+Vec3{std::cos(battle.time*1.8f)*9.f,1.15f,3.8f};
            Rng rng(hash32(i,int(battle.time*13)));
            fx.glow(tip,2.6f,{.34f,.82f,1},8.f);
            air.sparks(tip,.14f,5.6f,rng,12);
            continue;
        }
        const float height=(plot.half.y*2-floor.y)*(site.stage()==2?.24f:.61f);
        const Vec3 outlet=floor+up*height;
        air.exhaust(outlet,battle.time,float(i)*.83f,1.5f,true);
        if(site.stage()==2) {
            air.exhaust(outlet+Vec3{4,0,-2},battle.time,float(i)*.42f,1.9f,true,.5f);
            air.blaze(outlet+Vec3{4,0,-2},battle.time,2.9f,float(i)*.31f);
        }
    }
    for(const auto& b:battle.buildings) {
        if((battle.allied(0,b.team) || battle.canSee(0,b.pos)) && frustum.intersects(b.pos,36.f) && camera.clipW(b.pos)>=Camera::minW)
            air.industry(b,battle);
    }
    for(const auto& u:battle.units) {
        const float wear=damageWear(u);
        const bool stunned=u.stunned(battle.ticks);
        const bool busy=stunned || u.servicing || u.extraction>0;
        if((!busy && wear==0) || !battle.canSeeUnit(0,u) ||
           !frustum.intersects(u.pos,22.f) || camera.clipW(u.pos)<Camera::minW) continue;
        if(wear>0) air.damage(u,battle.time,wear);
        if(stunned) air.overload(u,battle.ticks);
        else if(busy) air.work(u,battle);
    }
    for(const auto& a:battle.wildlife) {
        if(!a.aquatic() || !frustum.intersects(a.pos,14.f) || camera.clipW(a.pos)<Camera::minW ||
           !battle.canSee(0,a.pos)) continue;
        if(a.hp>0) {
            // Breathing mist peaks at the crest of the same dive used by the flukes.
            const float phase=wrap(battle.time*.91f+a.home.x-1.24f,tau);
            if(phase>.92f) continue;
            const Vec3 direction{std::sin(a.yaw),0,-std::cos(a.yaw)};
            for(int j=0;j<4;++j) {
                const float f=phase-.085f*j;
                if(f<0 || f>.65f) continue;
                const auto p=a.pos+direction*(2.5f-a.speed*f)+up*(1.71f+6.f*f)+battle.weather.wind*(.11f*f);
                fx.gas(p,.55f+2.35f*f,steam,.53f*fadeOut(f,.17f,.65f),0,.29f*j);
            }
        } else {
            const float f=float(battle.ticks-a.deathTick)/animalTrailTicks;
            if(f>=1) continue;
            fx.ring(a.pos+up*.34f,3.8f+9*f,{.71f,.89f,1},.53f*sq(1-f),0,a.home.z);
            fx.gas(a.pos+up*.28f,2.4f+5*f,{.32f,.048f,.028f},.62f*(1-f),0,.8f);
        }
    }
    for(const auto& e:battle.remains)
        if((battle.allied(0,e.team) || battle.canSee(0,e.to)) && frustum.intersects(e.to,40.f)) {
            Rng rng(hash32(int(e.to.x*80),int(e.to.y*80),seedOf(e)));
            if(e.age<4.5f) air.explosion(e,rng);
            air.remains(e);
        }
    for(Effect e:battle.effects) {
        if(e.duration<=0 || e.age>=e.duration || !reveal(battle,e)) continue;
        if(camera.clipW(e.to)<Camera::minW && camera.clipW(e.from)<Camera::minW) continue;
        const bool blast=e.kind==Fx::Wreck || e.kind==Fx::Explosion;
        if(blast && !frustum.intersects(e.to,blastReach(e))) continue;
        Particles pen=air;
        pen.owner=linear(faction(battle.color(e.team)));
        // The post-match clock advances particles with simulation ticks frozen.
        // Seed their paths from immutable endpoints, including for the final wreck.
        Rng rng(hash32(int(e.to.x*80),int(e.to.y*80),seedOf(e)));
        const float t=saturate(e.age/e.duration);
        switch(e.kind) {
        case Fx::Flame: pen.flamethrower(e,t,rng); break;
        case Fx::Arc: pen.discharge(e,t); break;
        case Fx::Slag: if(frustum.intersects(e.to,25.f)) pen.slag(e,battle,rng); break;
        case Fx::Sonic: pen.sonic(e,battle); break;
        case Fx::Resonance: if(e.age<.36f) pen.resonance(e,e.age/.36f,rng); break;
        case Fx::Cannon: pen.cannon(e,t,rng); break;
        case Fx::Laser: pen.laser(e,t,rng); break;
        case Fx::Bullet: pen.bullet(e,t,rng); break;
        case Fx::Shell: case Fx::Rocket: pen.missile(e,t,rng); break;
        case Fx::Explosion: case Fx::Wreck: pen.explosion(e,rng); break;
        case Fx::Impact: pen.impact(e,rng); break;
        case Fx::CounterPing: break;
        case Fx::Service: pen.service(e,t,rng); break;
        case Fx::Spawn: case Fx::Refit: pen.spawn(e,t,rng); break;
        }
    }
}
} // namespace tc
