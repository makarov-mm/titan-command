#version 460
#if defined(TC_RAYS) && !defined(TC_METAL)
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference2 : require
#endif
#include "common.glsl"
layout(location=0) in vec3 world;
layout(location=1) in vec4 n;
layout(location=2) in vec4 tint;
layout(location=3) flat in vec4 params;
layout(location=4) in vec3 localPos;
layout(location=5) in vec3 localNormal;
layout(location=0) out vec4 color;
#ifdef TC_METAL
layout(set=0,binding=1) uniform sampler2DShadow shadow;
#else
layout(set=0,binding=1) uniform sampler2D shadow;
#endif
#if !defined(TC_RAYS) && !defined(TC_SURFACE)
layout(set=0,binding=4) uniform sampler2D mirrorImage;
#endif
#include "fog.glsl"
#if defined(TC_RAYS) && defined(TC_METAL)
#include "metal_lighting.glsl"
#elif defined(TC_RAYS)
#include "rays.glsl"
#endif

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
float lightSample(vec3 N) {
    vec3 coord=(scene.light*vec4(world+N*(.052*scene.grid.w),1)).xyz;
    vec2 uv=coord.xy*.5+.5;
    if(any(greaterThan(abs(coord.xy),vec2(.998))) || coord.z<=0. || coord.z>=1.) return 1.;
    vec2 texel=1./vec2(textureSize(shadow,0));
    // Subtexel tent filter. Keep thin contact shadows attached as the camera moves.
    vec2 grid=uv/texel-.5;
    vec2 f=fract(grid);
    vec2 originUV=(floor(grid)+.5)*texel;
#ifdef TC_METAL
    // Combine neighbouring taps into hardware bilinear depth comparisons.
    // The four original weights along an axis are 1-f, 2-f, 1+f, f.
    vec2 a=3.-2.*f, b=1.+2.*f;
    vec2 lo=originUV-texel*(1.-f)/a;
    vec2 hi=originUV+texel*(1.+f/b);
    float z=coord.z+.000075;
    float visibility=(a.x*a.y*texture(shadow,vec3(lo,z))+
                      b.x*a.y*texture(shadow,vec3(hi.x,lo.y,z))+
                      a.x*b.y*texture(shadow,vec3(lo.x,hi.y,z))+
                      b.x*b.y*texture(shadow,vec3(hi,z)))/16.;
#else
    float lit=0.;
    for(int y=-1;y<=2;y++) for(int x=-1;x<=2;x++) {
        vec2 delta=vec2(x,y);
        vec2 w=2.-abs(delta-f);
        lit+=w.x*w.y*step(texture(shadow,originUV+delta*texel).r,coord.z+.000075);
    }
    float visibility=lit/16.;
#endif
#ifdef TC_RAYS
    // Resolve sub-texel contacts with the real articulated meshes, retaining
    // some filtered coverage for fine railings at the outer shadow edge.
#ifdef TC_METAL
    visibility=mix(visibility,textureLod(rayLight,lightUV(),0.).r,.79*coverage());
#else
    vec3 origin=world+.036*N+.019*scene.sun.xyz;
    visibility=mix(visibility,visibilityRay(origin,scene.sun.xyz,156.),.79);
#endif
#endif
    return visibility;
}
vec3 team(float owner) {
    return owner<-.5?vec3(1.,.51,.075):scene.paint[clamp(int(owner),0,7)].lamp.rgb;
}
// The camera normalizes clip W to one at the focus plane.
float metresPerPixel() { return scene.viewport.z/gl_FragCoord.w; }
float band(float r,float width) {
    return 1.-smoothstep(width,width+metresPerPixel(),abs(r));
}
#include "ground.glsl"

// Convert a height texture in model coordinates to a world-space normal.
// The screen-space tangent basis follows rotating and scaled machinery.
vec3 bump(vec3 normal,float height) {
    vec3 dpdx=dFdx(world),dpdy=dFdy(world);
    vec3 a=cross(dpdy,normal),b=cross(normal,dpdx);
    float det=dot(dpdx,a);
    vec3 gradient=dFdx(height)*a+dFdy(height)*b;
    return normalize(normal-sign(det)*gradient/max(abs(det),.00001));
}

