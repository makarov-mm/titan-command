#pragma once
#include "renderer.hpp"

namespace tc {
// Builds the world-space effects of one frame. Sizes are in metres, tints
// are linear. Quads face the camera and are tested against the scene, so a
// tank can drive behind its own smoke and a roof hides the fire below it.
class Sprites {
    std::vector<SpriteVertex>* out;
    std::vector<Particle>* particles;
    Mat4 clip;
    static uint32_t pack(Vec3 tint,float opacity) {
        const auto channel=[](float v){return uint32_t(std::sqrt(saturate(v))*255.f+.5f);};
        return channel(tint.x) | (channel(tint.y)<<8) | (channel(tint.z)<<16) |
               (uint32_t(saturate(opacity)*255.f+.5f)<<24);
    }
    static float code(Sprite kind,float seed) {
        return float(int(kind))+.998f*(seed-std::floor(seed));
    }
    Vec3 project(Vec3 p) const {
        const Vec4 v=clip*Vec4{p.x,p.y,p.z,1};
        return Vec3{v.x,v.y,v.z}/std::max(v.w,Camera::minW);
    }
    void quad(Vec3 a,Vec3 b,Vec3 c,Vec3 d,const Vec2 (&uv)[4],uint32_t near_,uint32_t far_,float gain,float kind) const {
        const SpriteVertex v[]{{a,uv[0],near_,gain,kind},{b,uv[1],near_,gain,kind},
                               {c,uv[2],far_,gain,kind},{d,uv[3],far_,gain,kind}};
        out->insert(out->end(),{v[0],v[1],v[2],v[0],v[2],v[3]});
    }
public:
    // A long battle must not grow the vertex stream without limit.
    static constexpr size_t budget=72000;
    const Camera& camera;
    const Vec3 right, down, eye;
    const float pixel; // metres at the focus plane

    Sprites(Frame& frame,const Camera& cam) : out(&frame.sprites),
        particles(frame.gpuParticles?&frame.particles:nullptr), clip(cam.matrix()), camera(cam),
        right(cam.right()), down(cam.down()), eye(cam.eyeDir()), pixel(1/cam.ppm()) {}

