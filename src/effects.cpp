#include "client.hpp"
#include "core/random.hpp"

namespace tc {
namespace {
constexpr Vec3 up{0,1,0};
constexpr float tau = 2*kPi<float>;
constexpr Ink flame = rgb(0xff6722), hot = rgb(0xffefb7), soot = rgb(0x302d32);
constexpr Vec2 solid{.5f/Atlas::width, .5f/Atlas::height};

Vec3 radial(float a) { return {std::cos(a), 0, std::sin(a)}; }

float blastSize(const Effect& e) {
    if(e.kind==Fx::Explosion && e.phase>0) return e.baseYaw*(e.phase>=3?.88f:.55f);
    if(e.kind!=Fx::Wreck) return 4.1f;
    if(e.structure!=Structure::Count) return .49f*buildCell*footprint(e.structure)+1.5f;
    if(infantry(e.role)) return 1.77f;
    if(isVehicle(e.role)) return e.design.hull?8.f:6.7f;
    return e.role==Role::Harvester || e.role==Role::Gunboat ? 6.1f : 5.41f;
}

// Each effect uses the simulation clock and a seed fixed at emission. A pause,
// a camera turn or a slow frame cannot change the path of a spark.
struct Particles {
    Hud& hud;
    const Camera& camera;
    float ppm;
    Ink ownerColor=ice;
    Vec3 breeze{4.3f,0,-1.95f};

    void glow(Vec2 p, float radius, Ink ink, float opacity) const {
        if (opacity < .005f || radius < .4f || p.x < -radius || p.y < -radius ||
            p.x > camera.width + radius || p.y > camera.height + radius) return;
        static const auto rim = [] {
            std::array<Vec2,12> edge{};
            for (int i=0; i<12; ++i) edge[i] = {std::cos(i*tau/12), std::sin(i*tau/12)};
            return edge;
        }();
        const OverlayVertex center{p,solid,alpha(ink,opacity)};
        OverlayVertex last{p+rim.back()*radius,solid,alpha(ink,0)};
        for (auto v : rim) {
            OverlayVertex next{p+v*radius,solid,last.color};
            hud.vertices->insert(hud.vertices->end(), {center,last,next});
            last=next;
        }
    }

    // A streak fades from the trailing edge to a bright, wider leading edge.
    void streak(Vec2 a, Vec2 b, float width, Ink tail, Ink head) const {
        auto d=b-a;
        if (dot(d,d)<.01f) return;
        const Vec2 across=normalize(Vec2{-d.y,d.x})*(width*.5f);
        const OverlayVertex a0{a-across*.38f,solid,tail}, a1{a+across*.38f,solid,tail};
        const OverlayVertex b0{b-across,solid,head}, b1{b+across,solid,head};
        hud.vertices->insert(hud.vertices->end(), {a0,b0,b1,a0,b1,a1});
    }

    void flash(Vec2 p, Vec2 dir, float strength, float size, Ink color) const {
        if (strength<=0) return;
        const float r=size*std::clamp(ppm,5.f,34.f)*(.48f+.52f*strength);
        glow(p,r*1.52f,color,.55f*strength);
        glow(p,r*.63f,hot,strength);
        streak(p+dir*(r*1.62f),p,std::max(1.4f,.37f*r),alpha(color,0),alpha(white,strength));
    }

    void sparks(Vec3 source, float t, float scale, Rng& rng, int count, Ink color) const {
        const float width=std::clamp(ppm*.115f,.97f,3.8f);
        for (int i=0; i<count; ++i) {
            const float life=t/rng.range(.57f,1.08f);
            const Vec3 v=radial(rng.range(0,tau))*rng.range(.42f,1.32f)+up*rng.range(.32f,1.28f);
            if (life>=1) continue;
            const auto at=[&](float u) {
                return camera.screen(source + (v*u-up*(.98f*u*u))*scale);
            };
            const Vec2 tail=at(std::max(0.f,life-.16f)), head=at(life);
            streak(tail,head,width,alpha(color,.12f),alpha(hot,1-life*life));
            if (scale>4) glow(head,width*2.7f,color,.76f*(1-life));
        }
    }

