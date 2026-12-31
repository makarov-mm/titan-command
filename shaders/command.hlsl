// Direct3D entry points of the world and HUD passes. Matrices and vertices
// are the same column-major, reversed-Z data submitted to Vulkan. Only flip
// clip Y, as D3D maps the top of the viewport to +1 rather than -1.
//   TC_LITE  one pass straight to display colors, with cheaper materials
//   TC_DXR   inline ray queries, Shader Model 6.5
#include "dialect.hlsli"
#include "common.glsl"
#include "fog.glsl"
#include "noise.glsl"
#include "encoding.glsl"
#include "grade.glsl"
#include "daylight.glsl"
// ModelInstance arrives as four matrix columns plus the paint and damage
// parameters. Shadow and camera draws reuse the same instance stream.
struct ModelInput {
    float3 p:POSITION;
    float4 n:NORMAL;
    float4 x:MODEL0;
    float4 y:MODEL1;
    float4 z:MODEL2;
    float4 origin:MODEL3;
    float4 properties:PROPERTIES;
};
float4 worldPoint(ModelInput i) {
    return windPose(i.x*i.p.x+i.y*i.p.y+i.z*i.p.z+i.origin,i.n.w);
}
Texture2D<float> depthMap : register(t0);
Texture2D<float4> atlas : register(t1);
Texture2D<float4> finishMap : register(t3);
SamplerState bilinear : register(s0);
SamplerComparisonState compareZ : register(s1);
SamplerState wrapFinish : register(s2);

struct SurfaceVertex {
    float4 position:SV_Position;
    float3 world:TEXCOORD0;
    float4 n:TEXCOORD1;
    float4 tint:TEXCOORD2;
    nointerpolation float4 params:TEXCOORD3;
    float3 local:TEXCOORD4;
    float3 face:TEXCOORD5;
    float3 clipXYW:TEXCOORD6;
};
float4 shadowVS(ModelInput i):SV_Position {
    float4 q=mul(scene.light,worldPoint(i));
    q.y=-q.y;
    return q;
}
SurfaceVertex sceneVS(ModelInput i,float4 color:COLOR) {
    SurfaceVertex v;
    float4 w=worldPoint(i);
    v.world=w.xyz;
    v.position=mul(scene.view,w);
    v.clipXYW=v.position.xyw;
    v.position.y*=-1;
    v.n=float4(surfaceNormal(i.x.xyz,i.y.xyz,i.z.xyz,i.n.xyz),ambientWeight(i.n.w));
    v.tint=livery(color,i.properties);
    v.params=i.properties;
    v.local=i.p;
    v.face=i.n.xyz;
    return v;
}

// The backend stores the size of a shadow texel in limits.y. It is zero when
// the device cannot filter depth comparisons.
#define TC_COMPARE
#define SHADOW_NONE (scene.limits.y<=0.)
#define SHADOW_TEST(uv,z) depthMap.SampleCmpLevelZero(compareZ,uv,z)
#define SHADOW_SIZE V2(1./scene.limits.y)
#include "light.glsl"
#include "ground.glsl"
#include "marks.glsl"
#include "water.glsl"
#include "finish.glsl"
#define FINISH_SAMPLE(uv,dx,dy) finishMap.SampleGrad(wrapFinish,uv,dx,dy)
#include "surface.glsl"
#ifdef TC_DXR
#define TC_RAYS
#include "dxr.hlsli"
#else
vec3 planarMirror(vec2 tilt,vec3 sky) { return sky; }
#endif
#include "shade.glsl"

float4 scenePS(SurfaceVertex input):SV_Target {
    // Take derivatives while every lane of the pixel quad is still active.
    spot=input.world; spotX=ddx(spot); spotY=ddy(spot);
    local=input.local; localX=ddx(local); localY=ddy(local);
    // Negative flash represents fading debris. Stable coverage dither
    // avoids sorting several hundred overlapping articulated fragments.
    if(input.params.y<0.) {
        float sampleMask=frac(52.9829189*frac(dot(floor(input.position.xy),float2(.06711056,.00583715))));
        clip(sampleMask+input.params.y);
    }
    facing=abs(unitOrUp(input.face));
    // Interpolate clip W alongside XY. It is one at the camera focus plane.
    float clipW=max(input.clipXYW.z,1.e-4);
    footing=scene.viewport.z*clipW;
    int kind=int(input.params.x+.5);
    float fog=kind==6?0.0f:fogAt(V2(.5)+spot.xz/(2.*scene.grid.x));
#ifdef TC_LITE
    float2 screen=input.clipXYW.xy*(.5/clipW);
    float vignette=1.-(kind==6?.9f:.62f)*dot(screen,screen);
    int arena=int(scene.sun.w+.5);
    [branch] if(fog>=.995) return float4(develop(obscure(V3(0.),spot.xz,1.)*vignette,arena),1.);
#else
    [branch] if(fog>=.995) return float4(encodeRadiance(obscure(V3(0.),spot.xz,1.)),0.);
#endif
    survey(input.tint,input.params,input.n);
    float3 c=radiate(input.tint,input.params,fog);
#ifdef TC_LITE
    return float4(develop(c*vignette,arena),1.);
#else
    return float4(encodeRadiance(c),kind==6?0.f:spot.y*(1.-smoothstep(.62,.99,fog)));
#endif
}

// World-space smoke, fire, sparks and shockwaves over the opaque scene.
#include "sprite.glsl"
#include "particle.glsl"
struct Puff {
    float4 position:SV_Position;
    float2 uv:TEXCOORD0;
    float4 tint:TEXCOORD1;
    float2 look:TEXCOORD2;
};
Puff spriteVS(uint vertex:SV_VertexID,float4 origin:ORIGIN,float4 tip:TIP,float4 extra:EXTRA,
              float4 ink:COLOR,float2 info:LOOK,uint shape:SHAPE) {
    Puff v;
    particleVertex(int(vertex),origin,tip,extra,ink,info,shape,v.position,v.uv,v.tint,v.look);
    v.position.y=-v.position.y;
    return v;
}
float4 spritePS(Puff v):SV_Target {
    int arena=int(scene.sun.w+.5);
    footing=scene.viewport.z;
    setDaylight(arena);
    float4 c=spriteColor(v.uv,v.tint,v.look.x,v.look.y);
    // Encode the light before blending, like the surfaces behind it.
    float cover=max(c.a,.0001);
#ifdef TC_LITE
    float3 light=develop(c.a>.001?c.rgb/cover:c.rgb,arena);
#else
    float3 light=encodeRadiance(c.a>.001?c.rgb/cover:c.rgb);
#endif
    return c.a>.001?float4(light*cover,c.a):float4(light,0.);
}

struct OverlayPoint {
    float4 position:SV_Position;
    float2 uv:TEXCOORD0;
    float4 tint:TEXCOORD1;
};
OverlayPoint hudVS(float2 p:POSITION,float2 uv:TEXCOORD,float4 color:COLOR) {
    OverlayPoint v;
    v.position=float4(2.*p.x/scene.viewport.x-1.,1.-2.*p.y/scene.viewport.y,0,1);
    v.uv=uv;
    v.tint=color;
    return v;
}
#define ICON(uv) atlas.SampleLevel(bilinear,uv,0)
#include "overlay.glsl"
float4 hudPS(OverlayPoint v):SV_Target { return overlay(v.uv,v.tint,ddx(v.uv),ddy(v.uv)); }