// Use model coordinates so oil streaks, chips, seams and fasteners move
// with a swinging turret or a structure rising out of the building site.
float cladding(vec3 p,vec3 N,int m,float detail,inout vec3 base,inout float spec,inout float gloss) {
    vec3 n=abs(N);
    vec2 uv=n.y>.65?p.xz:n.z>n.x?p.xy:p.zy;
    vec2 coord=uv+vec2(.127,.321);
    float alloy=m==2?1.:0.;
    float aggregate=m==0?1.:0.;
    float scale=aggregate>.5?1.52:1.;
    vec2 pitch=vec2(3.12,1.86)*scale;
    vec2 seam=abs(fract(coord/pitch+.5)-.5)*pitch;
    float joint=min(seam.x,seam.y);
    float panel=hash(floor(coord/pitch));
    float fine=1.-smoothstep(.18,.63,metresPerPixel());
    float crease=band(joint,.018)*fine;
    float rivet=band(length(seam-.174),.047)*fine*(1.-aggregate);
    float grain=noise(uv*mix(6.,1.58,smoothstep(.03,.24,metresPerPixel())));
    float drip=noise(uv*vec2(3.9,.27));
    float wear=.35*noise(uv*.38)+.39*noise(uv*1.44)+.26*drip;
    float grime=1.-smoothstep(.06,3.8,p.y+.91*wear);
    float oxidation=smoothstep(.66,.88,wear+.11*grime+.13*crease+.21*(grain-.5));
    float rim=(1.-smoothstep(.018,.21,joint))*(1.-aggregate);
    float scrape=smoothstep(.54,.77,noise(uv*vec2(.53,10.))+.16*rim)*(1.-aggregate);
    float chip=smoothstep(.64,.97,.32*rim+scrape*.34+grain*.44)
               *(1.-smoothstep(.032,.15,metresPerPixel()));
    base*=.87+.28*(panel-.5)*detail+.67*(wear-.46)*detail+.26*(grain-.5)*fine-.31*grime;
    base=mix(base,vec3(.28,.11,.041),oxidation*detail*(.41-.19*aggregate));
    base=mix(base,vec3(.35,.38,.42),chip*.38);
    base*=1.-.52*crease;
    base+=vec3(.065,.08,.096)*(rivet+.19*rim*fine);
    spec=(.12+.16*alloy-.09*aggregate)*(.6+.69*wear+.33*chip);
    gloss=23.+40.*alloy+18.*panel;
    return .046*wear+.009*grain+.031*rivet-.047*crease-.016*oxidation;
}