    // Negative atlas coordinates select procedural gas in hud.frag. Channels
    // are heat/brightness, fixed noise offset, smoke flag and opacity.
    void puff(Vec2 p,float r,float heat,float seed,bool smoke,float opacity,bool dust=false) const {
        if(opacity<.008f || r<.9f || p.x< -r || p.y< -r ||
           p.x>camera.width+r || p.y>camera.height+r) return;
        const Ink data=uint32_t(saturate(heat)*255) | (uint32_t(wrap(seed,1.f)*255)<<8) |
                       (dust?0x400000u:smoke?0xff0000u:0u) | (uint32_t(saturate(opacity)*255)<<24);
        const OverlayVertex a{p-Vec2{r,r},{-5,-1},data}, b{p+Vec2{r,-r},{-3,-1},data};
        const OverlayVertex c{p+Vec2{r,r},{-3,1},data}, d{p+Vec2{-r,r},{-5,1},data};
        hud.vertices->insert(hud.vertices->end(),{a,b,c,a,c,d});
    }

    void fuel(Vec2 from,Vec2 to,float width,float start,float reach,float opacity,float seed) const {
        if(opacity<.01f || length(to-from)<1.f) return;
        const auto axis=normalize(to-from);
        const Vec2 across{-axis.y,axis.x};
        const float u=.18f+start,v=.18f+reach;
        const auto tail=across*(width*u);
        const auto tip=across*(width*v);
        const auto data=alpha(uint32_t(start*255) | (uint32_t(seed*255)<<8) | (uint32_t(reach*255)<<16),opacity);
        const OverlayVertex a{from-tail,{-8,-u},data}, b{from+tail,{-8,u},data};
        const OverlayVertex c{to+tip,{-7,v},data}, d{to-tip,{-7,-v},data};
        hud.vertices->insert(hud.vertices->end(),{a,b,c,a,c,d});
    }

    // Steam is emitted continuously rather than tied to the render rate.
    // Wind and turbulence increase with a parcel's height above its stack.
    void exhaust(Vec3 outlet,float time,float seed,float scale,bool smoke) const {
        const Vec3 wind=breeze*.2f;
        const Ink base=smoke?rgb(0x282832):rgb(0xcfe8ef);
        const int count=smoke?13:10;
        for(int i=0;i<count;i++) {
            const float phase=time*(smoke?.32f:.48f)+seed-i/float(count);
            const float u=phase-std::floor(phase);
            const float wave=seed*15.3f+i*9.41f+u*4.73f;
            const float spread=.14f+u*1.1f;
            const Vec3 point=outlet+scale*(up*(u*(smoke?11.8f:8.6f))+wind*(5.2f*u*u)
                                           +radial(wave)*spread);
            const auto p=camera.screen(point);
            const float fade=smoothstep(0.f,.09f,u)*(1-smoothstep(.22f,1.f,u));
            const float size=ppm*(.84f+2.42f*u)*scale;
            glow(p,size*1.52f,base,fade*.23f);
            puff(p,size*1.14f,smoke?.16f:1.f,seed+i*.29f,true,fade*(smoke?.46f:.31f));
        }
    }

    void arc(Vec3 a,Vec3 b,float clock,int seed) const {
        const float pulse=std::sin(clock*6.7f+seed)+.5f*std::sin(clock*14.f+seed);
        if (pulse<.37f) return;
        Rng rng(hash32(int(clock*22),seed));
        const float w=std::clamp(.094f*ppm,.91f,3.8f);
        Vec2 prev=camera.screen(a);
        constexpr Ink blue=rgb(0x5ca8ff);
        const float bright=saturate(pulse+.1f);
        for(int i=1;i<=9;i++) {
            const float t=i/9.f;
            const Vec3 kink{rng.range(-.29f,.29f),rng.range(.24f,.89f),rng.range(-.17f,.17f)};
            const auto q=camera.screen(lerp(a,b,t)+kink*(4*t*(1-t)));
            hud.line(prev,q,w*6.32f,alpha(blue,.24f*bright));
            hud.line(prev,q,w*2.83f,alpha(ice,.77f*bright));
            hud.line(prev,q,w,alpha(white,bright));
            prev=q;
        }
        for(const auto point:{a,b}) {
            glow(camera.screen(point),ppm*.92f,blue,bright*.9f);
            glow(camera.screen(point),ppm*.35f,white,bright);
        }
    }

