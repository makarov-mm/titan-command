#version 450
#define OBJECT
#define TC_SHADOW
#include "common.glsl"
layout(location=0) in vec3 p;
layout(location=1) in vec4 normal;
void main() { gl_Position=scene.light*windPose(instanceModel*vec4(p,1),normal.w); }
