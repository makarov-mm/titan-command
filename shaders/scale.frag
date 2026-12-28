#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(set=0,binding=0) uniform sampler2D source;
void main() {
    // Tighten the bilinear footprint near texel centers. Positive weights
    // preserve thin lines without ringing or extra full-resolution taps.
    vec2 size=vec2(textureSize(source,0));
    vec2 f=fract(uv*size-.5);
    vec2 shift=f*(1.-f)*(2.*f-1.);
    color=texture(source,uv+.65*shift/size);
}