    void industry(const Building& b,const Battle& battle) const {
        if(b.progress<1.f || ppm<1.6f) return;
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
            const auto weld=b.pos+half*face;
            const float t=wrap(beat,1.f);
            constexpr Ink plasma=rgb(0x56ffae);
            glow(camera.screen(weld),2.3f*ppm,plasma,.87f*(1.f-t));
            glow(camera.screen(weld),.67f*ppm,white,1.f-t);
            sparks(weld,t,3.8f,rng,11,plasma);
        }
        if(!b.disabled) switch(b.type) {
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
                exhaust(stack,time,seed+.39f*i,i==1?1.18f:.86f,true);
            }
            break;
        case Structure::HQ:
            for(int i:{-1,1}) exhaust(b.pos+Vec3{10.45f*i,9.23f,4.58f*i},time,seed+i*.27f,.79f,false);
            break;
        case Structure::Factory:
            exhaust(b.pos+Vec3{0,10.96f,-2.1f*sign},time,seed,b.queue.empty()?.73f:1.26f,false);
            break;
        default: break;
        }
        if(b.hp<b.maxHp*.4f) {
            const auto half=spec(b.type).half;
            exhaust(b.pos+half*Vec3{.63f,1.63f,.41f},time,seed+7.f,1.42f,true);
        }
    }

    void damage(const Unit& u,float time,float wear) const {
        const float seed=.618034f*u.id;
        const Vec3 rear{-std::sin(u.baseYaw),0,std::cos(u.baseYaw)};
        const Vec3 flank=Vec3{rear.z,0,-rear.x}*(u.id%2?1.42f:-1.42f);
        const Vec3 outlet=centerOfUnit(u)+up*.52f+rear*1.89f+flank;
        const Vec3 drift=breeze+up*(6.6f+6.9f*wear)-u.velocity*.83f;
        // The stream grows darker and longer as the hull deteriorates.
        for(int i=6;i>=0;--i) {
            const float phase=time*.86f+seed+i/7.f;
            const float age=wrap(phase,1.f);
            const float noise=std::floor(phase)*.38197f+.113f*i;
            const Vec3 plume=outlet+(drift+radial(noise*19.7f+age*2.7f)*1.32f)*age;
            puff(camera.screen(plume),ppm*(1.86f+age*3.45f)*(.83f+.43f*wear),
                 .33f-.29f*wear+.071f*age,noise,true,(.51f+.49f*wear)*(1-age*age));
        }
        // Keep burst timing independent of health changes during repairs.
        const float clock=time*.63f+seed;
        const float t=wrap(clock,1.f)/.16f;
        if(t<1) {
            Rng rng(hash32(u.id,int(clock)));
            sparks(outlet,t,4.24f,rng,5+int(wear*6),flame);
            glow(camera.screen(outlet),ppm*2.2f,hot,.76f*(1.f-t));
        }
        if(wear>.75f) {
            const float fire=wrap(time*3.1f+seed,1.f);
            puff(camera.screen(outlet+up*(fire*1.64f)),ppm*(1.17f+fire),1.f-fire*.61f,
                 seed+fire,false,(wear-.75f)*3.8f*(1-fire));
        }
    }

    void work(const Unit& u,const Battle& battle) const {
        if(ppm<2.f) return;
        const bool harvest=u.role==Role::Harvester && u.extraction>0 && u.gathering;
        if(!u.servicing && !harvest) return;
        const bool crane=u.role==Role::RepairTruck;
        const float yaw=harvest?u.baseYaw:u.yaw;
        const Vec3 dir{std::sin(yaw),0,-std::cos(yaw)},right=cross(dir,up);
        const float t=battle.time+.41f*u.id;
        if(harvest) {
            // Gem fragments follow the collecting teeth back into the chute.
            for(int i=0;i<12;i++) {
                const float f=wrap(2.94f*t+i*.283f,1.f);
                const auto point=u.pos+dir*(6.73f-2.95f*f)+right*(3.74f*std::sin(5.2f*i))
                                +up*(.68f+2.02f*f+5.4f*f*(1-f));
                const auto p=camera.screen(point);
                glow(p,.24f*ppm,gold,1-f);
                streak(camera.screen(point+dir*.36f),p,std::max(1.3f,ppm*.1f),
                       alpha(flame,0),alpha(hot,1-f));
            }
            return;
        }
        const Vec3 tip=u.pos+(crane?dir*6.6f+up*5.f:dir*1.78f+up*2.36f+right*.58f);
        const float light=.49f+.5f*std::abs(std::sin(t*53.f));
        const Ink plasma=u.capturing?gold:rgb(0x72efff);
        glow(camera.screen(tip),ppm*(crane?2.36f:1.64f),plasma,light);
        glow(camera.screen(tip),ppm*.62f,white,light);
        Rng rng(hash32(u.id,int(t*4)));
        sparks(tip,wrap(t*4,1.f),crane?3.7f:2.08f,rng,crane?9:5,plasma);
    }

