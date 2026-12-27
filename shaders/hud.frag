#version 450
#include "common.glsl"
#include "fog.glsl"
layout(location=0) in vec2 uv;
layout(location=1) in vec4 tint;
layout(set=0,binding=2) uniform sampler2D atlas;
layout(location=0) out vec4 color;

float hash(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.103,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p) {
    vec2 g=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(g),hash(g+vec2(1,0)),f.x),mix(hash(g+vec2(0,1)),hash(g+1.),f.x),f.y);
}

// Projected gas parcels reuse the overlay pipeline. Noise follows simulation
// time and the emitter, not screen coordinates or the presentation clock.
float turbulence(vec2 p) {
    const mat2 step=mat2(1.67,-1.34,1.34,1.67);
    float v=.56*noise(p);
    p=step*p+9.71;
    v+=.26*noise(p);
    p=step*p-6.39;
    v+=.13*noise(p);
    return v+.05*noise(step*p);
}

vec3 radiation(float heat) {
    vec3 c=mix(vec3(.157,.088,.07),vec3(.93,.173,.016),smoothstep(.01,.38,heat));
    c=mix(c,vec3(1.,.61,.045),smoothstep(.27,.65,heat));
    return mix(c,vec3(1.,.993,.83),smoothstep(.61,.96,heat));
}

void main() {
    if(uv.x< -16.) {
        float fog=fogAt(vec2(uv.x+20.,uv.y));
        color=vec4(.023,.055,.082,fog);
        return;
    }
    if(uv.x>-1.) {
        bool locked=uv.x>1.;
        color=texture(atlas,vec2(locked?uv.x-2.:uv.x,uv.y))*tint;
        if(locked) color.rgb=vec3(.86,.95,1.)*dot(color.rgb,vec3(.16,.42,.07));
        return;
    }
    float t=scene.eye.w;
    float seed=tint.g*46.;
    if(uv.x< -6.) {
        // A jet uses the nozzle-to-target axis as its texture basis. Heat
        // is concentrated in the core while eddies shed from the flanks.
        float segment=uv.x+8.;
        float progress=mix(tint.r,tint.b,segment);
        // Divide by the local half-width after interpolation. Affine UVs
        // across the two triangles of a tapered stream leave a diagonal seam.
        vec2 p=vec2(progress,uv.y/(.18+progress));
        vec2 coord=vec2(p.x*7.7-t*11.,p.y*2.7)+seed;
        float swirl=turbulence(coord);
        float r=abs(p.y+.36*(swirl-.5));
        float jet=turbulence(coord*vec2(1.78,2.38)+swirl*4.4);
        float density=.74-r+1.26*(jet-.5)+.57*(swirl-.5);
        float heat=density+.43-.49*p.x;
        float alpha=smoothstep(.04,.31,density)+.36*(1.-smoothstep(.09,.87,r));
        float feather=(1.-smoothstep(.72,1.,abs(p.y)))*(1.-smoothstep(.89,1.,segment));
        if(tint.r>.01) feather*=smoothstep(0.,.11,segment);
        color=vec4(radiation(heat),min(alpha,1.)*tint.a*feather);
    } else {
        vec2 p=vec2(uv.x+4.,uv.y);
        float r2=dot(p,p);
        // A transparent overlay pixel needs no optional shader discard feature.
        if(r2>=1.) { color=vec4(0.); return; }
        vec2 coord=p*2.53+vec2(seed,t*(tint.b>.1?.79:2.26)+seed);
        float swirl=turbulence(coord);
        float cloud=turbulence(1.91*coord+swirl*3.1);
        float n=swirl*.63+cloud*.37;
        float density=.74-r2+1.44*(n-.5);
        float feather=1.-smoothstep(.46,1.,r2);
        float alpha=tint.a*feather*smoothstep(-.19,.74,density);
        if(tint.b>.5) {
            vec3 c=mix(vec3(.11,.096,.11),vec3(.87,.94,.98),tint.r);
            color=vec4(c*(.56+.86*n-.19*p.y),alpha);
        } else if(tint.b>.1) {
            vec3 c=mix(vec3(.34,.24,.17),vec3(.88,.68,.45),smoothstep(.0,.42,tint.r));
            c=mix(c,vec3(.62,.60,.56),smoothstep(.43,.62,tint.r));
            c=mix(c,vec3(.86,.95,1.),smoothstep(.65,.97,tint.r));
            color=vec4(c*(.67+.63*n-.16*p.y),alpha);
        } else {
            float heat=(.76-.62*r2+2.03*(n-.5))*tint.r;
            color=vec4(radiation(heat),alpha);
        }
    }
}
