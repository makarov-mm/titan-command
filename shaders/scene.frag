#version 460
#if defined(TC_RAYS) && !defined(TC_METAL)
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference2 : require
#endif
#include "dialect.glsl"
#include "common.glsl"
layout(location=0) in vec3 world;
layout(location=1) in vec4 n;
layout(location=2) in vec4 tint;
layout(location=3) flat in vec4 params;
layout(location=4) in vec3 localPos;
layout(location=5) in vec3 localNormal;
layout(location=0) out vec4 color;
#ifdef TC_METAL
layout(set=0,binding=8) uniform sampler2D finishMap;
layout(set=0,binding=1) uniform sampler2DShadow shadow;
#define TC_COMPARE
#define SHADOW_TEST(uv,z) textureLod(shadow,vec3(uv,z),0.)
#else
layout(set=0,binding=7) uniform sampler2D finishMap;
layout(set=0,binding=1) uniform sampler2D shadow;
#define SHADOW_DEPTH(uv) textureLod(shadow,uv,0.).r
#endif
#define SHADOW_SIZE vec2(textureSize(shadow,0))
#if !defined(TC_RAYS) && !defined(TC_SURFACE)
layout(set=0,binding=4) uniform sampler2D mirrorImage;
#endif
#include "fog.glsl"
#include "noise.glsl"
#include "encoding.glsl"
#include "daylight.glsl"
#include "light.glsl"
#if defined(TC_RAYS) && defined(TC_METAL)
#include "metal_lighting.glsl"
#elif defined(TC_RAYS)
#include "rays.glsl"
#endif
#include "ground.glsl"
#include "marks.glsl"
#include "water.glsl"
#include "finish.glsl"
#define FINISH_SAMPLE(uv,dx,dy) textureGrad(finishMap,uv,dx,dy)
#include "surface.glsl"

#if defined(TC_RAYS)
// Ray queries replace the planar mirror on both Metal and Vulkan.
float raySun(vec3 p,vec3 N,float visible) {
#ifdef TC_METAL
    return mix(visible,textureLod(rayLight,lightUV(),0.).r,.70*coverage());
#else
    return mix(visible,visibilityRay(p+.036*N+.019*scene.sun.xyz,scene.sun.xyz,156.),.70);
#endif
}
float raySky(vec3 p,vec3 N,float reach) { return skyAccess(p+.047*N,N,reach); }
vec3 rayMirror(vec3 origin,vec3 direction,vec3 environment,int material,vec3 N) {
#ifdef TC_METAL
    return filteredReflection(environment,material,N);
#else
    return tracedReflection(origin,direction,environment);
#endif
}
#else
// Unjittered reflection coordinates come from the same world pass as the
// main view. Clear pixels contain transparent black, so interpolate the
// premultiplied silhouettes against a sky gradient after distortion.
vec3 planarMirror(vec2 tilt,vec3 sky) {
#ifdef TC_SURFACE
    return sky;
#else
    // Distort the reflected silhouettes in camera space, not in map axes.
    vec2 right=vec2(scene.view[0].x,scene.view[2].x), down=vec2(scene.view[0].y,scene.view[2].y);
    vec2 offset=vec2(dot(right,tilt),dot(down,tilt))/max(length(right),1.e-8);
    vec2 uv=gl_FragCoord.xy/scene.viewport.xy;
    vec2 edge=min(uv,1.-uv);
    vec4 reflected=textureLod(mirrorImage,uv+offset/(footing*scene.viewport.x),0.);
    float fade=smoothstep(.001,.024,min(edge.x,edge.y));
    return mix(sky,decodeRadiance(reflected.rgb*.98)+sky*(1.-reflected.a),fade);
#endif
}
#endif
#include "shade.glsl"
#ifdef TC_SURFACE
layout(location=1) out vec4 surfaceNormals;
vec2 encode(vec3 v) {
    v/=abs(v.x)+abs(v.y)+abs(v.z);
    return v.z>=0.?v.xy:(1.-abs(v.yx))*mix(vec2(-1),vec2(1),greaterThanEqual(v.xy,vec2(0)));
}
#endif
#if defined(TC_METAL) && (defined(TC_SURFACE) || defined(TC_RAYS))
// Specialize away discard for solid geometry so hidden surfaces can be culled.
layout(constant_id=0) const bool fading=false;
#endif

void main() {
    // Take derivatives while every lane of the pixel quad is still active.
    spot=world; spotX=dFdx(world); spotY=dFdy(world);
    local=localPos; localX=dFdx(localPos); localY=dFdy(localPos);
    // Negative flash represents fading debris. Stable coverage dither
    // avoids sorting several hundred overlapping articulated fragments.
#if defined(TC_METAL) && (defined(TC_SURFACE) || defined(TC_RAYS))
    if(fading && params.y<0.) {
#else
    if(params.y<0.) {
#endif
        float sampleMask=fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))));
        if(sampleMask< -params.y) discard;
    }
    facing=abs(unitOrUp(localNormal));
    // The camera normalizes clip W to one at the focus plane.
    footing=scene.viewport.z/gl_FragCoord.w;
    int m=int(tint.a+.5);
    int kind=int(params.x+.5);
    float fog=kind==6?0.:fogAt(.5+world.xz/(2.*scene.grid.x));
    if(fog>=.995) {
#ifdef TC_SURFACE
        color=vec4(0.);
        surfaceNormals=vec4(0.);
#else
        color=vec4(encodeRadiance(obscure(vec3(0.),world.xz,1.)),0.);
#endif
        return;
    }
#ifdef TC_SURFACE
    // The workshop floor only needs sunlight. Distant scenery casts no rays.
    if(kind==6 || kind==7) {
        color=vec4(world,kind==6?1.:0.);
        surfaceNormals=vec4(encode(unitOrUp(n.xyz)),0.,0.);
        return;
    }
#endif
    survey(tint,params,n);
#ifdef TC_SURFACE
    // Match solidRadiance before classifying a damaged or snow-covered part.
    if(!liquid) weather(skin,params,geometric,m);
    // Record the actual material normal for reflections, and the geometric
    // normal for contact shadows. Unexplored terrain needs no rays.
    int flags=1;
    if(!liquid) flags|=2;
    if(kind==1) flags|=4;
    if(m!=16 && !liquid && skin.rough<.48) flags|=PolishedMetal;
    if(liquid) flags|=WaveSurface;
    if(m==16 && skin.film>.02) flags|=WetFilm;
    color=vec4(world,float(flags));
    surfaceNormals=vec4(encode(geometric),encode(skin.normal));
#else
    color=vec4(encodeRadiance(radiate(tint,params,fog)),kind==6?0.:world.y*(1.-smoothstep(.62,.99,fog)));
#endif
}