    // Each burst overlaps the previous one. Fuel leaves the nozzle as a thin
    // white core, atomizes into rolling orange lobes, then lifts at impact.
    void flamethrower(const Effect& e,float t,Rng& rng) const {
        const auto start=camera.screen(e.from), end=camera.screen(e.to);
        const auto dir=normalize(end-start);
        const auto side=normalize(cross(e.to-e.from,up));
        const float reach=std::min(1.f,t/.36f);
        const float tail=saturate((t-.52f)/.38f);
        const float live=(1-smoothstep(.72f,.96f,t));
        const float hotJet=1-smoothstep(.35f,.57f,t);
        const float spread=std::clamp(length(e.to-e.from)*.061f,.63f,1.73f);
        const float theta=t*19.f+rng.range(0,tau);
        auto at=[&](float u) {
            const float twist=theta-7.f*u;
            const auto drift=side*(.29f*std::sin(twist))+up*(.17f+.3f*std::cos(twist));
            return lerp(e.from,e.to,u)+drift*(u*spread)+up*(1.9f*u*(1-u));
        };
        // Cooler soot rides above last frame's hot flow.
        for(int i=0;i<7;i++) {
            const auto p=at(rng.range(.5f,.995f))+up*(t*t*6.2f)+side*rng.range(-1.3f,1.3f);
            glow(camera.screen(p),ppm*(1.f+t*2.35f),soot,.4f*smoothstep(.23f,.58f,t)*(1-t));
        }
        flash(start,dir,hotJet,1.54f,hot);
        const float opacity=live*saturate((reach-tail)*6.f);
        const Vec2 a=camera.screen(at(tail)),b=camera.screen(at(reach));
        fuel(a,b,ppm*spread*2.27f,tail,reach,.89f*opacity,rng.unit());
        for(int i=1;i<=13;i++) {
            const float u=lerp(tail,reach,i/13.f);
            const Vec3 point=at(u);
            const Vec2 p=camera.screen(point);
            const float w=ppm*(.42f+spread*u)*rng.range(.82f,1.32f);
            const float intensity=opacity*(1-.28f*u);
            glow(p,2.52f*w,flame,.22f*intensity);
            const Vec3 flick=up*rng.range(.21f,1.8f)+side*rng.range(-1.78f,1.78f);
            const Vec2 tongue=camera.screen(point+flick*(u*spread));
            puff(tongue,w*1.3f,.93f,rng.unit(),false,.59f*intensity);
            if(i%2==0) streak(tongue+Vec2{0,-w},p,w*.091f,alpha(flame,0),alpha(gold,intensity));
        }
        if(t>.36f) {
            const float hit=(t-.36f)/.64f;
            for(int i=0;i<6;i++) {
                const auto point=e.to+radial(i*2.4f)*(spread*rng.range(.8f,1.9f)*std::sqrt(hit))
                                      +up*(hit*rng.range(2.f,6.6f));
                const auto p=camera.screen(point);
                const float w=ppm*spread*rng.range(.61f,1.36f);
                glow(p,w*2.05f,flame,.28f*(1-hit));
                puff(p,w*1.52f,1-hit*.61f,rng.unit(),false,.72f*(1-hit));
            }
            sparks(e.to,hit,spread*2.62f,rng,11,flame);
        }
    }

    // One plume per secondary detonation. Hot material expands quickly and
    // turns to smoke; the buoyant smoke cap keeps rising as debris falls.
    void fireball(Vec3 origin,float t,float radius,Rng& rng) const {
        const float heat=1-smoothstep(.054f,.46f,t);
        const float fog=smoothstep(.08f,.27f,t)*(1-smoothstep(.49f,1.f,t));
        const float r=ppm*radius;
        const Vec2 p=camera.screen(origin);
        for(int i=0;i<6;i++) {
            const Vec3 wind=Vec3{.63f,0,-.28f}*t;
            const Vec3 drift=radial(i*2.4f)*rng.range(.44f,1.31f)+up*rng.range(1.02f,2.56f);
            const auto center=camera.screen(origin+(wind+drift)*(radius*t));
            const float size=r*rng.range(.43f,.96f)*(.66f+t);
            glow(center,size*1.45f,soot,.21f*fog);
            puff(center,size*1.18f,.18f,rng.unit(),true,.51f*fog);
        }
        glow(p,r*1.39f,flame,.53f*heat);
        for(int i=0;i<7;i++) {
            const auto off=radial(i*2.4f)*rng.range(.37f,1.18f)+up*rng.range(-.17f,1.51f);
            const Vec2 point=camera.screen(origin+off*(radius*std::sqrt(t)*1.34f));
            const float size=r*rng.range(.38f,.84f)*(.59f+heat*.41f);
            glow(point,size*1.69f,rgb(0xfd3609),.37f*heat);
            puff(point,size*1.26f,heat*rng.range(.83f,1.38f),rng.unit(),false,.84f*heat);
        }
        const float flash=1-smoothstep(.04f,.22f,t);
        glow(p,r*1.07f,hot,flash*.79f);
        glow(p,r*.63f,white,flash);
    }