// The apron is ground projected. Its center is the simulation's unloading
// point and both sides stay clear for the harvesting unit's drive train.
void apron(vec2 off,float owner,inout vec3 base,inout vec3 glow) {
    vec2 q=abs(off);
    if(q.x>5.56 || q.y>5.5) return;
    float groove=abs(fract(off.y*.7)-.5);
    float hatch=step(.49,fract(.59*(off.y-q.x)));
    float guide=abs(fract((off.y-.48*q.x)/2.69)-.5);
    float pulse=.55+.45*cos(2.36*off.y+4.*scene.eye.w);
    vec3 floorPaint=mix(vec3(.075,.098,.112),vec3(.166,.19,.205),smoothstep(.02,.13,groove));
    if(q.x>4.17) floorPaint=mix(vec3(.026,.034,.045),vec3(.95,.5,.031),hatch);
    else if(q.x<2.82 && q.y<4.2) {
        float arrows=1.-smoothstep(.102,.156,guide);
        floorPaint=mix(floorPaint,vec3(.98,.64,.105),arrows);
        glow+=vec3(.83,.45,.05)*pulse*arrows*.72;
    }
    glow+=team(owner)*band(q.x-3.85,.082)*(.68+.75*pulse);
    base=floorPaint*(.81+.24*noise(off*1.58));
}
// Wake marks carry a heading in radians. A +12 bias tags the twin curtains
// of spray from a hover drive, outside the range of wrapped hull headings.
float wake(vec2 off,float heading) {
    bool hover=heading>6.;
    float angle=heading-(hover?12.:0.);
    vec2 side=vec2(cos(angle),sin(angle));
    float x=abs(dot(off,side)), z=dot(off,vec2(-side.y,side.x));
    if(z< -5. || z>20. || x>11.) return 0.;
    float froth=noise(vec2(1.7*x,z*.56-scene.eye.w*3.1)+noise(world.xz*1.72));
    float v=x-(hover?3.9+.3*z:3.3+.39*z)-(1.+.04*z)*(froth-.5);
    float bow=(band(v,.29)+.46*band(v+.86,.15))*
              smoothstep(-5.,-1.,z)*(1.-smoothstep(3.,16.,z));
    float prop=abs(x-(hover?3.23:1.55));
    float churn=(1.-smoothstep(.15,.55+.13*max(0.,z),prop))*
                smoothstep(hover?-3.:3.,5.,z)*(1.-smoothstep(6.,20.,z));
    return (bow+churn)*(.066+1.23*froth*froth);
}
void markings(inout vec3 albedo, inout vec3 glow, inout float ao, inout vec3 normal, bool wet) {
    vec2 p=world.xz;
    float px=metresPerPixel();
    int count=int(scene.grid.z);
    ivec2 tile=clamp(ivec2((p+scene.grid.x)/scene.grid.y),ivec2(0),ivec2(count-1));
    ivec2 span=ivec2(mark[tile.y*count+tile.x].xy);
    for(int i=0;i<scene.relays.length();i++) {
        vec4 flag=scene.relays[i];
        if(flag.w==0.) continue;
        float d=distance(p,flag.xy);
        vec3 hue=team(flag.z);
        glow+=hue*(band(d-flag.w,.095+px*.26)*.76+band(d-flag.w+.54,.035)*.30
            +.084*(1.-smoothstep(0.,flag.w,d))+.56*band(d-2.6,.07));
        ao*=.52+.48*smoothstep(0.,5.,d);
    }
    float track=0., blood=0.;
    for(int i=span.x;i<span.y;i++) {
        vec4 v=mark[i];
        vec2 off=p-v.xy;
        if(v.z< -100.) {
            if(wet) continue;
            if(v.z< -300.) {
                // Dark pool under a fallen soldier. Irregular capillaries
                // run a little farther than the central stain.
                float radius=-300.-v.z;
                float r=length(off*vec2(.91,1.08))/radius;
                if(r<1.46) {
                    float edge=r+.45*(noise(p*2.7)-.5)+.28*(noise(p*.95)-.5);
                    float stain=1.-smoothstep(.72,.99,edge);
                    stain+=.56*step(.79,noise(p*4.4))*(1.-smoothstep(1.,1.45,r));
                    blood=max(blood,min(1.,stain)*v.w);
                }
            } else if(v.z< -200.) {
                // The old slab is broken at the seams. Exposed concrete and
                // the dark perimeter survive under subsequent construction.
                vec2 wall=abs(off)-vec2(-200.-v.z,v.w);
                float d=max(wall.x,wall.y);
                if(d>1.55) continue;
                float grain=noise(p*2.87);
                float wear=noise(p*.46);
                d+=.49*(grain-.5)+.77*(wear-.5);
                float slab=1.-smoothstep(-.24,.42,d);
                vec2 joint=abs(fract((off+1.57)/3.14)-.5);
                float seam=1.-smoothstep(.009,.058,min(joint.x,joint.y));
                float border=1.-smoothstep(.34,1.15,abs(d+.35));
                vec3 cement=vec3(.195,.183,.16)*(.54+.68*grain)*(.52+.70*wear);
                cement*=1.-.52*seam;
                albedo=mix(albedo,cement,slab*(.4+.43*wear));
                albedo*=1.-.61*border;
                ao*=1.-.22*border;
            } else {
                // Raised, fractured lip and an inward-facing crater bowl.
                float radius=-100.-v.z;
                vec2 q=off/radius;
                float r=length(q);
                if(r>1.34) continue;
                float dust=noise(p*3.71);
                float rocks=noise(p*1.35);
                float rough=noise(p*.52);
                float d=r+.215*(rough-.5)+.123*(rocks-.5)+.06*(dust-.5);
                float halo=1.-smoothstep(.46,1.17,d);
                float pit=1.-smoothstep(.36,.78,d);
                float lip=1.-smoothstep(.02,.23,abs(d-.74));
                float chips=smoothstep(.57,.74,.47*rocks+.53*dust);
                vec3 soil=vec3(.055,.041,.032)*(.49+.74*dust+.54*rough);
                albedo=mix(albedo,soil,.62*halo+.33*pit);
                albedo+=vec3(.19,.168,.135)*lip*(.22+.79*chips);
                albedo*=1.-.33*pit;
                ao*=1.-.37*pit;
                float slope=(.33*smoothstep(.63,.86,d)*lip-.61*pit)*smoothstep(.03,.46,r);
                vec2 tilt=q/max(.01,r)*slope+.23*(vec2(rocks,dust)-.5)*halo;
                normal=normalize(normal+vec3(tilt.x,0.,tilt.y));
            }
            continue;
        }
        if(v.z>=92. && v.w>7.) {
            if(wet) continue;
            vec2 code=v.zw-vec2(100.,0.);
            vec2 bins=round(code/16.);
            vec2 stepXZ=code-16.*bins;
            float size=length(stepXZ);
            vec2 fwd=stepXZ/max(.001,size);
            float along=dot(off,fwd),side=dot(off,vec2(fwd.y,-fwd.x));
            if(abs(along)>size*.5+.52 || abs(side)>4.4) continue;
            float aa=max(.095,px*.62);
            if(bins.x>3.5) {
                float lane=abs(side-(bins.x<4.5?-2.625:2.625));
                float ends=1.-smoothstep(size*.5-.09,size*.5+.29,abs(along));
                float tread=ends*(1.-smoothstep(.70-aa,.76+aa,lane));
                float block=.69+.31*cos(6.6*along+lane*3.1);
                blood=max(blood,tread*block*bins.y/31.);
                continue;
            }
            float stamp;
            if(bins.x>1.5) {
                // A step is one planted foot. Chamfer the toe and leave a heel gap.
                bool boot=bins.x>2.5;
                vec2 q=abs(vec2(side,along))-vec2(boot?.28:.89,.5*size);
                float bevel=boot?.11:.32;
                float sole=max(max(q.x,q.y),.707*(q.x+q.y+bevel));
                stamp=1.-smoothstep(-aa,aa,sole);
                float gap=abs(along+.19*size);
                stamp*=.40+.60*smoothstep(.04*size,.04*size+aa,gap);
                if(!boot) stamp*=.81+.19*cos(8.9*along+2.*abs(side));
            } else {
                // The two parallel ruts follow the tire or crawler contact patches.
                bool tread=bins.x>.5;
                float lane=abs(abs(side)-(tread?2.625:3.23));
                float width=tread?.86:.61;
                float ends=1.-smoothstep(size*.5-.09,size*.5+.29,abs(along));
                stamp=ends*(1.-smoothstep(width-aa,width+aa,lane));
                float cleat=cos(along*(tread?6.6:8.7)+lane*3.1);
                stamp*=tread?.81+.19*cleat:.79+.13*cleat+.08*cos(lane*13.);
            }
            track=max(track,stamp*bins.y/31.);
            continue;
        }
        if(v.z==0.) {
            // Zero-radius marks carry a wake heading, apron or firelight.
            if(v.w>=100.) {
                bool cool=v.w>=200.;
                float radius=v.w-(cool?200.:100.);
                float lamp=max(0.,1.-length(off)/radius);
                glow+=(cool?vec3(.073,.135,.185):vec3(.211,.125,.043))*lamp*lamp;
            } else if(v.w>30.) {
                float r=v.w-30.;
                float light=1.-smoothstep(0.,r,length(off));
                glow+=vec3(.9,.22,.036)*light*light;
            } else if(v.w>=20.) apron(off,v.w-20.,albedo,glow);
            else if(wet) albedo+=vec3(.68,.92,1.)*wake(off,v.w);
            continue;
        }
        if(v.z<0.) {
            vec2 delta=abs(off)-vec2(-v.z,abs(v.w));
            float d=length(max(delta,vec2(0)));
            ao*=1.-.49*exp(-.51*d);
            if(v.w<0.) glow+=team(0.)*band(d-.52,.11+px*.45);
            continue;
        }
        float d=length(off);
        if(v.w<0.) {
            // Player color for normal range, amber for low power, red for an invalid site.
            vec3 hue=v.w < -2.5?vec3(1.,.51,.075):v.w < -1.5?vec3(1.,.12,.06):team(0.);
            float rim=d-v.z;
            float line=band(rim,.055+px*.83);
            albedo*=1.-.52*band(rim,.11+px*2.15);
            glow+=hue*(line*1.35+.042*(1.-smoothstep(-2.,0.,rim)));
            continue;
        }
        ao*=1.-.62*exp(-2.*dot(off,off)/(v.z*v.z));
        if(v.w>0.) {
            float a=atan(off.x,off.y);
            float rim=d-v.z;
            glow+=team(v.w-1.)*(.25*exp(-2.*abs(rim)) + 1.35*band(rim,.085+.35*px)
                +.88*band(rim-.52,.095)*step(.89,cos(4.*a)));
            albedo*=1.-.57*band(rim,.27+px*.7);
        }
    }
    if(track>0.) {
        float pressure=.54+.25*noise(p*1.63);
        albedo*=1.-pressure*track;
        ao*=1.-.14*track;
    }
    if(blood>0.) {
        vec3 pigment=mix(vec3(.069,.004,.006),vec3(.27,.012,.008),noise(p*2.57));
        albedo=mix(albedo,pigment,blood*.94);
        ao*=1.-.12*blood;
    }
    // Evaluate the derivatives on both sides of the shoreline.
    vec3 tracked=bump(normal,-.18*track*(.65+.35*track));
    if(!wet) normal=tracked;
    if(scene.viewport.w>0. && px<.9) {
        vec2 cell=abs(fract(p/scene.viewport.w)-.5);
        float edge=min(cell.x,cell.y)*scene.viewport.w;
        glow+=vec3(.09,.23,.27)*band(edge,.055)*(1.-smoothstep(.3,.9,px));
    }
}
// Compact waves on a triangular grid. Return elevation and its analytic
// gradient together. The kernel and its derivatives vanish at the perimeter,
// so the nearest three vertices are sufficient even across triangle seams.
vec3 waveKernel(vec2 uv,vec2 cell) {
    vec2 g=vec2(hash(cell),hash(cell+vec2(17.,113.)))*2.-1.;
    float q=max(0.,.5-dot(uv,uv));
    float h=dot(g,uv);
    return q*q*q*vec3(q*h,q*g-8.*h*uv);
}
vec3 waveBand(vec2 p,vec2 axis,vec2 scale) {
    mat2 basis=mat2(axis,vec2(-axis.y,axis.x));
    vec2 uv=scale*(transpose(basis)*p);
    vec2 lattice=floor(uv+dot(uv,vec2(.366025404)));
    vec2 d=uv-lattice+dot(lattice,vec2(.211324865));
    vec2 next=d.x>d.y?vec2(1,0):vec2(0,1);
    vec3 wave=waveKernel(d,lattice)+
              waveKernel(d-next+.211324865,lattice+next)+
              waveKernel(d-.577350269,lattice+1.);
    return vec3(58.*wave.x,14.*basis*(scale*wave.yz)/scale.y);
}

