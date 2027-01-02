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

// Project a sun ray to the base of the cloud deck. Vertical separation
// and wind shear let the upper layer overtake the low scud. The ray from
// a roof and the continuation of that ray on the street share one column.
vec2 cloudColumn(vec3 p) {
    return p.xz+(84.-p.y)*scene.sun.xz/scene.sun.y-scene.front.xy;
}

// Integrate extinction through the base, dense core and wispy cap.
// Return direct transmission and the fraction of cool skylight.
vec2 cloudShade(vec2 column) {
    float cover=scene.weather.x;
    if(cover<.001) return vec2(1.,0.);
    vec2 slope=scene.sun.xz/scene.sun.y;
    float body=noise((column+16.*slope)*.011);
    float base=noise((column+.087*scene.front.xy)*.032);
    float cap=noise((column+36.*slope-.16*scene.front.xy)*.017);
    float edge=.72-.56*cover;
    float low=smoothstep(edge-.10,edge+.17,.61*body+.39*base);
    float core=smoothstep(edge-.005,edge+.20,.72*body+.28*cap);
    float high=smoothstep(edge+.02,edge+.29,.48*body+.52*cap);
    float thickness=(.40*low+.94*core+.48*high)*smoothstep(.055,.60,cover);
    float direct=exp2(-thickness);
    float gap=(1.-low)*(1.-core)*smoothstep(.16,.42,cover);
    return vec2(.15+.85*direct+.12*gap*max(0.,scene.weather.y),1.-direct);
}

#ifndef TC_LITE
// A single comparison per tap is enough for the soft shadow in the air.
// Use explicit LOD even where neighbouring fragments leave the fog bank.
float mistSun(vec3 p) {
    if(scene.limits.z>.5) return 1.;
#ifdef SHADOW_NONE
    if(SHADOW_NONE) return 1.;
#endif
    vec3 uvz=XFORM(scene.light,vec4(p,1.)).xyz;
    if(max(abs(uvz.x),abs(uvz.y))>.998 || uvz.z<=0. || uvz.z>=1.) return 1.;
    vec2 uv=uvz.xy*.5+V2(.5);
#ifdef TC_COMPARE
    return SHADOW_TEST(uv,uvz.z);
#else
    return step(SHADOW_DEPTH(uv),uvz.z);
#endif
}

// Integrate light scattered towards the eye inside a shallow mist layer.
// The integration ends at the visible surface. Rays stay behind roofs and
// disappear on high ground. This is separate from the player's sight mask.
vec3 mistLight(vec3 color,vec2 column,float direct,float fog) {
    float cover=scene.weather.x;
    float sun=max(0.,scene.weather.y);
    float opening=smoothstep(.18,.42,cover)*smoothstep(.035,.46,sun);
    float moisture=smoothstep(.04,.77,scene.weather.w+.68*scene.front.z+.25*scene.front.w);
    float height=clamp(38.-spot.y,0.,40.);
    float amount=opening*moisture*(height/38.)*(1.-smoothstep(.0,.54,fog));
    BRANCH if(amount>.003) {
        vec3 path=toEye*(height/max(.28,toEye.y));
        vec2 drift=scene.front.xy*.38;
        float mist=noise((spot.xz+.35*path.xz-drift)*.021);
        amount*=smoothstep(.24,.74,mist);
        BRANCH if(amount>.003) {
            vec2 slope=scene.sun.xz/scene.sun.y;
            vec2 travel=path.xz-path.y*slope;
            vec2 q=column+.36*travel;
            // Low scud cuts narrow gaps in the broad opening. Stretch the
            // footprint of a gap along the projected light ray, keeping the
            // phase in world space even as the camera scrolls.
            vec2 axis=scene.eye.xz-scene.eye.y*slope;
            axis*=inversesqrt(max(.0001,dot(axis,axis)));
            vec2 uv=vec2(dot(q,axis),dot(q,vec2(-axis.y,axis.x)));
            float slit=smoothstep(.35,.78,noise(uv*vec2(.016,.095)));
            float openingLight=smoothstep(.53,1.,direct);
            float shadow=.62*mistSun(spot+.17*path)+.38*mistSun(spot+.61*path);
            float beam=shadow*openingLight*(.08+.92*slit);
            float phase=.73+.27*abs(dot(toEye,scene.sun.xyz));
            color*=1.-.048*amount;
            color+=amount*(.017*skyHorizon+.115*phase*beam*sunBeam);
        }
    }
    return color;
}
#endif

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
