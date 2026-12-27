#version 450
layout(location=0) in vec4 radiance;
layout(location=0) out vec4 color;
void main() {
    if(radiance.w<=.04) discard;
    color=vec4(radiance.rgb,1.);
}