// Distance to the zero contour is packed in metres/32 in the shore mesh.
// The open sea below the Pier backdrop uses the separate sea pass.
vec3 channel(vec2 p,float d,int arena,float cloud,out vec3 normal) {
    bool quay=arena==0 || arena==4;
    float px=metresPerPixel();
    float t=scene.eye.w;
    float detail=1.-smoothstep(.21,.88,px);
    float grit=(noise(p*.61)+.26*noise(p*2.7)-.63)*detail;
    float bank=d+(quay?0.:.87*grit);
    normal=vec3(0,1,0);
    if(bank<0.) {
        if(quay) {
            float s=p.x+p.y;
            float hatch=mix(.4,smoothstep(.43,.58,fract(s*.59)),detail);
            float rail=1.-smoothstep(.31,.41,abs(bank+.75));
            vec3 paint=mix(vec3(.032,.043,.053),vec3(.91,.48,.042),hatch);
            return mix(vec3(.081,.11,.14),paint,rail)*(.83+.32*grit);
        }
        vec3 stone=arena==2?vec3(.54,.79,.98):arena==3?vec3(.4,.31,.14):vec3(.84,.49,.21);
        return stone*(.51+.34*smoothstep(.05,1.52,-bank)+.29*grit);
    }

    // Refract the fetch around islands and through patches of wind shelter.
    // The swell, cross sea, chop and capillary bands move independently.
    // No wrapping coordinates or repeating wave phases are used.
    vec2 flow=vec2(-.49,.18)*t;
    float broad=noise(p*.019+flow*.14);
    float shadow=noise(p*.009-flow*.13);
    vec2 drift=vec2(noise(p*.041-flow*.12),noise(p*.027+flow*.13+17.))-.5;
    vec2 w=p+drift*7.4+vec2(broad,shadow)*9.6;
    float wind=smoothstep(.19,.89,shadow*.62+broad*.38);
    vec3 longWave=waveBand(w+flow*2.7,vec2(.63,.777),vec2(.021,.045));
    vec3 crossSea=waveBand(w-vec2(.76,.38)*t,vec2(.971,-.24),vec2(.042,.112));
    vec2 twist=drift*2.+vec2(longWave.x,crossSea.x)*.83;
    vec3 chop=waveBand(p+twist+flow*.97,vec2(.831,.556),vec2(.106,.29));
    vec3 cap=waveBand(p+twist*.42+vec2(.21,-.37)*t,vec2(-.57,.821),vec2(.39,.66));
    float fine=1.-smoothstep(.21,.56,px);
    vec2 tilt=longWave.yz*.074+crossSea.yz*.059+chop.yz*(.078*detail)+cap.yz*(.052*fine);
    tilt*=(.57+.80*wind)*mix(.74,1.,smoothstep(0.,18.,bank));
    normal=normalize(vec3(tilt.x,1.,tilt.y));
#ifdef TC_SURFACE
    return vec3(0.);
#else
    vec3 deep=vec3(.005,.047,.096), shallow=vec3(.026,.346,.352);
    if(arena==1) {deep=vec3(.011,.096,.141); shallow=vec3(.146,.52,.39);}
    if(arena==2) {deep=vec3(.024,.081,.196); shallow=vec3(.193,.58,.77);}
    if(arena==3) {deep=vec3(.006,.078,.092); shallow=vec3(.059,.46,.281);}
    if(arena==4) {deep=vec3(.009,.058,.127); shallow=vec3(.053,.43,.48);}
    if(arena==5) {deep=vec3(.012,.105,.15); shallow=vec3(.134,.55,.416);}
    float shoal=exp(-max(0.,bank+3.1*(cloud-.5))*.073);
    float crest=.49*longWave.x+.39*crossSea.x+.58*chop.x;
    vec3 water=mix(deep,shallow,shoal)*(.65+.38*broad+.18*shadow+.2*crest*detail+.102*grit+.112*cloud);
    vec3 view=normalize(scene.eye.xyz+(scene.lens.xyz-world)*scene.lens.w);
    vec3 skyDir=reflect(-view,normal);
    float fresnel=.022+.8*pow(1.-clamp(dot(view,normal),0.,1.),4.);
    vec3 sky=mix(vec3(.61,.787,.89),vec3(.045,.151,.273),smoothstep(.05,.84,skyDir.y));
    // The water plane and mirrored pass share a waterline at 4 cm.
    // Distort the reflected silhouettes in camera space, not in map axes.
    vec2 shift=vec2(scene.view[0].x*tilt.x+scene.view[2].x*tilt.y,
                    scene.view[0].y*tilt.x+scene.view[2].y*tilt.y);
    vec3 image=poolColor(shift*(2.15/length(vec2(scene.view[0].x,scene.view[2].x))),sky);
#ifdef TC_RAYS
#ifdef TC_METAL
    image=filteredReflection(sky,waveSurface,vec3(0,1,0));
#else
    image=tracedReflection(world+vec3(0,.045,0),skyDir,sky);
#endif
    water=mix(water,image,clamp(fresnel+.225+.21*shoal,0.,.86));
#else
    water=mix(water,image,fresnel+.168+.16*shoal);
#endif
    // Thin transient ribbons of focused light below the surface.
    vec2 bed=p*vec2(.57,.72)+tilt*1.8;
    float filigree=abs(.52-noise(bed+flow*.33));
    float luster=1.-smoothstep(.015,.083,filigree);
    water+=vec3(.11,.24,.21)*shoal*detail*luster*(.59+.62*cap.x);
    // Wind rips a short-lived patch of whitecaps off the steepest waves.
    float foam=smoothstep(.387,.684,crest+.25*cap.x+.16*wind);
    float bubbles=noise(p*1.43+tilt+flow*.82);
    float tide=bank-.61-.86*longWave.x-.77*grit;
    float roll=1.-smoothstep(.08,.51,abs(tide));
    float surf=.38*roll+.43*band(tide,.079)+.29*band(tide-1.42-.6*crossSea.x,.069);
    water*=.67+.33*smoothstep(0.,1.4,bank);
    water+=vec3(.67,.89,.92)*((.41*foam*detail+surf)*(.16+.96*bubbles*bubbles)+.41*exp(-bank*2.9));
    // The playing square ends at the line of buoys.
    float rim=max(abs(p.x),abs(p.y));
    water*=1.-.52*smoothstep(scene.grid.x-4.,scene.grid.x,rim);
    water+=vec3(.66,.38,.07)*band(rim-scene.grid.x+1.6,.11)*step(.68,fract((p.x+p.y)*.25));
    return water;
#endif
}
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
#ifdef TC_METAL
    if(params.x!=6. && fogAt(.5+world.xz/(2.*scene.grid.x))>=.99) {
#ifdef TC_SURFACE
        color=vec4(0.);
        surfaceNormals=vec4(0.);
#else
        color=vec4(vec3(.022,.055,.083)+vec3(.016,.029,.035)*noise(world.xz*.048),1.);
#endif
        return;
    }
