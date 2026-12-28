#version 450
#include "dialect.glsl"
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(push_constant) uniform Pass { vec4 step_,tune; } pass_;
layout(set=0,binding=0) uniform sampler2D source;
#define SAMPLE(t,uv) textureLod(t,uv,0.)
#define FETCH(t,uv) texelFetch(t,ivec2((uv)*vec2(textureSize(t,0))),0)
#define shade source
#define glow source
#include "encoding.glsl"
#include "grade.glsl"
#include "post.glsl"
void main() {
    // tune.x selects the pass: extract, halve or widen.
    vec3 c=pass_.tune.x<.5?bright(uv,pass_.step_):pass_.tune.x<1.5?halve(uv,pass_.step_):widen(uv,pass_.step_);
    color=vec4(c*pass_.tune.y,1.);
}
