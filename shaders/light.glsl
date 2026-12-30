// Trowbridge-Reitz lobe with the joint Smith term in its linear form.
float highlight(vec3 N,vec3 V,vec3 L,float rough) {
    vec3 H=L+V;
    if(dot(H,H)<=1.e-16) return 0.;
    H=unitOrUp(H);
    float a=max(.045,rough*rough), a2=a*a;
    float nh=max(0.,dot(N,H)), nl=max(.0001,dot(N,L)), nv=max(.05,dot(N,V));
    float d=nh*nh*(a2-1.)+1.;
    return a2/(3.1416*d*d)*.5/mix(2.*nl*nv,nl+nv,a);
}
// Split-sum approximation of the environment term.
vec3 mirrorTint(vec3 f0,float rough,float nv) {
    vec4 r=rough*vec4(-1.,-.0275,-.572,.022)+vec4(1.,.0425,1.04,-.04);
    float a=min(r.x*r.x,exp2(-9.28*nv))*r.x+r.y;
    return f0*(r.z-1.04*a)+V3(r.w+1.04*a);
}

// Explosions, burning wrecks, muzzle flashes and site lighting. The wrap
// keeps a low flash from leaving the far side of a hull completely black.
vec3 lampLight(vec3 N,vec3 V,vec3 diffuse,vec3 f0,float rough) {
    vec3 sum=V3(0.);
    int count=int(scene.limits.x+.5);
    LOOP for(int i=0;i<count;i++) {
        vec4 place=scene.lamps[i].place, hue=scene.lamps[i].color;
        vec3 d=place.xyz-spot;
        float r2=max(.25,dot(d,d));
        float fall=1.-r2/(place.w*place.w);
        if(fall>0.) {
            vec3 l=d/sqrt(r2);
            float wrap=clamp((dot(N,l)+.30)/1.30,0.,1.);
            vec3 beam=hue.rgb*(fall*fall/(1.+r2*hue.w));
#ifdef TC_METAL
            // Keep the white core of a flash in check and lift the pool
            // of reflected light on nearby armor and pavement at night.
            if(scene.weather.y<0.) beam*=1.+.62*(1.-fall*fall);
#endif
            sum+=beam*(diffuse*wrap+f0*min(4.,highlight(N,V,l,max(.35,rough)))*max(0.,dot(N,l)));
        }
    }
    return sum;
}

// Project the wind-driven cloud map along the sun vector. Broad soft
// bands cross roofs, roads and water together, with small sunbreaks
// travelling through the shadow of a slower, higher layer.
vec2 cloudShade(vec3 p,vec3 L) {
    if(scene.weather.x<=.001) return vec2(1.,0.);
    vec2 air=p.xz-p.y*L.xz/max(.1,L.y)-scene.front.xy;
    float veil=.58*noise(air*.0091)+.26*noise((air+.39*scene.front.xy)*.018)+
               .16*noise(air*.036-.17*scene.front.xy);
    float cloud=smoothstep(.525,.737,veil+.495*(scene.weather.x-.25));
    float sunbreak=1.-smoothstep(.20,.42,veil);
    return vec2(mix(1.05,.40,cloud)+.22*sunbreak*max(0.,scene.weather.y),cloud);
}

float sunVisibility(vec3 p,vec3 N) {
#ifdef SHADOW_NONE
    if(SHADOW_NONE) return 1.;
#endif
    vec3 coord=XFORM(scene.light,vec4(p+N*(.052*scene.grid.w),1.)).xyz;
    vec2 uv=coord.xy*.5+V2(.5);
    if(max(abs(coord.x),abs(coord.y))>.998 || coord.z<=0. || coord.z>=1.) return 1.;
    vec2 size=SHADOW_SIZE;
    // Subtexel tent filter. Keep thin contact shadows attached as the camera moves.
    vec2 grid=uv*size-V2(.5);
    vec2 f=fract(grid);
    vec2 origin=floor(grid)+V2(.5);
    float z=coord.z+.000075*scene.grid.w;
#ifdef TC_COMPARE
    // Combine neighboring taps into hardware bilinear depth comparisons.
    // The four original weights along an axis are 1-f, 2-f, 1+f, f.
    vec2 a=V2(3.)-2.*f, b=V2(1.)+2.*f;
    vec2 lo=(origin-(V2(1.)-f)/a)/size, hi=(origin+V2(1.)+f/b)/size;
    return (a.x*a.y*SHADOW_TEST(lo,z)+b.x*a.y*SHADOW_TEST(vec2(hi.x,lo.y),z)+
            a.x*b.y*SHADOW_TEST(vec2(lo.x,hi.y),z)+b.x*b.y*SHADOW_TEST(hi,z))/16.;
#else
    float lit=0.;
    LOOP for(int y=-1;y<=2;y++) LOOP for(int x=-1;x<=2;x++) {
        vec2 shift=vec2(float(x),float(y));
        vec2 w=V2(2.)-abs(shift-f);
        lit+=w.x*w.y*step(SHADOW_DEPTH((origin+shift)/size),z);
    }
    return lit/16.;
#endif
}