#endif
    int m=int(tint.a+.5);
    int arena=int(scene.sun.w+.5);
    bool mech=params.x==1.;
    bool sea=params.x==2.;
    bool deck=!mech && !sea && m==16;
    vec3 N=normalize(n.xyz);
    vec3 geometric=N;
    float film=0.;
    vec3 L=scene.sun.xyz;
    vec3 V=normalize(scene.eye.xyz+(scene.lens.xyz-world)*scene.lens.w);
    vec3 base=tint.rgb,emission=vec3(0);
    float spec=.055, gloss=32.,ao=max(.2,n.w);
    vec2 p=world.xz;
    vec2 q=p+world.y*vec2(.37,.84);
    float detail=1.-smoothstep(.21,.88,metresPerPixel());
    float grain=(noise(q*1.67)-.5)*detail;
    float stains=mix(.28+.44*noise(q*.018),.45*noise(q*.065)+.3*noise(q*.27)+.25*noise(q*1.25),detail);
#ifdef TC_SURFACE
    if(params.x==6.) {
        color=vec4(world,1.);
        surfaceNormals=vec4(encode(N),vec2(0.));
        return;
    }
#else
    if(params.x==6.) {
        float r=length(p);
        vec2 grid=abs(fract(p*.5)-.5);
        float v=band(.5-max(grid.x,grid.y),.002);
        float a=atan(p.x,p.y);
        vec3 studio=mix(vec3(.029,.092,.127),vec3(.004,.012,.023),smoothstep(3.,21.,r));
        studio+=vec3(.008,.04,.05)*v;
        studio+=vec3(.025,.35,.47)*(band(r-8.,.028)+.42*band(r-8.28,.018)
            +step(.75,cos(a*120.))*band(r-8.68,.22)*.68);
        studio*=.43+.57*lightSample(N);
        studio*=.6+.4*smoothstep(0.,6.,r);
        color=vec4(pow(studio,vec3(.47)),1);
        return;
    }
