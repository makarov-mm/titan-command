#version 450
#include "dialect.glsl"
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(push_constant) uniform Pass { vec4 step_,tune; } pass_;
layout(set=0,binding=0) uniform sampler2D source;
#define SAMPLE(t,uv) textureLod(t,uv,0.)
#define FETCH(t,uv) texelFetch(t,ivec2((uv)*vec2(textureSize(t,0))),0)
layout(set=0,binding=1) uniform sampler2D glow;
layout(set=0,binding=2) uniform sampler2D shade;
#include "encoding.glsl"
#include "grade.glsl"
#include "post.glsl"
void main() {
    color=vec4(finish(uv,pass_.step_,pass_.tune),1.);
}
