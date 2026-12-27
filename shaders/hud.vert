#version 450
#include "common.glsl"
layout(location=0) in vec2 p;
layout(location=1) in vec2 tex;
layout(location=2) in vec4 color;
layout(location=0) out vec2 uv;
layout(location=1) out vec4 tint;
void main() {
    gl_Position=vec4(2.*p/scene.viewport.xy-1.,0,1);
    uv=tex;
    tint=color;
}