#endif
    if(mech) {
        spec=.33; gloss=44.;
        if(m==1 || m==2 || m==3 || m==16) {
            base=vec3(.014,.019,.025);
            spec=m==1?.11:.044;
        }
        if(m==4) base*=.43;
        if(m==7) {base*=.74; spec=.64;}
        if(m==13 || m==17) emission=base*2.9;
        if(m==21) {emission=base*.36; spec=.65;}
        if(m==0 || m==6 || m==4 || m==7) {
            vec3 face=abs(localNormal);
            vec2 uv=face.y>.65?localPos.xz:face.z>face.x?localPos.xy:localPos.zy;
            float patina=noise(uv*1.13);
            float scuffs=noise(uv*vec2(.89,6.42));
            float close=1.-smoothstep(.08,.34,metresPerPixel());
            float chipped=smoothstep(.68,.91,.58*scuffs+.42*patina)*close;
            base=mix(base*(.9+.23*patina),vec3(.315,.331,.358),chipped*.47);
            N=bump(N,.026*patina+.007*scuffs*close-.014*chipped);
            gloss=53.+38.*patina;
            spec*=.73+.37*patina;
        }
        base*=1.16;
        emission+=max(0.,params.y)*vec3(.4,.13,.04);
    } else if(m==254 && params.x==0.) {
        base=channel(p,32.*n.w,arena,stains,N);
        spec=n.w>0.?.127:.12;
        gloss=n.w>0.?275.:38.;
        ao=1.;
#ifndef TC_SURFACE
        // Reflections use the wave normal before applying wake decals.
        markings(base,emission,ao,N,n.w>0.);
#endif
    } else if(sea) {
        vec2 drift=vec2(-.49,.18)*scene.eye.w;
        vec2 seaUV=p+2.6*vec2(stains,noise(p*.042+drift*.14));
        vec3 broad=waveBand(seaUV+drift*2.7,vec2(.63,.777),vec2(.021,.045));
        vec3 small=waveBand(p+1.9*broad.x+drift*.97,vec2(.831,.556),vec2(.106,.29));
        float ripples=.48+.61*broad.x;
        float shimmer=.58+.42*small.x;
        float edge=max(abs(p.x),abs(p.y))-scene.grid.x-5.;
        base=mix(vec3(.009,.058,.094),vec3(.032,.19,.246),stains)*(.7+.43*ripples);
        base+=vec3(.21,.34,.39)*smoothstep(.68,.962,ripples*.58+shimmer*.42)*detail;
        vec2 tilt=.08*(broad.yz+small.yz);
        N=normalize(vec3(tilt.x,1.,tilt.y));
        base*=.69+.31*smoothstep(0.,8.,edge);
        base+=vec3(.16,.29,.26)*smoothstep(.38,.82,shimmer)*exp(-abs(edge-ripples)*.83);
        base*=.59+.41*detail;
        spec=.15*detail;
    } else {
        if(m==1) base*=.55;
        if(m==2) {base*=.81;spec=.32;}
        if(m==4) {base*=.17;spec=.22;}
        if(m==5) emission=vec3(1.7,.84,.3);
        if(m==6) emission=vec3(.75,1.3,1.8);
        if(m==7) emission=vec3(2.,.04,.01);
        if(m==8) emission=vec3(.02,1.3,.42);
        if(m==9) emission=vec3(1.4,.48,.015);
        if(m>=5 && m<=9) base*=.09;
        if(m==10 || m==12) {base=vec3(.042,.095,.134);spec=.63;}
        if(m==11) emission=vec3(.75,.43,.19);
        if(m==15) emission=base*2.2;
        if(deck) {
            Surface ground;
            terrain(ground,p,arena,stains,grain,N);
            roads(ground,p,arena,stains,detail,grain);
            settle(ground,p,stains,grain);
            base=ground.albedo;
            film=ground.wet;
            vec2 slope=ground.slope*(1.-film*.96);
            N=normalize(N-vec3(slope.x,0.,slope.y));
            spec=mix(.068,.58,film);
            gloss=mix(14.+38.*(1.-ground.rough),148.,film);
            markings(base,emission,ao,N,false);
        }
        if(!deck) base*=.85+.29*stains+.097*grain;
        if(params.x==0. && (m==13 || m==14)) masonry(m,abs(localNormal),base,N);
        if(params.x==0. && m<=3) {
            vec3 face=abs(localNormal);
            vec2 faceUV=face.y>.65?localPos.xz:face.z>face.x?localPos.xy:localPos.zy;
            float wear=noise(faceUV*.34);
            float pits=noise(faceUV*1.32);
            base*=.86+.25*wear+.11*(pits-.5);
            float stone=m==0 && arena==1?1.:0.;
            if(stone>0.) {
                float bedding=world.y*2.7+wear*.75+noise(p*.08);
                base*=.91+.085*cos(bedding)+.048*sin(2.*bedding)+.16*pits;
            }
            N=bump(N,(wear*.07+pits*.031)*(m==0?1.4:.49));
        }
        if(params.x==3. && abs(params.w)>.5 && m<=3) {
            vec3 paint=base;
            float coating=cladding(localPos,normalize(localNormal),m,detail,base,spec,gloss);
            N=bump(N,coating);
            if(params.w>1.5) base=mix(base,paint,.4);
        }
        if(params.x==5. && m==3 && tint.r>.5) {
            spec=.97; gloss=56.;
            emission+=.15*base;
        }
    }
    if(params.x==3. && params.w<0.) {
        // Powered-down buildings retain some paint, with cold windows and unlit lamps.
        if(dot(emission,emission)>.001) base=vec3(.023,.037,.053);
        emission=vec3(0.);
        base=.55*mix(base,vec3(dot(base,vec3(.21,.72,.07))),.42);
    }
    // The fractional part carries hull damage. Keep the integer paint mode.
    if((params.x==1. || params.x==3.) && params.w>0. && fract(params.w)>0.) {
        float damage=2.5*fract(params.w);
        vec2 uv=localPos.xz+localPos.y*vec2(.57,.84);
        float gouge=noise(uv*.54);
        float grit=noise(uv*2.35);
        float soot=smoothstep(.61-.32*damage,.84-.24*damage,.78*gouge+.22*grit);
        float chips=smoothstep(.73,.88,grit)*soot;
        base=mix(base,vec3(.014,.012,.013),.90*soot);
        base=mix(base,vec3(.36,.34,.29),chips*.61);
        emission*=1.-.79*soot;
        spec*=1.-.82*soot+.78*chips;
    }
