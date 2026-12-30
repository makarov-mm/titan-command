#version 450
#include "dialect.glsl"
#include "common.glsl"
#include "fog.glsl"
#include "encoding.glsl"
layout(location=0) in vec4 radiance;
layout(location=1) in vec2 groundXZ;
layout(location=0) out vec4 color;
void main() {
    if(radiance.w<=.04) discard;
    // Visibility belongs to the reflected object, not the water pixel.
    float fog=fogAt(.5+groundXZ/max(.001,2.*scene.grid.x));
    float visibility=1.-smoothstep(0.,.62,fog);
    if(visibility<=0.) discard;
    color=vec4(encodeRadiance(radiance.rgb)*visibility,visibility);
}