    void explosion(const Effect& e,float t,Rng& rng) const {
        if(e.fallenSoldier()) {
            // A small impact and the fall replace the vehicle fireball.
            const auto impact=camera.screen(e.to);
            puff(impact,ppm*(.7f+1.25f*t),.41f,rng.unit(),false,.32f*(1.f-t),true);
            return;
        }
        const bool structure=e.structure!=Structure::Count;
        const bool wreck=e.kind==Fx::Wreck;
        const float size=blastSize(e);
        // Keep the dust front on the ground while the hot core erupts from
        // the reactor. A downed drone bursts in midair.
        if (t<.42f && e.role!=Role::Helicopter && e.role!=Role::Bomber &&
            e.role!=Role::Carrier && e.role!=Role::Dropship) {
            const float radius=size*(.35f+2.88f*std::sqrt(t));
            const float fade=sq(1-t/.42f);
            Vec2 prev=camera.screen(e.from+radial(0)*radius);
            for(int i=1;i<=46;i++) {
                const auto next=camera.screen(e.from+radial(i*tau/46)*radius);
                hud.line(prev,next,std::max(1.f,.26f*ppm),alpha(hot,.68f*fade));
                if(wreck) glow(next,ppm*size*.38f,rgb(0xd0a47d),.41f*fade);
                prev=next;
            }
        }
        fireball(e.to,t,.84f*size,rng);
        sparks(e.to,t,size*2.61f,rng,structure?46:wreck?28:17,flame);
        if(e.kind==Fx::Explosion && e.phase>0) {
            // A rolling dust front hugs the footprint after the upper floors fail.
            for(int i=0;i<20;++i) {
                const float f=saturate((t-rng.range(0,.24f))/.76f);
                const auto point=e.from+radial(i*2.4f)*size*(.32f+1.18f*std::sqrt(f))
                                +up*(1.15f+size*f*rng.range(.28f,.91f));
                const float opacity=smoothstep(.02f,.21f,f)*(1-smoothstep(.37f,1.f,f));
                const float span=ppm*size*rng.range(.25f,.67f)*(.7f+f);
                glow(camera.screen(point),span*1.35f,rgb(0xb99872),opacity*.46f);
                puff(camera.screen(point),span,.38f,rng.unit(),true,opacity*.52f);
            }
        }
        if(!wreck || size<3.f || ppm<1.6f) return;
        // Fuel cells and secondary magazines cook off in a rolling cascade.
        const int charges=structure ? footprint(e.structure)+2 : 2;
        for(int i=0;i<charges;i++) {
            const float delay=.073f*i+.05f;
            const float u=(t-delay)/(.93f-delay);
            const auto center=e.from+(radial(2.4f*i)*.74f+up*(.16f+.14f*(i%3)))*size;
            if(u<=0 || u>=1) continue;
            fireball(center,u,size*(structure?.49f:.41f),rng);
            sparks(center,u,size*1.63f,rng,12,flame);
        }
    }