    bool visible(Vec3 p,float radius) const {
        if((particles?particles->size()*6:out->size())+6>budget || camera.clipW(p)<Camera::minW) return false;
        const Vec2 at=camera.screen(p);
        const float r=radius*camera.ppm(p);
        return at.x>-r && at.y>-r && at.x<camera.width-camera.sidebar+r && at.y<camera.height+r;
    }
    // The quad takes its depth from a point in front of its center. A puff
    // resting on the ground is then not cut along a straight line.
    void billboard(Sprite kind,Vec3 p,float radius,Vec3 tint,float opacity,float gain,float seed=0,float spin=0) const {
        if(opacity<.006f || radius<.02f || !visible(p,radius)) return;
        if(particles) {
            particles->push_back({{p,radius},{spin,0,0,0},{},pack(tint,opacity),gain,code(kind,seed),ParticleShape::Billboard});
            return;
        }
        const float c=std::cos(spin)*radius, s=std::sin(spin)*radius;
        const Vec3 x=right*c+down*s, y=down*c-right*s;
        const float depth=project(p+eye*(radius*(kind==Sprite::Chip?0.f:.8f))).z;
        const auto corner=[&](float i,float j) {
            Vec3 v=project(p+x*i+y*j);
            v.z=depth;
            return v;
        };
        constexpr Vec2 uv[4]{{-1,-1},{1,-1},{1,1},{-1,1}};
        const auto ink=pack(tint,opacity);
        quad(corner(-1,-1),corner(1,-1),corner(1,1),corner(-1,1),uv,ink,ink,gain,code(kind,seed));
    }
    void glow(Vec3 p,float radius,Vec3 tint,float gain) const {
        if(gain>.01f) billboard(Sprite::Glow,p,radius,tint,1,gain);
    }
    void gas(Vec3 p,float radius,Vec3 tint,float opacity,float heat,float seed) const {
        billboard(Sprite::Gas,p,radius,tint,opacity,heat,seed);
    }
    // Inside the viewport the GPU alone evaluates the trajectory. At the
    // edges check the current puff or streak, so a distant emitter cannot
    // spend the last particle slot on a future, not yet visible position.
    void spark(Vec3 p,Vec3 v,float scale,float life,Vec3 tint,float gain) const {
        if(gain<.01f) return;
        const auto at=[&](float u) {return p+(v*u-Vec3{0,1.02f*u*u,0})*scale;};
        if(particles && visible(p,-(scale*3.f+.15f))) {
            particles->push_back({{p,scale},{v,life},{},pack(tint,1),gain,code(Sprite::Streak,0),ParticleShape::Spark});
        } else {
            ribbon(at(std::max(0.f,life-.13f)),at(life),.15f,tint,gain,.15f);
        }
    }
    void exhaust(Vec3 p,Vec3 wind,float scale,float rise,float u,float wave,Vec3 tint,float opacity,float heat,float seed) const {
        const float radius=(.80f+3.f*u)*scale;
        if(opacity<.006f || radius<.02f) return;
        if(particles && visible(p,-(rise+length(wind)*5.6f+5)*scale)) {
            particles->push_back({{p,radius},{wind,rise},{scale,u,wave,0},pack(tint,opacity),heat,
                                  code(Sprite::Gas,seed),ParticleShape::Exhaust});
            return;
        }
        const auto point=p+(Vec3{0,1,0}*(u*rise*(1-.25f*u))+wind*(5.6f*u*u)
                             +Vec3{std::cos(wave),0,std::sin(wave)}*(.10f+u*1.05f))*scale;
        gas(point,radius,tint,opacity,heat,seed);
    }
    // A streak fades from the trailing edge to a bright, wider leading edge.
    void ribbon(Vec3 tail,Vec3 head,float width,Vec3 tint,float gain,float taper=.4f,Sprite kind=Sprite::Streak,
                Vec2 from={0,1},Vec2 to={1,1},float opacity=1,float seed=0) const {
        if(gain*opacity<.01f || !visible((tail+head)*.5f,length(head-tail)*.5f+width)) return;
        if(particles) {
            particles->push_back({{tail,width},{head,taper},{from.x,from.y,to.x,to.y},pack(tint,opacity),
                                  gain,code(kind,seed),ParticleShape::Ribbon});
            return;
        }
        const Vec3 side=normalize(cross(head-tail,eye),right);
        const float w=.5f*std::max(width,1.3f*pixel);
        const Vec2 uv[4]{{from.x,-from.y},{from.x,from.y},{to.x,to.y},{to.x,-to.y}};
        const auto ink=pack(tint,opacity);
        const Vec3 lift=eye*(.3f+w);
        const auto at=[&](Vec3 p) {
            Vec3 v=project(p);
            v.z=project(p+lift).z;
            return v;
        };
        quad(at(tail-side*(w*taper)),at(tail+side*(w*taper)),at(head+side*w),at(head-side*w),uv,ink,ink,gain,code(kind,seed));
    }
    void ring(Vec3 p,float radius,Vec3 tint,float opacity,float gain,float seed) const {
        if(opacity<.006f || !visible(p,radius)) return;
        if(particles) {
            particles->push_back({{p,radius},{},{},pack(tint,opacity),gain,code(Sprite::Ring,seed),ParticleShape::Ring});
            return;
        }
        const auto at=[&](float i,float j) {
            Vec3 v=project(p+Vec3{i*radius,0,j*radius});
            v.z=project(p+Vec3{i*radius,0,j*radius}+eye*1.2f).z;
            return v;
        };
        constexpr Vec2 uv[4]{{-1,-1},{1,-1},{1,1},{-1,1}};
        const auto ink=pack(tint,opacity);
        quad(at(-1,-1),at(1,-1),at(1,1),at(-1,1),uv,ink,ink,gain,code(Sprite::Ring,seed));
    }
};
} // namespace tc
