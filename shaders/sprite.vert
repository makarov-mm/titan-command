#version 450
#ifdef TC_METAL
#include "common.glsl"
// Match tc::Particle, including packed square-root RGB and linear alpha.
struct Particle {
    vec4 origin, tip, extra;
    uint ink;
    float gain, kind;
    uint shape;
};
layout(set=0,binding=2,std430) readonly buffer Particles { Particle particles[]; };
#else
layout(location=0) in vec3 p;
layout(location=1) in vec2 tex;
layout(location=2) in vec4 tint;
layout(location=3) in vec2 info;
#endif
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
layout(location=2) out vec2 look;
#ifdef TC_METAL
vec3 projectPoint(vec3 position) {
    vec4 p=scene.view*vec4(position,1.);
    return p.xyz/max(p.w,.25);
}
vec3 arc(vec3 velocity,float t) {
    return velocity*t-vec3(0.,1.02*t*t,0.);
}
void main() {
    Particle fx=particles[gl_InstanceIndex];
    vec3 eye=scene.eye.xyz;
    vec3 right=normalize(cross(vec3(0.,1.,0.),eye));
    vec3 down=-cross(eye,right);
    // Strip order 1,2,0,3 keeps the CPU path's 0-2 diagonal.
    vec2 corner=vec2(gl_VertexIndex<2?1.:-1.,(gl_VertexIndex&1)==0?-1.:1.);
    vec3 p=fx.origin.xyz;
    float radius=fx.origin.w;
    vec3 pos,depthPoint;
    uv=corner;
    if(fx.shape==1u || fx.shape==3u) {
        vec3 head=fx.tip.xyz;
        float taper=fx.tip.w;
        vec4 coords=fx.extra;
        if(fx.shape==3u) {
            head=p+radius*arc(fx.tip.xyz,fx.tip.w);
            p+=radius*arc(fx.tip.xyz,max(0.,fx.tip.w-.13));
            radius=.15;
            taper=.15;
            coords=vec4(0.,1.,1.,1.);
        }
        bool tail=corner.x<0.;
        vec3 axis=cross(head-p,eye);
        vec3 side=dot(axis,axis)>1.e-12?normalize(axis):right;
        float width=.5*max(radius,1.3*scene.viewport.z);
        pos=(tail?p:head)+side*(corner.y*width*(tail?taper:1.));
        depthPoint=pos+eye*(.3+width);
        uv=vec2(tail?coords.x:coords.z,corner.y*(tail?coords.y:coords.w));
    } else if(fx.shape==2u) {
        pos=p+radius*vec3(corner.x,0.,corner.y);
        depthPoint=pos+eye*1.2;
    } else {
        float spin=fx.tip.x;
        if(fx.shape==4u) {
            float u=fx.extra.y,wave=fx.extra.z;
            p+=fx.extra.x*(vec3(0.,u*fx.tip.w*(1.-.25*u),0.)+fx.tip.xyz*(5.6*u*u)
                          +vec3(cos(wave),0.,sin(wave))*(.10+u*1.05));
            spin=0.;
        }
        vec2 q=corner*cos(spin)+vec2(-corner.y,corner.x)*sin(spin);
        pos=p+radius*(q.x*right+q.y*down);
        depthPoint=p+eye*(fx.kind>=5.?0.:radius*.8);
    }
    gl_Position=vec4(projectPoint(pos).xy,projectPoint(depthPoint).z,1.);
    color=unpackUnorm4x8(fx.ink);
    look=vec2(fx.gain,fx.kind);
}
#else
void main() {
    gl_Position=vec4(p,1.);
    uv=tex;
    color=tint;
    look=info;
}
#endif