    void missile(const Effect& e, float t, Rng& rng) const {
        const bool shell=e.kind==Fx::Shell;
        const float flight=shell ? 1.f : .66f;
        const float u=std::min(t/flight,1.f);
        const auto at=[&](float progress) {
            return camera.screen(e.trajectory(progress));
        };
        const Vec2 head=at(u);
        const Vec2 dir=normalize(head-at(std::max(0.f,u-.025f)));
        const float fade=shell ? 1.f : 1-smoothstep(flight,1.f,t);
        const float w=std::clamp(ppm*(shell?.33f:.2f),1.2f,8.f);
        flash(at(0),normalize(at(.05f)-at(0)),1-saturate(e.age/.115f),shell?2.16f:.89f,flame);
        // Leave the vapor at the positions the round has already crossed.
        const float trail=shell ? .18f : .31f;
        for (int i=10; i>0; --i) {
            const float s=i*.1f;
            if (u<s*trail) continue;
            Vec2 q=at(u-s*trail)-Vec2{0,ppm*.51f*s};
            glow(q,w*(1.12f+2.4f*s),rgb(0xdac6a7),fade*(1-s)*.30f);
        }
        const auto tail=at(std::max(0.f,u-.072f));
        streak(tail,head,w*2.35f,alpha(ownerColor,0),alpha(ownerColor,.72f*fade));
        streak(tail,head,w,alpha(ownerColor,0),alpha(hot,fade));
        flash(head,-dir,fade,shell?1.13f:.69f,shell?ownerColor:flame);
        if (t>flight) {
            const float hit=(t-flight)/(1-flight);
            glow(head,ppm*(.7f+hit),soot,.39f*(1-hit));
            flash(head,-dir,1-hit,1.21f,flame);
            sparks(e.to,hit,2.4f,rng,4,flame);
        }
    }

    // Direct-fire emplacements have a flatter, faster shot than mortar shells.
    void cannon(const Effect& e, float t, Rng& rng) const {
        const Vec2 a=camera.screen(e.from), b=camera.screen(e.to), dir=normalize(b-a);
        const float width=std::clamp(.31f*ppm,1.7f,8.f);
        const float blast=1-smoothstep(.04f,.46f,t);
        flash(a,dir,blast,2.38f,flame);
        const Vec2 side{-dir.y,dir.x};
        for (float sign:{-1.f,1.f}) {
            const auto plume=a+(dir*.74f+side*sign)*(ppm*(.36f+1.94f*t));
            flash(plume,side*sign,blast,.96f,gold);
            glow(plume,ppm*(.68f+2.53f*t),rgb(0xdac6a7),.36f*(1-blast)*(1-t));
        }
        constexpr float flight=.56f;
        if (t<flight) {
            const auto head=lerp(a,b,t/flight);
            const auto tail=head-dir*std::min(length(head-a),ppm*12.f);
            streak(tail,head,width*2.7f,alpha(ownerColor,0),alpha(ownerColor,.86f));
            streak(tail,head,width,alpha(gold,.05f),hot);
            glow(head,width*2.6f,hot,.88f);
        } else {
            const float hit=(t-flight)/(1-flight);
            flash(b,-dir,1-hit,2.12f,flame);
            sparks(e.to,hit,3.8f,rng,9,flame);
        }
    }

    void shot(const Effect& e, float t, Rng& rng) const {
        const bool laser=e.kind==Fx::Laser;
        const Vec2 a=camera.screen(e.from), b=camera.screen(e.to), dir=normalize(b-a);
        const float w=std::clamp(ppm*.10f,.98f,3.8f);
        const Ink color=laser?ownerColor:flame;
        flash(a,dir,1-smoothstep(0.f,.67f,t),laser?1.03f:.76f,color);
        if (laser) {
            const float beam=1-smoothstep(.13f,1.f,t);
            hud.line(a,b,6*w,alpha(color,.18f*beam));
            hud.line(a,b,2.63f*w,alpha(color,.84f*beam));
            hud.line(a,b,w,alpha(white,beam));
        } else {
            const float u=std::min(1.f,.17f+1.33f*t);
            const Vec2 head=lerp(a,b,u);
            const Vec2 tail=head-dir*std::min(length(head-a),ppm*7.7f);
            const float fade=1-smoothstep(.55f,.81f,t);
            streak(tail,head,w*2.6f,alpha(ownerColor,0),alpha(ownerColor,.65f*fade));
            streak(tail,head,w,alpha(gold,.12f*fade),alpha(hot,fade));
        }
        const float start=laser?0.f:.58f;
        if (t>=start) {
            const float h=(t-start)/(1-start);
            flash(b,-dir,1-h,laser?1.29f:.72f,color);
            sparks(e.to,h,laser?2.57f:1.55f,rng,laser?6:3,color);
        }
    }

    void spawn(const Effect& e, float t, Rng& rng) const {
        for (int i=0; i<14; ++i) {
            const float u=saturate((t-rng.range(0,.27f))/.73f);
            const Vec3 point=e.to+radial(i*tau/14)*rng.range(3.43f,4.76f)+up*(u*9);
            const Vec2 p=camera.screen(point);
            const float light=4*u*(1-u);
            streak(camera.screen(point-up*1.61f),p,std::clamp(ppm*.14f,1.f,4.f),
                   alpha(ownerColor,0),alpha(ownerColor,light));
            glow(p,ppm*.43f,white,light*.87f);
        }
    }
};
} // namespace