#ifdef TC_SURFACE
    // Record the actual material normal for reflections, and the geometric
    // normal for contact shadows. Unexplored terrain needs no rays.
    int flags=1;
    if(!sea && m!=254 && params.x!=7.) flags|=2;
    if(mech) flags|=4;
    if(!deck && !sea && m!=254 && spec>.095) flags|=8;
    if(m==254 && n.w>0.) flags|=8|16;
    if(film>.001) flags|=8|32;
    if(params.x==7.) flags=0;
    color=vec4(world,float(flags));
    surfaceNormals=vec4(encode(geometric),encode(N));
    return;
#endif
    float light=lightSample(geometric);
    float lambert=max(0.,dot(N,L));
    float shine=pow(max(0.,dot(N,normalize(L+V))),gloss)*spec;
    float edge=pow(1.-clamp(dot(N,V),0.,1.),4.);
    // Hemisphere lighting picks up cool skylight and a smaller warm bounce
    // from the local soil. Keep the shadow bias on the unperturbed surface.
    bool cold=arena==2 || arena==4;
    vec3 bounce=arena==5 || arena==1?vec3(.271,.174,.098):
                arena==3?vec3(.108,.149,.063):vec3(.136,.134,.152);
    vec3 sky=mix(bounce,cold?vec3(.358,.458,.637):vec3(.326,.412,.527),
                 clamp(N.y*.62+.48,0.,1.));
    vec3 direct=cold?vec3(1.09,1.05,.966):vec3(1.32,1.088,.818);
    // Project the wind-driven cloud map along the sun vector. Broad soft
    // bands cross roofs, roads and water together, with small sunbreaks
    // travelling through the shadow of a slower, higher layer.
    float irradiance=1.;
    if(scene.weather.x>.001) {
        vec2 ray=p-world.y*L.xz/max(.1,L.y);
        vec2 air=ray-scene.front.xy;
        float veil=.58*noise(air*.0091)+.26*noise((air+.39*scene.front.xy)*.018)+
                   .16*noise(air*.036-.17*scene.front.xy);
        float cloud=smoothstep(.525,.737,veil+.495*(scene.weather.x-.25));
        float sunbreak=1.-smoothstep(.20,.42,veil);
        irradiance=mix(1.11,.34,cloud)+.31*sunbreak*scene.weather.y;
        sky*=mix(vec3(1.,1.,1.),vec3(.895,.969,1.08),cloud);
        direct=mix(direct,vec3(1.08,1.11,1.19),.66*cloud);
        // Accumulation on roofs and exposed machinery follows up-facing
        // geometry. Leave team paint legible and avoid covering the water.
        if(!deck && !sea && m!=254 && params.x!=7. && params.x!=5. && scene.weather.z>.04) {
            float flake=smoothstep(.09,.92,scene.weather.z+.59*(stains-.51));
            float cap=flake*smoothstep(.71,.985,geometric.y);
            cap*=params.x==0.?.73:.45;
            base=mix(base,vec3(.665,.771,.87)*(.91+.18*stains),cap);
            spec*=1.-.69*cap;
        }
    }
