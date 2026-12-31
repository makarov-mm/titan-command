#version 450
#include "dialect.glsl"
#include "common.glsl"
#include "particle.glsl"
#ifdef TC_METAL
// Metal reads the same instance layout through a storage buffer.
struct Particle {
    vec4 origin, tip, extra;
    uint ink;
    float gain, kind;
    uint shape;
};
layout(set=0,binding=2,std430) readonly buffer Particles { Particle particles[]; };
#else
layout(location=0) in vec4 origin;
layout(location=1) in vec4 tip;
layout(location=2) in vec4 extra;
layout(location=3) in vec4 ink;
layout(location=4) in vec2 info;
layout(location=5) in uint shape;
#endif
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
layout(location=2) out vec2 look;
void main() {
#ifdef TC_METAL
    Particle fx=particles[gl_InstanceIndex];
    particleVertex(gl_VertexIndex,fx.origin,fx.tip,fx.extra,unpackUnorm4x8(fx.ink),
                   vec2(fx.gain,fx.kind),fx.shape,gl_Position,uv,color,look);
#else
    particleVertex(gl_VertexIndex,origin,tip,extra,ink,info,shape,gl_Position,uv,color,look);
#endif
}