float effectRadius(const Effect& e) {
    if(e.duration<=0 || e.age>=e.duration || e.fallenSoldier()) return 0.f;
    const float t=saturate(e.age/e.duration);
    if(e.kind==Fx::Flame) return 9.f*smoothstep(.15f,.34f,t)*(1-smoothstep(.42f,1.f,t));
    if(e.kind!=Fx::Wreck && e.kind!=Fx::Explosion) return 0.f;
    return std::min(30.f,blastSize(e)*(1.37f+1.23f*smoothstep(0.f,.13f,t)))*(1-smoothstep(.17f,.71f,t));
}

// Replay the most recent contacts from the exact same ground samples used
// for tracks. A planted foot produces one kick, a crawler two rolling plumes.
// Wind keeps them moving after the unit stops or changes direction.
void Client::drawDust(const Battle& active,const Camera& cam,bool title) {
    if(active.winner>=0) return;
    const auto& history=title?menuTrails:trails;
    const auto frustum=Frustum::fromMatrix(cam.matrix());
    const bool snow=active.weather.snow>.4f;
    const bool desert=active.arena==Arena::Desert || active.arena==Arena::Canyon;
    int budget=900;
    for(auto it=history.rbegin();it!=history.rend() && budget>0;++it) {
        const auto& trail=*it;
        const float age=(active.ticks-trail.tick)/float(tickRate);
        if(age>1.36f) break;
        if(trail.drive==3 || !frustum.intersects(trail.mid,16.f) || !active.canSee(0,trail.mid)) continue;
        const bool foot=trail.drive==2, road=trail.strength<.5f;
        const float life=age/(foot?1.14f:road?.89f:1.36f);
        if(life>=1) continue;
        const float tone=snow?1.f:road?.62f:desert?.41f:trail.strength>.9f?.05f:.25f;
        const float opacity=(1-smoothstep(.15f,1.f,life))*(foot?.83f:.57f)*
                            (road && !snow?.35f:desert?1.f:.87f)*(1.f-.82f*active.weather.water);
        Rng rng(hash32(int(trail.mid.x*13),int(trail.mid.z*13),trail.tick));
        const auto fwd=normalize(trail.delta);
        const Vec3 side{fwd.z,0,-fwd.x};
        const Vec3 center=trail.mid+active.weather.wind*(age*.4f)+up*(.29f+age*(foot?2.54f:1.89f))
                          -fwd*(foot?.21f:3.28f+age);
        for(int i=0;i<(foot?1:2) && budget>0;++i) {
            const float edge=foot?0.f:(i?-1.f:1.f)*(trail.drive==1?2.64f:3.23f);
            const Vec3 p=center+side*(edge+rng.range(-.43f,.43f)+age*edge*.33f);
            if(cam.clipW(p)<Camera::minW) continue;
            const Particles fx{hud,cam,cam.ppm(p)};
            const float radius=fx.ppm*(foot?1.64f:1.37f)*(1.f+1.83f*std::sqrt(life));
            fx.puff(cam.screen(p),radius,tone,rng.unit(),false,opacity,true);
            --budget;
        }
    }
}