#ifdef TC_RAYS
    if(!sea && m!=254 && params.x!=7.) {
        float access=skyAccess(world+.047*geometric,geometric,mech?2.45:5.7);
        sky*=access;
        ao*=mix(.71,1.,access);
    }
#endif
    vec3 result=(sky*base+direct*(lambert*base+shine)*light*irradiance)*ao+emission;
    // A broad skylight brings out bevels in shadow on coated surfaces.
    if(mech || params.x==3. || m==10 || m==12) {
        float rim=pow(1.-clamp(dot(N,V),0.,1.),3.);
        vec3 reflected=reflect(-V,N);
        float skyBand=smoothstep(-.2,.72,reflected.y);
        result+=vec3(.31,.53,.73)*(.14+.8*rim)*spec*skyBand*ao;
    }
    if(film>.001) {
        vec3 skyFilm=mix(vec3(.116,.188,.259),vec3(.24,.35,.459),clamp(irradiance,0.,1.));
        vec3 image=poolColor(vec2(N.x,N.z)*1.14,skyFilm);
#ifdef TC_RAYS
#ifdef TC_METAL
        image=filteredReflection(skyFilm,wetFilm,geometric);
#else
        image=tracedReflection(world+.044*geometric,reflect(-V,N),skyFilm);
#endif
#else
        image=mix(image,skyFilm,smoothstep(.06,.48,world.y));
#endif
        float fresnel=pow(1.-max(0.,dot(N,V)),3.);
        result=mix(result,image*(.58+.42*light)*ao+emission,film*(.29+.48*fresnel));
    }
    if(!deck && !sea && m!=254 && spec>.095) {
        vec3 R=reflect(-V,N);
        float horizon=smoothstep(-.21,.38,R.y);
        vec3 env=mix(bounce*.68,vec3(.49,.666,.866),horizon);
        float fresnel=pow(1.-clamp(dot(N,V),0.,1.),4.);
#ifdef TC_RAYS
        if(dot(R,geometric)>.025)
#ifdef TC_METAL
            env=filteredReflection(env,polishedMetal,geometric);
#else
            env=tracedReflection(world+geometric*.032,R,env);
#endif
        result+=env*spec*(.145+.68*fresnel)*ao*(.65+.35*light);
#else
        result+=env*spec*(.09+.61*fresnel)*ao*(.49+.51*light);
#endif
    }
    if(mech) result+=vec3(.26,.39,.5)*edge*.26;
    if(params.x==3.) result+=max(0.,params.y)*vec3(.51,.16,.07);
    if(params.x==4.) {
        vec3 c=params.y>.5?vec3(.03,1.,.51):vec3(1.,.075,.03);
        result=mix(result*.55,c,.33+.17*sin(world.y*7.)+.31*edge);
    }
    if(!mech && !sea) {
        float border=max(abs(p.x),abs(p.y));
        result=mix(result,result*vec3(.50,.61,.68)+vec3(.009,.021,.036),
                   smoothstep(scene.grid.x-1.,scene.grid.x+28.,border));
    }
    // Let the background geometry disappear into the same horizon on
    // ultrawide displays and at the corners of the battlefield.
    float horizon=smoothstep(scene.grid.x+45.,scene.grid.x+534.,max(abs(p.x),abs(p.y)));
    result=mix(result,vec3(.014,.034,.052),params.x==7.?1.:horizon);
    vec2 screen=gl_FragCoord.xy/scene.viewport.xy-.5;
    result*=1.-.48*dot(screen,screen);
    // Gentle highlight roll-off with a blue-black toe.
    result=max(vec3(.002),result-.008);
    result=result*(1.39+.22*result)/(1.+.87*result);
    vec3 display=pow(result,vec3(.47));
    // Keep stale terrain readable, then close the unexplored edge entirely.
    float fog=fogAt(.5+p/(2.*scene.grid.x));
    float grey=dot(display,vec3(.24,.65,.11));
    vec3 memory=mix(display,vec3(grey),.60)*vec3(.36,.44,.55)+vec3(.018,.035,.042);
    display=mix(display,memory,smoothstep(.0,.64,fog));
    vec3 shroud=vec3(.022,.055,.083)+vec3(.016,.029,.035)*noise(p*.048);
    color=vec4(mix(display,shroud,smoothstep(.64,.99,fog)),1);
}
