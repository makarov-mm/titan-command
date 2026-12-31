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
layout(location=4) out vec3 localPos;
layout(location=5) out vec3 localNormal;
void main(){
    vec4 w = windPose(instanceModel * vec4(p,1),normal.w);
    world = w.xyz;
    n = vec4(surfaceNormal(instanceModel[0].xyz,instanceModel[1].xyz,instanceModel[2].xyz,normal.xyz),ambientWeight(normal.w));
    params = instanceParams;
    tint = livery(color,params);
    localPos = p;
    localNormal = normal.xyz;
    gl_Position = scene.view*w;
}