void drawEffects(Hud& hud, const Camera& camera, const Battle& battle) {
    const auto frustum=Frustum::fromMatrix(camera.matrix());
    {
        const auto& lots=coverFor(battle.arena);
        for(int i=0;i<citySiteCount;++i) {
            const auto& site=battle.city[i];
            const bool fixing=site.depot && site.worker>=0 && site.hp>0;
            if(!fixing && !(site.bridge && site.progress>0 && !site.open) &&
               !(site.hp>0 && site.stage()>0)) continue;
            const auto& plot=lots[i];
            if(!battle.canSee(0,plot.center) || !frustum.intersects(plot.center,38.f)) continue;
            const auto floor=onGround(battle.arena,plot.center);
            Particles fx{hud,camera,camera.ppm(floor),ice,battle.weather.wind};
            if(fixing) {
                if(auto u=battle.find(site.worker);u && battle.canSeeUnit(0,*u)) {
                    const float t=battle.time;
                    const float scale=std::clamp((2*plot.half.y-floor.y)/14.3f,.62f,1.7f);
                    auto source=floor+Vec3{3.4f*.099f*plot.half.x,14.4f*scale,
                        5.7f*.099f*plot.half.z*std::sin(t*.58f)};
                    auto tip=centerOfUnit(*u)+radial(4*t)*1.3f+up*2.7f;
                    const auto a=camera.screen(source),z=camera.screen(tip);
                    constexpr Ink mint=rgb(0x74ffcb);
                    fx.streak(a,z,fx.ppm*.61f,alpha(mint,.14f),alpha(mint,.85f));
                    fx.streak(a,z,fx.ppm*.24f,alpha(white,.38f),white);
                    fx.glow(a,fx.ppm*2,mint,.8f);
                    fx.glow(z,fx.ppm*3.1f,mint,.63f+.24f*std::sin(t*42));
                    Rng rng(hash32(i,int(t*7)));
                    fx.sparks(tip,wrap(t*7,1.f),5.2f,rng,11,mint);
                }
                if(!site.stage()) continue;
            }
            if(site.bridge) {
                const auto tip=floor+Vec3{std::cos(battle.time*1.8f)*9.f,1.15f,3.8f};
                Rng rng(hash32(i,int(battle.time*13)));
                fx.glow(camera.screen(tip),fx.ppm*2.44f,ice,.87f);
                fx.sparks(tip,.14f,5.6f,rng,12,hot);
                continue;
            }
            const float height=(plot.half.y*2-floor.y)*(site.stage()==2?.24f:.61f);
            auto outlet=floor+up*height;
            fx.exhaust(outlet,battle.time,float(i)*.83f,1.3f,true);
            if(site.stage()==2) {
                outlet+=Vec3{4,0,-2};
                const float heat=.61f+std::sin(battle.time*11+i)*.15f;
                fx.exhaust(outlet,battle.time,float(i)*.42f,1.72f,true);
                fx.glow(camera.screen(outlet),fx.ppm*5,flame,.7f*heat);
                fx.puff(camera.screen(outlet+up*1.8f),fx.ppm*3.6f,heat,battle.time*1.7f,false,.8f);
            }
        }
        for(const auto& b:battle.buildings) {
            if((battle.allied(0,b.team)||battle.canSee(0,b.pos)) && frustum.intersects(b.pos,36.f) && camera.clipW(b.pos)>=Camera::minW)
                Particles{hud,camera,camera.ppm(b.pos),ice,battle.weather.wind}.industry(b,battle);
        }
        for(const auto& u:battle.units) {
            const float wear=damageWear(u);
            const bool busy=u.servicing || u.extraction>0;
            if((!busy && wear==0) || !battle.canSeeUnit(0,u) ||
               !frustum.intersects(u.pos,22.f) || camera.clipW(u.pos)<Camera::minW) continue;
            const Particles fx{hud,camera,camera.ppm(u.pos),ice,battle.weather.wind};
            if(wear>0) fx.damage(u,battle.time,wear);
            if(busy) fx.work(u,battle);
        }
    }
    for (const Effect& e : battle.effects) {
        if(!battle.allied(0,e.team) && (!battle.canSee(0,e.from) || !battle.canSee(0,e.to))) continue;
        if (e.duration<=0 || e.age>=e.duration) continue;
        if(camera.clipW(e.to)<Camera::minW && camera.clipW(e.from)<Camera::minW) continue;
        if((e.kind==Fx::Wreck || e.kind==Fx::Explosion) && !frustum.intersects(e.to,4.f*blastSize(e))) continue;
        const Particles fx{hud,camera,camera.ppm((e.to+e.from)*.5f),faction(battle.color(e.team))};
        // The post-match clock advances particles with simulation ticks frozen.
        // Seed their paths from immutable endpoints, including for the final wreck.
        const auto seed=hash32(int(e.to.x*64),int(e.to.z*64),uint32_t(e.kind)+31u*uint32_t(e.team));
        Rng rng(hash32(int(e.from.x*80),int(e.from.z*80),seed));
        const float t=saturate(e.age/e.duration);
        switch (e.kind) {
        case Fx::Flame: fx.flamethrower(e,t,rng); break;
        case Fx::Cannon: fx.cannon(e,t,rng); break;
        case Fx::Laser: case Fx::Bullet: fx.shot(e,t,rng); break;
        case Fx::Shell: case Fx::Rocket: fx.missile(e,t,rng); break;
        case Fx::Explosion: case Fx::Wreck: fx.explosion(e,t,rng); break;
        case Fx::Spawn: case Fx::Refit: fx.spawn(e,t,rng); break;
        }
    }
}
} // namespace tc
