#version 450
#define OBJECT
#include "common.glsl"
layout(location=0) in vec3 p;
void main() { gl_Position=scene.light*obj.model*vec4(p,1); }
