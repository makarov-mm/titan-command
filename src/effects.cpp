#include "hud.hpp"
#include "battle.hpp"
#include "core/random.hpp"

namespace tc {
namespace {
constexpr Vec3 up{0,1,0};
constexpr float tau = 2*kPi<float>;
constexpr Ink flame = rgb(0xff6722), hot = rgb(0xffefb7), soot = rgb(0x302d32);
constexpr Vec2 solid{.5f/Atlas::width, .5f/Atlas::height};

Vec3 radial(float a) { return {std::cos(a), 0, std::sin(a)}; }

// Each effect uses the simulation clock and a seed fixed at emission. A pause,
// a camera turn or a slow frame cannot change the path of a spark.
struct Particles {
    Hud& hud;
    const Camera& camera;
    float ppm;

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

    void explosion(const Effect& e, float t, Rng& rng) const {
        const bool wreck=e.kind==Fx::Wreck;
        const float size=wreck ? 5.3f : 4.1f;
        const float heat=1-smoothstep(.03f,.59f,t);
        const Vec2 p=camera.screen(e.to);
        // The dust front follows the ground plane, unlike the rising flame.
        if (!wreck && t<.62f) {
            const float radius=size*(.35f+2.35f*std::sqrt(t));
            Vec2 prev=camera.screen(e.to+radial(0)*radius);
            for (int j=1; j<=36; ++j) {
                const Vec2 next=camera.screen(e.to+radial(j*tau/36)*radius);
                hud.line(prev,next,std::max(1.f,.21f*ppm),alpha(hot,.52f*(1-t/.62f)));
                prev=next;
            }
        }
        const float fade=smoothstep(.03f,.27f,t)*(1-smoothstep(.38f,1.f,t));
        for (int i=0; i<10; ++i) {
            const Vec3 drift=radial(i*2.4f)*rng.range(.47f,1.03f) + up*rng.range(.54f,1.53f);
            const Vec2 center=camera.screen(e.to+drift*(size*t));
            const float r=size*ppm*rng.range(.43f,.78f)*(.66f+t);
            glow(center,r,soot,.62f*fade);
            glow(center-Vec2{.1f*r,.32f*r},.76f*r,rgb(0xb7aca1),.31f*fade);
        }
        glow(p,ppm*size*1.28f,flame,.97f*heat);
        for (int i=0; i<7; ++i) {
            Vec3 offset=radial(i*tau/7)*rng.range(.43f,1.f)+up*rng.range(.04f,1.35f);
            Vec2 center=camera.screen(e.to+offset*(size*t*1.58f));
            float r=ppm*size*rng.range(.31f,.68f)*(.57f+heat*.43f);
            glow(center,r,flame,heat);
            glow(center,r*.65f,hot,heat*heat);
        }
        flash(p,{0,-1},1-smoothstep(.06f,.31f,t),size*.52f,hot);
        sparks(e.to,t,size*1.84f,rng,wreck?24:17,flame);
    }

    void missile(const Effect& e, float t, Rng& rng) const {
        const bool shell=e.kind==Fx::Shell;
        const float flight=shell ? 1.f : .66f;
        const float u=std::min(t/flight,1.f);
        const auto at=[&](float progress) {
            Vec3 p=lerp(e.from,e.to,progress);
            if (shell) p.y+=100*progress*(1-progress);
            return camera.screen(p);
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
        const Ink tracer=shell ? faction(e.team) : flame;
        streak(at(std::max(0.f,u-.072f)),head,w,alpha(tracer,0),alpha(hot,fade));
        flash(head,-dir,fade,shell?1.13f:.69f,tracer);
        if (t>flight) {
            const float hit=(t-flight)/(1-flight);
            glow(head,ppm*(.7f+hit),soot,.39f*(1-hit));
            flash(head,-dir,1-hit,1.21f,flame);
            sparks(e.to,hit,2.4f,rng,4,flame);
        }
    }

    void shot(const Effect& e, float t, Rng& rng) const {
        const bool laser=e.kind==Fx::Laser;
        const Vec2 a=camera.screen(e.from), b=camera.screen(e.to), dir=normalize(b-a);
        const float w=std::clamp(ppm*.10f,.98f,3.8f);
        const Ink color=laser?faction(e.team):flame;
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
            streak(tail,head,w*2.6f,alpha(flame,0),alpha(gold,.46f*fade));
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
                   alpha(faction(e.team),0),alpha(faction(e.team),light));
            glow(p,ppm*.43f,white,light*.87f);
        }
    }
};
} // namespace

void drawEffects(Hud& hud, const Camera& camera, const Battle& battle) {
    const Particles fx{hud,camera,camera.ppm()};
    for (const Effect& e : battle.effects) {
        if (e.duration<=0 || e.age>=e.duration) continue;
        const int birth=battle.ticks-int(std::lround(e.age*tickRate));
        Rng rng(hash32(int(e.from.x*80),int(e.from.z*80),uint32_t(birth)));
        const float t=saturate(e.age/e.duration);
        switch (e.kind) {
        case Fx::Laser: case Fx::Bullet: fx.shot(e,t,rng); break;
        case Fx::Shell: case Fx::Rocket: fx.missile(e,t,rng); break;
        case Fx::Explosion: case Fx::Wreck: fx.explosion(e,t,rng); break;
        case Fx::Spawn: fx.spawn(e,t,rng); break;
        }
    }
}
} // namespace tc
