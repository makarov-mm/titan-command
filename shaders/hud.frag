#version 450
#include "dialect.glsl"
#include "common.glsl"
#include "fog.glsl"
layout(location=0) in vec2 uv;
layout(location=1) in vec4 tint;
layout(set=0,binding=2) uniform sampler2D atlas;
layout(location=0) out vec4 color;
#define ICON(uv) textureLod(atlas,uv,0.)
#include "overlay.glsl"
void main() { color=overlay(uv,tint,dFdx(uv),dFdy(uv)); }
