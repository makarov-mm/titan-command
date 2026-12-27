struct HudVaryings {
    float4 position : SV_Position;
    float2 uv : TEXCOORD;
    float4 tint : COLOR;
};
HudVaryings hudVS(float2 p:POSITION, float2 uv:TEXCOORD, float4 tint:COLOR) {
    HudVaryings v;
    v.position=float4(2*p/viewport.xy-1,0,1);
    v.position.y*=-1;
    v.uv=uv;
    v.tint=tint;
    return v;
}

// Projected gas parcels reuse the overlay pipeline. Noise follows simulation
// time and the emitter, not screen coordinates or the presentation clock.
float turbulence(float2 p) {
    const float2x2 basis=float2x2(1.67,1.34,-1.34,1.67);
    float v=.56*gritNoise(p);
    p=mul(basis,p)+9.71;
    v+=.26*gritNoise(p);
    p=mul(basis,p)-6.39;
    v+=.13*gritNoise(p);
    return v+.05*gritNoise(mul(basis,p));
}

float3 radiation(float heat) {
    float3 c=lerp(float3(.157,.088,.07),float3(.93,.173,.016),smoothstep(.01,.38,heat));
    c=lerp(c,float3(1.,.61,.045),smoothstep(.27,.65,heat));
    return lerp(c,float3(1.,.993,.83),smoothstep(.61,.96,heat));
}

float4 hudPS(HudVaryings v) : SV_Target {
    float2 uv=v.uv;
    float4 tint=v.tint;
    float4 color;
    if(uv.x< -16.) {
        float fog=fogAt(float2(uv.x+20.,uv.y));
        color=float4(.023,.055,.082,fog);
        return color;
    }
    if(uv.x>-1.) {
        bool locked=uv.x>1.;
        color=atlas.SampleLevel(bilinear,float2(locked?uv.x-2.:uv.x,uv.y),0)*tint;
        if(locked) color.rgb=float3(.86,.95,1.)*dot(color.rgb,float3(.16,.42,.07));
        return color;
    }
    float t=eye.w;
    float seed=tint.g*46.;
    if(uv.x< -6.) {
        // A jet uses the nozzle-to-target axis as its texture basis. Heat
        // is concentrated in the core while eddies shed from the flanks.
        float segment=uv.x+8.;
        float progress=lerp(tint.r,tint.b,segment);
        // Divide by the local half-width after interpolation. Affine UVs
        // across the two triangles of a tapered stream leave a diagonal seam.
        float2 p=float2(progress,uv.y/(.18+progress));
        float2 coord=float2(p.x*7.7-t*11.,p.y*2.7)+seed;
        float swirl=turbulence(coord);
        float r=abs(p.y+.36*(swirl-.5));
        float jet=turbulence(coord*float2(1.78,2.38)+swirl*4.4);
        float density=.74-r+1.26*(jet-.5)+.57*(swirl-.5);
        float heat=density+.43-.49*p.x;
        float alpha=smoothstep(.04,.31,density)+.36*(1.-smoothstep(.09,.87,r));
        float feather=(1.-smoothstep(.72,1.,abs(p.y)))*(1.-smoothstep(.89,1.,segment));
        if(tint.r>.01) feather*=smoothstep(0.,.11,segment);
        color=float4(radiation(heat),min(alpha,1.)*tint.a*feather);
    } else {
        float2 p=float2(uv.x+4.,uv.y);
        float r2=dot(p,p);
        // A transparent overlay pixel needs no optional shader discard feature.
        if(r2>=1.) { color=float4(0.,0.,0.,0.); return color; }
        float2 coord=p*2.53+float2(seed,t*(tint.b>.1?.79:2.26)+seed);
        float swirl=turbulence(coord);
        float cloud=turbulence(1.91*coord+swirl*3.1);
        float n=swirl*.63+cloud*.37;
        float density=.74-r2+1.44*(n-.5);
        float feather=1.-smoothstep(.46,1.,r2);
        float alpha=tint.a*feather*smoothstep(-.19,.74,density);
        if(tint.b>.5) {
            float3 c=lerp(float3(.11,.096,.11),float3(.87,.94,.98),tint.r);
            color=float4(c*(.56+.86*n-.19*p.y),alpha);
        } else if(tint.b>.1) {
            float3 c=lerp(float3(.34,.24,.17),float3(.88,.68,.45),smoothstep(.0,.42,tint.r));
            c=lerp(c,float3(.62,.60,.56),smoothstep(.43,.62,tint.r));
            c=lerp(c,float3(.86,.95,1.),smoothstep(.65,.97,tint.r));
            color=float4(c*(.67+.63*n-.16*p.y),alpha);
        } else {
            float heat=(.76-.62*r2+2.03*(n-.5))*tint.r;
            color=float4(radiation(heat),alpha);
        }
    }
    return color;
}

