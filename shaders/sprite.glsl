// Three octaves with their slope. The rotation decorrelates the octaves.
vec3 billow(vec2 p) {
    vec3 a=relief(p);
    vec3 b=relief(vec2(1.67*p.x+1.34*p.y,-1.34*p.x+1.67*p.y)+V2(9.71));
    vec3 c=relief(vec2(3.9*p.x-2.3*p.y,2.3*p.x+3.9*p.y)-V2(6.39));
    return vec3(.56*a.x+.29*b.x+.15*c.x,
                .56*a.yz+.29*vec2(1.67*b.y-1.34*b.z,1.34*b.y+1.67*b.z)+.15*vec2(3.9*c.y+2.3*c.z,-2.3*c.y+3.9*c.z));
}
// Radiance of burning gas. It cools through orange and a dull red before
// only soot is left.
vec3 incandescence(float heat) {
    vec3 c=vec3(1.7,.16,.018)*smoothstep(.02,.34,heat);
    c+=vec3(6.2,1.75,.20)*smoothstep(.24,.62,heat);
    return c+vec3(9.,6.6,3.1)*smoothstep(.55,1.05,heat);
}
// Returns premultiplied radiance. Coverage is zero for pure light.
vec4 spriteColor(vec2 uv,vec4 tint,float gain,float code) {
    int kind=int(code);
    float seed=fract(code);
    vec3 hue=tint.rgb*tint.rgb;
    float t=scene.eye.w;
    if(kind==0) {
        float r2=dot(uv,uv);
        float fall=max(0.,1.-r2);
        // A tight core inside a wide halo.
        return vec4(hue*(gain*tint.a*(fall*fall*fall*.14+.86*pow(fall,11.))),0.);
    }
    if(kind==2) {
        // u runs from tail to head, v across the ribbon.
        float across=1.-uv.y*uv.y;
        float along=uv.x*uv.x;
        float core=pow(max(0.,across),3.);
        vec3 c=mix(hue,V3(1.),.42*core*core*uv.x);
        return vec4(c*(gain*tint.a*along*(.16*across+.95*core)),0.);
    }
    if(kind==3) {
        // Pressure front on the ground.
        float r=length(uv);
        float rough=noise(uv*7.+V2(seed*31.))*.10;
        float d=r-.84-rough;
        float ring=exp(-d*d*150.)+.35*smoothstep(.25,.86,r)*(1.-smoothstep(.86,.98,r));
        float body=ring*tint.a*(1.-smoothstep(.96,1.,r));
        return vec4(hue*(gain*body),body*.22);
    }
    if(kind==5) {
        vec3 c=hue*(.35*sunBeam*(.6+.4*uv.y)+.5*skyHorizon)+incandescence(gain)*.35;
        return vec4(c*tint.a,tint.a);
    }
    if(kind==4) {
        // A jet uses the nozzle-to-target axis as its texture basis. Heat is
        // concentrated in the core while eddies shed from the flanks.
        float progress=uv.x;
        vec2 p=vec2(progress,uv.y/(.18+progress));
        vec3 swirl=billow(vec2(p.x*6.7-t*10.,p.y*1.9)+V2(seed*46.));
        float r=abs(p.y+.42*(swirl.x-.5));
        vec3 jet=billow(vec2(p.x*12.5-t*17.,p.y*4.4)+V2(swirl.x*3.4+seed*17.));
        float density=.80-r+1.15*(jet.x-.5)+.55*(swirl.x-.5);
        float heat=density*1.1+.42-.55*p.x;
        float feather=(1.-smoothstep(.70,1.,abs(p.y)))*(1.-smoothstep(.82,1.,progress))*smoothstep(0.,.05,progress);
        float body=clamp(smoothstep(.04,.42,density)*tint.a*feather,0.,1.);
        return vec4(incandescence(heat)*(gain*body),body*(.25+.55*progress));
    }
    // Smoke, dust, steam and fire are one volume. Its billows bend the light
    // of the sun, and heat makes the thin parts of the cloud glow.
    float r2=dot(uv,uv);
    if(r2>=1.) return V4(0.);
    vec2 drift=vec2(seed*37.,seed*91.-t*(gain>.02?1.5:.32));
    vec3 cloud=billow(uv*1.55+drift+uv*r2*.35);
    vec3 curl=relief(uv*4.3+V2(cloud.x*2.1)-drift*1.6);
    float n=.78*cloud.x+.22*curl.x;
    float bulk=1.-r2;
    float density=smoothstep(.10,.62,bulk*.95+1.55*(n-.5));
    float body=clamp(density*smoothstep(0.,.34,bulk)*tint.a,0.,1.);
    vec3 eye=normalize(scene.eye.xyz);
    vec3 across=normalize(cross(vec3(0.,1.,0.),eye)), down=-cross(eye,across);
    vec2 bend=uv*1.05-(cloud.yz*.30+curl.yz*.16);
    vec3 N=normalize(across*bend.x+down*bend.y+eye*.85);
    float sun=clamp(.42+.62*dot(N,scene.sun.xyz),0.,1.);
    float depth=mix(1.,.50,density*tint.a)*(.72+.56*n);
    vec3 light=sunBeam*(sun*sun*.72)+mix(skyBounce*.8,skyHorizon,clamp(.5+.5*N.y,0.,1.))*.72;
    vec3 c=hue*light*depth;
    if(gain>.004) {
        float heat=gain*(.44+.80*bulk)+1.35*gain*(n-.5);
        c=c*(1.-.8*min(1.,gain))+incandescence(heat)*(.35+.75*min(1.4,gain));
    }
    return vec4(c*body,body);
}
