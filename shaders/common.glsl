// Per-frame constants. Keep the layout in sync with Uniforms in renderer.hpp.
struct Paint { vec4 hull, stripe, lamp; };
struct Lamp { vec4 place, color; };
struct View {
    mat4 view,light;
    vec4 eye,sun,viewport,grid,lens;
    vec4 relays[5];
    Paint paint[8];
    vec4 reconnaissance;
    vec4 weather,front;
    vec4 limits;
    Lamp lamps[16];
};
#ifdef HLSL
cbuffer ViewData : register(b0) { View scene; };
#else
layout(set=0,binding=0,std140) uniform ViewData { View scene; };
#endif
vec3 unitOrUp(vec3 v) {
    float squared=dot(v,v);
    return squared>1.e-16?v/sqrt(max(squared,1.e-16)):vec3(0.,1.,0.);
}
// Foliage uses the unused [-1,-.5) part of the signed AO channel as a
// flex weight (see Yard::wind). Move all faces meeting at a point together,
// including the reflected image and depth pass. Time stops with the game.
vec4 windPose(vec4 p,float ao) {
    if(ao>=-.5) return p;
    float flex=-2.*ao-1.;
    vec2 wind=scene.reconnaissance.zw;
    float t=scene.eye.w;
    // Broad gusts run through adjacent crowns together. Smaller branches
    // spring back faster, with a second ripple across the outer leaves.
    float phase=dot(p.xz,vec2(.094,-.046))-t*1.63;
    float gust=.5+.5*sin(dot(p.xz,vec2(.037,.022))-t*.83);
    float sway=.31+(.32+.57*gust)*sin(phase)+.17*sin(phase*1.59-.46*t);
    float flutter=sin(dot(p.xyz,vec3(.69,.85,.39))+t*4.3);
    float bend=flex*(.085+.035*gust);
    p.xz+=bend*(wind*sway+vec2(-wind.y,wind.x)*(.18*sin(phase*.75)+.10*flex*flutter));
    p.y-=bend*length(wind)*(.11*sway*sway+.06*flutter);
    return p;
}
float ambientWeight(float ao) { return ao<-.5?1.:ao; }
// Transform a normal by the columns of the model matrix. Cofactors avoid an
// inverse on thin geometry. The sign handles mirrored parts.
vec3 surfaceNormal(vec3 x,vec3 y,vec3 z,vec3 normal) {
    vec3 yz=cross(y,z);
    vec3 v=yz*normal.x+cross(z,x)*normal.y+cross(x,y)*normal.z;
    if(dot(x,yz)<0.) v=-v;
    return dot(v,v)>1.e-16?normalize(v):normal;
}
vec4 livery(vec4 color,vec4 params) {
    vec4 tint=vec4(color.rgb*color.rgb,color.a*255.);
    // PaintRole in outpost.hpp is only meaningful on player models, including
    // their previews and fragments. Return the original material otherwise.
    int role=int(tint.a+.5);
    if(role>=32 && role<=36 && (params.x==1. || params.x==3. || params.x==4.)) {
        Paint paint=scene.paint[clamp(int(params.z),0,7)];
        if(role==32) tint=vec4(paint.hull.rgb,40.);
        if(role==33) tint=vec4(paint.stripe.rgb,41.);
        if(role==34) tint=vec4(paint.lamp.rgb,params.x==1.?17.0f:15.0f);
        if(role==35) tint=vec4(paint.hull.rgb,42.);
        if(role==36) tint=vec4(paint.lamp.rgb,21.);
    }
    return tint;
}
#ifdef OBJECT
#ifdef TC_METAL
struct Model { mat4 model; vec4 params; };
layout(set=0,binding=1,std430) readonly buffer Models { Model models[]; };
#define instanceModel models[gl_InstanceIndex].model
#define instanceParams models[gl_InstanceIndex].params
#else
// Hardware advances this second vertex stream once per model instance.
layout(location=4) in mat4 instanceModel;
#ifndef TC_SHADOW
layout(location=8) in vec4 instanceParams;
#endif
#endif
#endif
