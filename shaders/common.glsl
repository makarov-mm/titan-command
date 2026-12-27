struct Paint { vec4 hull, stripe, lamp; };
layout(set=0,binding=0,std140) uniform ViewData {
    mat4 view,light;
    vec4 eye,sun,viewport,grid,lens;
    vec4 relays[5];
    Paint paint[8];
    vec4 reconnaissance;
    vec4 weather,front;
} scene;
// Cofactors avoid an inverse on thin geometry. The sign handles mirrored parts.
vec3 surfaceNormal(mat3 m,vec3 normal) {
    vec3 yz=cross(m[1],m[2]);
    vec3 v=mat3(yz,cross(m[2],m[0]),cross(m[0],m[1]))*normal;
    if(dot(m[0],yz)<0.) v=-v;
    return dot(v,v)>1.e-16?normalize(v):normal;
}
vec4 livery(vec4 color,vec4 params) {
    vec4 tint = vec4(color.rgb*color.rgb, color.a*255.);
    // PaintRole in outpost.hpp is only meaningful on player models, including
    // their previews and fragments. Return the original material to scene.frag.
    int role = int(tint.a+.5);
    bool mech = params.x==1.;
    if(role>=32 && role<=36 && (mech || params.x==3. || params.x==4.)) {
        Paint paint = scene.paint[clamp(int(params.z),0,7)];
        if(role==32) tint = vec4(paint.hull.rgb,mech?0.:3.);
        if(role==33) tint = vec4(paint.stripe.rgb,mech?6.:3.);
        if(role==34) tint = vec4(paint.lamp.rgb,mech?17.:15.);
        if(role==35) tint = vec4(paint.hull.rgb*.32,0.);
        if(role==36) tint = vec4(paint.lamp.rgb,21.);
    }
    return tint;
}
#ifdef OBJECT
layout(push_constant) uniform Model { mat4 model; vec4 params; } obj;
#endif
