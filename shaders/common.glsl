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
layout(push_constant) uniform Model { mat4 model; vec4 params; } obj;
#endif
