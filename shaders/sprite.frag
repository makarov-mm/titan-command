#version 450
#include "dialect.glsl"
#include "common.glsl"
layout(location=0) in vec2 uv;
layout(location=1) in vec4 color;
layout(location=2) in vec2 look;
layout(location=0) out vec4 result;
#include "noise.glsl"
#include "encoding.glsl"
#include "daylight.glsl"
#include "sprite.glsl"
void main() {
    footing=scene.viewport.z;
    setDaylight(int(scene.sun.w+.5));
    vec4 c=spriteColor(uv,color,look.x,look.y);
    // Encode the light before blending, like the surfaces behind it.
    float cover=max(c.a,.0001);
    result=c.a>.001?vec4(encodeRadiance(c.rgb/cover)*cover,c.a):vec4(encodeRadiance(c.rgb),0.);
}
