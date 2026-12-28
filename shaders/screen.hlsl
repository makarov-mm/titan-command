// Direct3D entry points of the screen-space passes. A pass reads up to three
// images, its settings arrive in b1.
#include "dialect.hlsli"
cbuffer PassData : register(b1) { float4 step_,tune; };
Texture2D<float4> source : register(t0);
Texture2D<float4> glow : register(t1);
Texture2D<float4> shade : register(t3);
SamplerState bilinear : register(s0);
float4 texel(Texture2D<float4> image,float2 uv) {
    float2 size;
    image.GetDimensions(size.x,size.y);
    return image.Load(int3(uv*size,0));
}
#define SAMPLE(t,uv) t.SampleLevel(bilinear,uv,0)
#define FETCH(t,uv) texel(t,uv)
#include "encoding.glsl"
#include "grade.glsl"
#include "post.glsl"

struct Screen {float4 position:SV_Position; float2 uv:TEXCOORD;};
Screen postVS(uint i:SV_VertexID) {
    Screen v;
    v.uv=float2((i<<1)&2,i&2);
    v.position=float4(v.uv*float2(2,-2)+float2(-1,1),0,1);
    return v;
}
float4 ambientPS(Screen v):SV_Target { return float4(obscurance(v.position.xy,step_,tune),0,1); }
float4 bloomPS(Screen v):SV_Target {
    // tune.x selects the pass: extract, halve or widen.
    float3 c=0.;
    [branch] if(tune.x<.5) c=bright(v.uv,step_);
    else if(tune.x<1.5) c=halve(v.uv,step_);
    else c=widen(v.uv,step_);
    return float4(c*tune.y,1);
}
float4 finishPS(Screen v):SV_Target { return float4(finish(v.uv,step_,tune),1); }

// Antialiasing and upscaling of the reduced pipeline, on display colors.
//   tune.x  software rasterizer, a single tap
//   tune.y  the output is larger than the image
float3 sceneColor(float2 p) { return SAMPLE(source,p).rgb; }
float grey(float3 c) { return dot(c,float3(.299,.587,.114)); }

// Reconstruct the inner four Catmull-Rom weights with one bilinear
// fetch, then restore the four signed lobes. Discarding the tiny corner
// products requires normalization to preserve constant colors.
float3 reconstruct(float2 center,float2 f,float2 px,float3 linearColor) {
    float2 g=1.-f;
    float2 neg=-.5*f*g*g;
    float2 pos=-.5*g*f*f;
    float2 inner=1.-neg-pos;
    float2 p=center+f*(.5+f*(2.-1.5*f))/inner*px;
    float3 c=sceneColor(p);
    float3 x=neg.x*sceneColor(float2(center.x-px.x,p.y))+
             pos.x*sceneColor(float2(center.x+2.*px.x,p.y));
    float3 y=neg.y*sceneColor(float2(p.x,center.y-px.y))+
             pos.y*sceneColor(float2(p.x,center.y+2.*px.y));
    float3 cubic=(inner.x*inner.y*c+x*inner.y+y*inner.x)/(1.-(neg.x+pos.x)*(neg.y+pos.y));
    // Constrain the negative lobes at high-contrast building silhouettes.
    return linearColor+clamp(cubic-linearColor,-.058,.058);
}

float4 resamplePS(Screen v):SV_Target {
    float2 px=step_.xy,size=step_.zw;
    float2 uv=v.uv;
    float2 coord=uv*size-.5;
    float2 f=frac(coord);
    float2 center=(floor(coord)+.5)*px;
    [branch] if(tune.x>.5) {
        // WARP retains the original sample at each texel center and
        // steepens the interpolation between centers at a single tap.
        float2 t=lerp(f,f*f*(3.-2.*f),.42);
        return float4(sceneColor(center+t*px),1);
    }
    bool upscale=tune.y>.5;
    float3 c=sceneColor(uv);
    float3 fine=c;
    [branch] if(upscale) fine=reconstruct(center,f,px,c);
    float3 nw=sceneColor(uv-.5*px),ne=sceneColor(uv+.5*float2(px.x,-px.y));
    float3 se=sceneColor(uv+.5*px),sw=sceneColor(uv+.5*float2(-px.x,px.y));
    float a=grey(nw),b=grey(ne),d=grey(sw),e=grey(se),m=grey(c);
    float lo=min(m,min(min(a,b),min(d,e)));
    float hi=max(m,max(max(a,b),max(d,e)));
    float contrast=hi-lo;
    float3 detail=c-.25*(nw+ne+sw+se);
    fine+=clamp(detail*(upscale?.32:.21),-.025,.025)*(1.-smoothstep(.085,.29,contrast));
    [branch] if(contrast<max(.037,.095*hi)) return float4(fine,1);
    float2 axis=float2(d+e-a-b,a+d-b-e);
    float limit=max(.01,.025*(a+b+d+e));
    axis=clamp(axis/(limit+min(abs(axis.x),abs(axis.y))),-4.,4.)*px;
    float3 pair=.5*(sceneColor(uv-axis/6.)+sceneColor(uv+axis/6.));
    float3 wide=.5*pair+.25*(sceneColor(uv-axis*.5)+sceneColor(uv+axis*.5));
    float l=grey(wide);
    float3 edge=(l<lo || l>hi)?pair:wide;
    float amount=smoothstep(.04,.19,contrast)*(upscale?.61:.54);
    return float4(lerp(fine,edge,amount),1);
}