// Fullscreen resolve. Keep UI coverage and text outside reconstruction.
struct Screen {float4 position:SV_Position; float2 uv:TEXCOORD;};
Screen postVS(uint i:SV_VertexID) {
    Screen v;
    v.uv=float2((i<<1)&2,i&2);
    v.position=float4(v.uv*float2(2,-2)+float2(-1,1),0,1);
    return v;
}

float3 sceneColor(float2 p) { return image.SampleLevel(bilinear,p,0).rgb; }
float luma(float3 c) { return dot(c,float3(.299,.587,.114)); }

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

float4 postPS(Screen v):SV_Target {
    uint w,h;
    image.GetDimensions(w,h);
    float2 size=float2(w,h),px=1./size;
    float2 uv=v.uv;
    float2 coord=uv*size-.5;
    float2 f=frac(coord);
    float2 center=(floor(coord)+.5)*px;
    [branch] if(grid.w>=1./512. || grid.w<=0.) {
        // WARP retains the original sample at each texel center and
        // steepens the interpolation between centers at a single tap.
        float2 t=lerp(f,f*f*(3.-2.*f),.42);
        return float4(sceneColor(center+t*px),1);
    }
    bool upscale=w+.5<viewport.x || h+.5<viewport.y;
    float3 c=sceneColor(uv);
    float3 fine=c;
    [branch] if(upscale) fine=reconstruct(center,f,px,c);
    float3 nw=sceneColor(uv-.5*px),ne=sceneColor(uv+.5*float2(px.x,-px.y));
    float3 se=sceneColor(uv+.5*px),sw=sceneColor(uv+.5*float2(-px.x,px.y));
    float a=luma(nw),b=luma(ne),d=luma(sw),e=luma(se),m=luma(c);
    float lo=min(m,min(min(a,b),min(d,e)));
    float hi=max(m,max(max(a,b),max(d,e)));
    float contrast=hi-lo;
    float3 local=c-.25*(nw+ne+sw+se);
    fine+=clamp(local*(upscale?.32:.21),-.025,.025)*(1.-smoothstep(.085,.29,contrast));
    [branch] if(contrast<max(.037,.095*hi)) return float4(fine,1);
    float2 axis=float2(d+e-a-b,a+d-b-e);
    float limit=max(.01,.025*(a+b+d+e));
    axis=clamp(axis/(limit+min(abs(axis.x),abs(axis.y))),-4.,4.)*px;
    float3 pair=.5*(sceneColor(uv-axis/6.)+sceneColor(uv+axis/6.));
    float3 wide=.5*pair+.25*(sceneColor(uv-axis*.5)+sceneColor(uv+axis*.5));
    float l=luma(wide);
    float3 edge=(l<lo || l>hi)?pair:wide;
    // Preserve resolved multisample coverage. Only filter across a small
    // distance on incoherent high-frequency materials such as grass.
    float strength=upscale?.61:grid.w<1./1800.?.32:.54;
    float amount=smoothstep(.04,.19,contrast)*strength;
    return float4(lerp(fine,edge,amount),1);
}
