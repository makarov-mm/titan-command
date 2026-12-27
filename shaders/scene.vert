#version 450
#define OBJECT
#include "common.glsl"
layout(location=0) in vec3 p;
layout(location=1) in vec4 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 color;
layout(location=0) out vec3 world;
layout(location=1) out vec4 n;
layout(location=2) out vec4 tint;
layout(location=3) flat out vec4 params;
void main(){
    vec4 w = obj.model * vec4(p,1);
    world = w.xyz;
    n = vec4(mat3(obj.model) * normal.xyz, normal.w);
    tint = vec4(color.rgb*color.rgb, color.a*255.);
    params = obj.params;
    gl_Position = scene.view*w;
}
