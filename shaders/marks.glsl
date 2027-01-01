float polarAngle(vec2 p) {
    if(p.y==0.) return sign(p.x)*1.57079633;
    return ATAN2(p.x,p.y);
}
vec3 teamLight(float owner) {
    return owner<-.5?vec3(1.,.42,.045):scene.paint[int(clamp(owner,0.,7.))].lamp.rgb;
}

// The apron is ground projected. Its center is the simulation's unloading
// point and both sides stay clear for the harvesting unit's drive train.
void apron(vec2 off,float owner,inout vec3 base,inout vec3 glow) {
    vec2 q=abs(off);
    if(q.x>5.56 || q.y>5.5) return;
    float groove=abs(fract(off.y*.7)-.5);
    float hatch=smoothstep(.46,.52,fract(.59*(off.y-q.x)));
    float guide=abs(fract((off.y-.48*q.x)/2.69)-.5);
    float pulse=.55+.45*cos(2.36*off.y+4.*scene.eye.w);
    vec3 plate=mix(vec3(.045,.050,.056),vec3(.105,.110,.115),smoothstep(.02,.13,groove));
    if(q.x>4.17) plate=mix(vec3(.022,.024,.027),vec3(.52,.29,.025),hatch);
    else if(q.x<2.82 && q.y<4.2) {
        float arrows=1.-smoothstep(.102,.156,guide);
        plate=mix(plate,vec3(.46,.28,.05),arrows);
        glow+=vec3(1.25,.60,.06)*(pulse*arrows*.55);
    }
    glow+=teamLight(owner)*(band(q.x-3.85,.082)*(.7+1.1*pulse));
    base=plate*(.78+.35*noise(off*1.58));
}
// Wake marks carry a heading in radians. A +12 bias tags the twin curtains
// of spray from a hover drive, outside the range of wrapped hull headings.
float wake(vec2 off,float heading,inout vec2 slope) {
    bool hover=heading>6.;
    float angle=heading-(hover?12.0f:0.0f);
    vec2 side=vec2(cos(angle),sin(angle));
    float x=abs(dot(off,side)), z=dot(off,vec2(-side.y,side.x));
    if(z< -5. || z>20. || x>11.) return 0.;
    float froth=noise(vec2(1.7*x,z*.56-scene.eye.w*3.1)+V2(noise(spot.xz*1.72)));
    float v=x-(hover?3.9f+.3*z:3.3f+.39*z)-(1.+.04*z)*(froth-.5);
    float bow=(band(v,.29)+.46*band(v+.86,.15))*
              smoothstep(-5.,-1.,z)*(1.-smoothstep(3.,16.,z));
    float prop=abs(x-(hover?3.23f:1.55f));
    float churn=(1.-smoothstep(.15,.55+.13*max(0.,z),prop))*
                smoothstep(hover?-3.0f:3.0f,5.,z)*(1.-smoothstep(6.,20.,z));
    float swell=sin(v*4.3)*exp(-abs(v)*.75)*smoothstep(-5.,0.,z)*(1.-smoothstep(8.,20.,z));
    slope+=.18*swell*(side*sign(dot(off,side))-.38*vec2(-side.y,side.x));
    return (bow+churn)*(.066+1.23*froth*froth)+.15*max(0.,swell);
}
struct Decal {
    vec3 albedo;
    vec3 glow;    // painted light, independent of the surface below
    vec3 pool;    // light falling on the surface
    vec2 slope;
    float ao;
    float foam;
    float char_;  // soot on the surface, which is matt and dry
};
// Contact shadows, craters, tracks, wakes and orders are binned per tile.
void markings(inout Decal s,vec2 p,bool wet) {
    float px=footing;
    int count=int(scene.grid.z);
    int column=int(clamp((p.x+scene.grid.x)/scene.grid.y,0.,scene.grid.z-1.));
    int row=int(clamp((p.y+scene.grid.x)/scene.grid.y,0.,scene.grid.z-1.));
    LOOP for(int k=0;k<5;k++) {
        vec4 flag=scene.relays[k];
        float d=length(p-flag.xy);
        if(flag.w>0. && d<flag.w+2.) {
            vec3 hue=teamLight(flag.z);
            s.glow+=hue*(1.35*band(d-flag.w,.095+px*.26)+.45*band(d-flag.w+.54,.035)
                +.05*(1.-smoothstep(0.,flag.w,d))+.8*band(d-2.6,.07));
            s.ao*=.52+.48*smoothstep(0.,5.,d);
        }
    }
    float track=0., blood=0.;
    vec2 rut=V2(0.);
    int first=int(mark[row*count+column].x), last=int(mark[row*count+column].y);
    LOOP for(int i=first;i<last;i++) {
        vec4 v=mark[i];
        vec2 off=p-v.xy;
        if(v.z== -86.) {
            if(wet) {
                float r=length(off);
                float delta=r-1.-13.*v.w;
                float envelope=exp(-abs(delta)*.64)*(1.-v.w);
                s.slope+=off/max(.1,r)*(.32*sin(delta*3.8)*envelope);
                s.foam+=.87*envelope*band(delta,.47);
            }
            continue;
        }
        if(v.z== -85.) {
            bool tower=v.w>400.;
            float reach=tower?55.0f:21.0f;
            float yaw=v.w-reach*10.;
            vec2 dir=vec2(sin(yaw),-cos(yaw));
            float axial=dot(off,dir);
            if(axial>0. && axial<reach) {
                float across=abs(dot(off,vec2(dir.y,-dir.x)));
                float width=(tower?2.5f:1.75f)+axial*(tower?.16f:.23f);
                float fade=1.-smoothstep(.42*reach,reach,axial);
                float start=tower?11.0f:2.6f;
                fade*=smoothstep(start,start*1.6,axial);
                float edge=1.-smoothstep(.25*width,width,across);
                s.pool+=(tower?vec3(1.10,1.48,1.78):vec3(1.82,1.58,1.07))*(fade*edge);
            }
            continue;
        }
        if(v.z< -100.) {
            if(wet) continue;
            if(v.z< -400.) {
                // Spoil of a mineral field, golden or dark blue, around the
                // outcrops and trampled between them.
                float radius=-400.-v.z;
                float r=length(off)/radius;
                if(r<1.4) {
                    bool gems=v.w>1.5;
                    float left=gems?v.w-2.:v.w;
                    float fine=noise(p*2.3);
                    float edge=r+.70*(noise(p*.37)-.5)+.34*(noise(p*1.1)-.5);
                    float cover=(1.-smoothstep(.40,1.02,edge))*smoothstep(0.,.35,left);
                    vec3 spoil=gems?vec3(.050,.058,.110):vec3(.185,.108,.036);
                    spoil*=.40+1.15*fine;
                    s.albedo=mix(s.albedo,spoil,.74*cover);
                    s.char_=max(s.char_,.7*cover);
                    s.ao*=1.-.20*cover;
                }
            } else if(v.z< -300.) {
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
                vec2 joint=abs(fract((off+V2(1.57))/3.14)-V2(.5));
                float seam=1.-smoothstep(.009,.058,min(joint.x,joint.y));
                float border=1.-smoothstep(.34,1.15,abs(d+.35));
                vec3 cement=vec3(.195,.183,.165)*((.54+.68*grain)*(.52+.70*wear)*(1.-.52*seam));
                s.albedo=mix(s.albedo,cement,slab*(.4+.43*wear));
                s.albedo*=1.-.61*border;
                s.ao*=1.-.22*border;
            } else {
                // Raised, fractured lip and an inward-facing crater bowl.
                float radius=-100.-v.z;
                vec2 q=off/radius;
                float r=length(q);
                if(r>1.62) continue;
                float dust=noise(p*3.71);
                float rocks=noise(p*1.35);
                float rough=noise(p*.52);
                float d=r+.24*(rough-.5)+.14*(rocks-.5)+.07*(dust-.5);
                float rays=noise(vec2(3.3*polarAngle(off)+v.x,1.7));
                float halo=1.-smoothstep(.50,1.02+.55*rays,d);
                float pit=1.-smoothstep(.30,.74,d);
                float lip=1.-smoothstep(.02,.24,abs(d-.78));
                float chips=smoothstep(.55,.72,.47*rocks+.53*dust);
                vec3 soil=vec3(.034,.027,.022)*(.55+.60*dust+.50*rough);
                s.albedo=mix(s.albedo,soil,.74*halo*(1.-.35*lip));
                s.albedo=mix(s.albedo,soil*.55,.6*pit);
                s.albedo+=vec3(.105,.090,.074)*(lip*chips*(1.-pit));
                s.ao*=1.-.34*pit;
                s.char_=max(s.char_,halo);
                float slope=(.62*lip*sign(d-.78)-.80*smoothstep(.05,.40,r)*pit);
                s.slope+=q/max(.05,r)*slope+.30*(vec2(rocks,dust)-V2(.5))*halo;
            }
            continue;
        }
        if(v.z>=92. && v.w>7.) {
            if(wet) continue;
            vec2 code=v.zw-vec2(100.,0.);
            vec2 bins=floor(code/16.+V2(.5));
            vec2 stepXZ=code-16.*bins;
            float size=length(stepXZ);
            vec2 fwd=stepXZ/max(.001,size);
            float along=dot(off,fwd),side=dot(off,vec2(fwd.y,-fwd.x));
            if(abs(along)>size*.5+.52 || abs(side)>4.4) continue;
            float aa=max(.095,px*.62);
            if(bins.x>3.5) {
                float lane=abs(side-(bins.x<4.5?-2.625f:2.625f));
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
                vec2 q=abs(vec2(side,along))-vec2(boot?.28f:.89f,.5*size);
                float bevel=boot?.11f:.32f;
                float sole=max(max(q.x,q.y),.707*(q.x+q.y+bevel));
                stamp=1.-smoothstep(-aa,aa,sole);
                float gap=abs(along+.19*size);
                stamp*=.40+.60*smoothstep(.04*size,.04*size+aa,gap);
                if(!boot) stamp*=.81+.19*cos(8.9*along+2.*abs(side));
            } else {
                // The two parallel ruts follow the tire or crawler contact patches.
                bool tread=bins.x>.5;
                float lane=abs(side)-(tread?2.625f:3.23f);
                float width=tread?.86f:.61f;
                float ends=1.-smoothstep(size*.5-.09,size*.5+.29,abs(along));
                stamp=ends*(1.-smoothstep(width-aa,width+aa,abs(lane)));
                float cleat=cos(along*(tread?6.6f:8.7f)+abs(lane)*3.1);
                stamp*=tread?.81f+.19*cleat:.79f+.13*cleat+.08*cos(lane*13.);
                // Compressed ruts catch light on the far shoulder.
                float bank=smoothstep(.4*width,width,abs(lane))*(1.-smoothstep(width,width+.25+aa,abs(lane)));
                rut+=vec2(fwd.y,-fwd.x)*(sign(side)*sign(lane)*bank*ends*bins.y/31.);
            }
            track=max(track,stamp*bins.y/31.);
            continue;
        }
        if(v.z==0.) {
            // Zero-radius marks carry a wake heading, apron or lamplight.
            if(v.w>=100.) {
                bool cool=v.w>=200.;
                float radius=v.w-(cool?200.0f:100.0f);
                float lamp=max(0.,1.-length(off)/radius);
                s.pool+=(cool?vec3(.55,.92,1.30):vec3(1.45,.86,.34))*(1.15*lamp*lamp);
            } else if(v.w>=20.) apron(off,v.w-20.,s.albedo,s.glow);
            else if(wet) s.foam+=wake(off,v.w,s.slope);
            continue;
        }
        if(v.z<0.) {
            vec2 delta=abs(off)-vec2(-v.z,abs(v.w));
            float d=length(max(delta,V2(0.)));
            s.ao*=1.-.50*exp(-.51*d);
            if(v.w<0.) s.glow+=teamLight(0.)*(1.6*band(d-.52,.11+px*.45));
            continue;
        }
        float d=length(off);
        if(v.w<0.) {
            // Player color for normal range, amber for low power, red for an invalid site.
            vec3 hue=v.w < -2.5?vec3(1.,.42,.045):v.w < -1.5?vec3(1.,.085,.04):teamLight(0.);
            float rim=d-v.z;
            float ring=band(rim,.055+px*.83);
            s.albedo*=1.-.52*band(rim,.11+px*2.15);
            s.glow+=hue*(ring*1.9+.05*(1.-smoothstep(-2.,0.,rim)));
            continue;
        }
        s.ao*=1.-.62*exp(-2.*dot(off,off)/(v.z*v.z));
        if(v.w>0.) {
            float a=polarAngle(off);
            float rim=d-v.z;
            s.glow+=teamLight(v.w-1.)*(.16*exp(-2.*abs(rim))+2.1*band(rim,.07+.35*px)
                +1.2*band(rim-.52,.095)*step(.89,cos(4.*a)));
            s.albedo*=1.-.57*band(rim,.27+px*.7);
        }
    }
    if(track>0.) {
        float pressure=.50+.25*noise(p*1.63);
        s.albedo*=1.-pressure*track;
        s.ao*=1.-.14*track;
        s.slope+=rut*.57;
    }
    if(blood>0.) {
        vec3 pigment=mix(vec3(.030,.003,.004),vec3(.115,.008,.006),noise(p*2.57));
        s.albedo=mix(s.albedo,pigment,blood*.94);
        s.ao*=1.-.12*blood;
    }
    if(scene.viewport.w>0. && px<.9) {
        vec2 cell=abs(fract(p/scene.viewport.w)-V2(.5));
        float edge=min(cell.x,cell.y)*scene.viewport.w;
        s.glow+=vec3(.12,.22,.26)*(band(edge,.045)*(1.-smoothstep(.3,.9,px)));
    }
}
