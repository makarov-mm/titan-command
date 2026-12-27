layout(set=0,binding=0,std140) uniform ViewData {
    mat4 view,light;
    vec4 eye,sun,viewport;
    vec4 relays[3];
} scene;
#ifdef OBJECT
layout(push_constant) uniform Model { mat4 model; vec4 params; } obj;
#endif
