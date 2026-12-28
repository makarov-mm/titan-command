#version 450
layout(location=0) in vec3 p;
layout(location=1) in vec2 tex;
layout(location=2) in vec4 tint;
layout(location=3) in vec2 info;
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
layout(location=2) out vec2 look;
void main() {
    gl_Position=vec4(p,1.);
    uv=tex;
    color=tint;
    look=info;
}
