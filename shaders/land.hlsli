float3 relief(float2 p) {
    float2 g=floor(p),f=frac(p);
    float2 u=f*f*(3.-2.*f),du=6.*f*(1.-f);
    float a=hash(g),b=hash(g+float2(1,0)),c=hash(g+float2(0,1)),d=hash(g+1.);
    float k=a-b-c+d;
    return float3(a+(b-a)*u.x+(c-a)*u.y+k*u.x*u.y,
                du*(float2(b-a,c-a)+k*u.yx));
}

struct Surface {
    float3 albedo;
    float2 slope;
    float wet;
    float rough;
    float paved;
};

// Water collects first where the slab or road crown is low. Lowering the
// water line shrinks each individual pool before the damp film dries.
void settle(inout Surface s,float2 p,float stains,float grit) {
    float depth=weather.z, wetness=weather.w;
    float paved=s.paved;
    if(wetness>.001) {
        float basin=.53*gritNoise(p*.089)+.24*gritNoise(p*.342)+.23*stains+.052*grit;
        float waterLine=.925-.42*wetness;
        float pool=smoothstep(waterLine-.021,waterLine+.024,basin);
        float fill=pool*wetness*(.38+.61*paved);
        float damp=wetness*(.36+.44*paved+.19*pool);
        s.albedo*=1.-.39*damp;
        s.wet=max(s.wet,damp*.37+fill*.65);
        s.rough*=1.-.49*damp;
        // A short expanding capillary wave breaks up each sky reflection.
        if(front.z>.02 && pool>.01) {
            float2 tile=floor(p*.57);
            float2 q=frac(p*.57)-float2(.5,.5);
            float age=frac(eye.w*2.35+hash(tile));
            float rim=length(q)-age*.46;
            float wave=(1.-smoothstep(.012,.065,abs(rim)))*(1.-age);
            s.slope+=q*wave*pool*front.z*.86;
        }
    }
    if(depth>.001) {
        float3 drift=relief(.152*p+stains*.31);
        float layer=depth+.55*(drift.x-.5)+.46*(stains-.5)+.16*grit;
        // Thin powder on the tarmac leaves markings visible. Deeper drifts
        // linger on soft ground after the road has thawed.
        float cover=smoothstep(.04,.77,layer-.31*paved)*smoothstep(0.,.26,depth);
        cover*=1.-.24*paved;
        float3 snow=lerp(float3(.48,.62,.75),float3(.86,.917,.955),.35*drift.x+.65*stains);
        s.albedo=lerp(s.albedo,snow*(.95+.19*grit),cover);
        s.slope=lerp(s.slope,drift.yz*.128,cover);
        s.wet*=1.-.95*cover;
        s.rough=lerp(s.rough,.82,cover);
    }
}


// Slab seams are deepened on the unlit edge. Concrete spalls and grit fade
// into the damp patches, leaving a smooth film over the lowest surfaces.
void hardstand(inout Surface s,float2 p,float3 fine,float chips,float mottling,bool pier) {
    s.paved=0.;
    float2 uv=(p+.15)/7.5;
    float slab=hash(floor(uv));
    float2 joint=(frac(uv+.5)-.5)*7.5;
    float seam=abs(joint.x)<abs(joint.y)?joint.x:joint.y;
    float2 axis=abs(joint.x)<abs(joint.y)?float2(1,0):float2(0,1);
    // A diagonal seam can be narrower than a scene pixel in Lite.
    // Integrate over its projected footprint and preserve ink coverage.
    float pixel=max(.01,metresPerPixel);
    float width=.086+.78*pixel;
    float chipped=(1.-smoothstep(.008,width+.13*chips,abs(seam)))*min(1.,.207/width);
    float lip=(1.-smoothstep(.08,.30+width,abs(seam)))*min(1.,.46/(.30+width));
    float grade=.32*mottling+.29*gritNoise(p*.107)+.19*fine.x+.2*gritNoise(p*.023);
    float age=smoothstep(.35,.76,grade+.18*lip);
    s.albedo=pier?float3(.238,.273,.295):float3(.21,.245,.224);
    s.albedo=lerp(s.albedo,float3(.139,.099,.063),.38*age);
    s.albedo*=.81+.24*slab+.55*(grade-.48)-.32*chipped+.06*lip;
    // Large stains follow yard drainage and break the repeating slab grid.
    float dirty=smoothstep(.57,.74,.34*gritNoise(p*.019)+.31*mottling+.35*fine.x);
    s.albedo*=1.-.33*dirty;
    s.slope+=axis*(.24*clamp(seam/(.67*pixel),-1.,1.)*lip);
    // Stagger the fracture mask so a crack cannot continue through each slab.
    float3 fault=relief(.285*p+fine.x*.065);
    float fracture=(1.-smoothstep(.006,.035+width*.22,abs(fault.x-.53)))
                    *smoothstep(.57,.74,grade+.13*slab);
    s.albedo*=1.-fracture*.49;
    s.slope+=fracture*fault.yz*.4;
    float pools=grade-.08*slab+.12*gritNoise(p*.28);
    s.wet=smoothstep(.593,.65,pools)*.21;
    s.rough=.66;
}

void terrain(inout Surface s,float2 p,int arena,float cloud,float grit,float3 geometry,float altitude) {
    float px=metresPerPixel;
    float sharp=1.-smoothstep(.22,.62,px);
    const float2x2 windAxis=float2x2(.8,.6,-.6,.8);
    float2 uv=mul(windAxis,p);
    float3 wide=relief(uv*.053);
    float3 grain=relief(p*.51+wide.x*.47);
    float3 fine=relief(uv*1.35+grain.x*.29);
    float ridges=abs(2.*grain.x-1.);
    float mottling=.52*wide.x+.29*cloud+.19*grain.x;
    float chips=smoothstep(.56,.88,fine.x+.19*(grain.x-.5))*sharp;
    float grad=1.-geometry.y;
    s.slope=float2(0.,0.);
    s.wet=0.;
    s.rough=.81;
    s.paved=0.;
    if(arena==0 || arena==4) {
        hardstand(s,p,grain,chips,mottling,arena==0);
        if(arena==4) {
            float turf=smoothstep(.04,1.08,altitude+.37*grain.x);
            s.albedo=lerp(s.albedo,lerp(float3(.067,.119,.076),float3(.253,.31,.123),mottling),turf);
            s.slope+=turf*(.22*grain.yz+.15*wide.yz);
        }
        s.slope+=.032*grain.yz;
    } else if(arena==2) {
        // Polar drifts, hard blue wind crust and freshly deposited snow.
        float2 stretch=float2(.047,.62);
        float3 drift=relief(uv*stretch+wide.x*2.+grain.x*.23);
        float trough=1.-smoothstep(.19,.62,drift.x+.19*(cloud-.42));
        float crust=smoothstep(.52,.81,mottling+trough*.13);
        s.albedo=lerp(float3(.53,.641,.715),float3(.164,.251,.315),crust);
        s.albedo*=1.02-.21*trough+.23*(cloud-.5);
        s.slope=mul((drift.yz*float2(.012,.153)+.13*wide.yz),windAxis);
        s.rough=.75-.41*crust;
        s.wet=.22*crust;
    } else if(arena==3) {
        // Patchy canopy cover, exposed root soil and dried litter on the hills.
        float root=smoothstep(.52,.76,.62*mottling+.13*grain.x+.25*gritNoise(p*.013)+grad*.63);
        float shade=smoothstep(.29,.71,wide.x+.37*(grain.x-.5));
        float3 greens=lerp(float3(.039,.108,.052),float3(.142,.243,.054),shade);
        float3 dirt=lerp(float3(.133,.086,.051),float3(.271,.176,.071),grain.x);
        s.albedo=lerp(greens,dirt,root)*(.91+.61*(grain.x-.45));
        s.albedo*=lerp(float3(.82,.93,.91),float3(1.37,1.21,.93),smoothstep(.2,.8,gritNoise(p*.025)));
        s.albedo=lerp(s.albedo,s.albedo*s.albedo*3.+float3(.123,.101,.027),chips*.38);
        s.slope=.245*grain.yz+mul(.18*wide.yz,windAxis);
    } else if(arena==5) {
        // A windward face carries close parallel ripples. The lee side is
        // softer, with darker iron sand in the troughs.
        float w=dot(p,float2(.64,2.38))+wide.x*7.+grain.x*.35;
        float wave=sin(w)+.26*sin(w*2.+.9);
        float exposed=smoothstep(.21,.74,mottling+geometry.z*.55);
        s.albedo=lerp(float3(.49,.251,.089),float3(.872,.622,.302),mottling);
        s.albedo*=.92+.19*exposed+.078*wave*exposed+.27*(cloud-.5);
        s.slope=float2(.24,.91)*(.156*cos(w)*exposed)+.057*grain.yz;
        s.rough=.86;
    } else {
        // Sedimentary sandstone. The ridges and eroded fragments share
        // the same height field, keeping strata continuous along the road.
        float3 strata=relief(uv*float2(.093,.25)+wide.x*1.76+grain.x*.24);
        float level=strata.x+.36*wide.x+.096*grain.x;
        float striation=abs(frac(level*2.7)-.5);
        float shelf=smoothstep(.33,.51,striation);
        float rock=smoothstep(.29,.71,mottling+.1*grain.x);
        s.albedo=lerp(float3(.266,.102,.049),float3(.606,.316,.145),rock);
        s.albedo*=1.-shelf*.21+.21*(grain.x-.5);
        s.slope=mul((strata.yz*float2(.14,.28)*(.37+.85*shelf)),windAxis)+.13*grain.yz;
    }
    s.slope+=mul(fine.yz,windAxis)*(.09+.18*chips)*sharp;
    s.albedo*=1.+.112*(fine.x-.5)*sharp+.096*grit-.16*chips-.06*ridges;
}
// Keep hard road edges in sync with surfaceAt. Shallow roadside aggregate,
// worn tarmac and muddy ruts soften the boundary without hiding the lanes.
void roads(inout Surface s,float2 p,int arena,float cloud,float detail,float grit) {
    float a=float(arena);
    float2 span=float2(200.,160.);
    float2 axis=p-float2(13.,9.)*a;
    float2 offset=frac((axis+.5*span)/span)*span-.5*span;
    if(abs(p.y)>400.) offset.y=p.y-(sign(p.y)*460.+13.);
    bool vertical=abs(offset.x)<abs(offset.y);
    float along=vertical?axis.y:axis.x;
    float x=vertical?offset.x:offset.y;
    float across=abs(x),crossing=max(abs(offset.x),abs(offset.y));
    float wet=sin(.051*p.x+.033*p.y+2.*a)+.65*cos(.063*p.y-.024*p.x+a)+.36*sin(.119*p.x+.105*p.y);
    wet+=1.12*weather.w;
    float mud=smoothstep(.84,1.31,wet+.56*(cloud-.5));
    float edge=across+.63*(cloud-.5)+.19*grit;
    if(arena!=0) edge+=.44*(gritNoise(p*.78)-.5);
    float road=1.-smoothstep(8.43,9.56,edge);
    s.paved=road;
    if(mud>0. && road<1.) {
        float3 gritBed=relief(p*.59);
        float3 poolBed=relief(.23*p+gritBed.x*.25);
        float soil=.67*poolBed.x+.33*gritBed.x;
        float pool=smoothstep(.53,.67,soil+.15*(wet-1.08));
        float3 clay=arena==2?float3(.276,.341,.394):arena==3?float3(.084,.048,.022):
                  arena==1 || arena==5?float3(.214,.089,.034):float3(.124,.081,.052);
        clay*=.47+.79*soil+.32*grit;
        float3 liquid=arena==2?float3(.059,.133,.16):float3(.032,.038,.033);
        s.albedo=lerp(s.albedo,lerp(clay,liquid,pool*.79),mud*(.89+.11*gritBed.x));
        s.slope=lerp(s.slope,.31*gritBed.yz+.29*poolBed.yz,mud);
        s.wet=lerp(s.wet,.16+.83*pool,mud);
        s.rough=lerp(s.rough,.52,mud);
    }
    if(edge>11.8) return;
    float3 aggregate=relief(float2(x*.86,along*.33));
    float2 acrossAxis=vertical?float2(1,0):float2(0,1);
    float shoulder=smoothstep(7.5,9.,edge);
    float loose=1.-smoothstep(8.8,11.8,edge+aggregate.x-.5);
    float track=abs(abs(across-4.25)-1.68);
    float clean=smoothstep(.17,.62,cloud+.21*grit);
    float paint=detail*(.39+.48*clean)*smoothstep(9.,10.8,crossing);
    float stripe=band(across-8.12,.086);
    float dash=band(across,.11)*(1.-smoothstep(.20,.25,abs(frac(along*.115)-.5)));
    float3 tar=float3(.061,.07,.081)*(.76+.41*cloud+.26*grit+.29*shoulder+.31*(aggregate.x-.5));
    float worn=1.-smoothstep(.17,1.15,track+aggregate.x*.16);
    tar*=1.-.34*worn;
    // Pairs of black tire arcs at the junctions.
    float2 arc=abs(offset)-float2(16.,16.);
    float bend=abs(abs(length(arc)-12.)-1.46);
    float skid=(1.-smoothstep(.12,.67,bend))*(1.-smoothstep(12.,17.,crossing));
    tar*=1.-.41*skid*(.41+.76*cloud);
    tar+=paint*(float3(.74,.49,.106)*stripe+float3(.54,.56,.52)*dash);
    s.albedo=lerp(s.albedo,s.albedo*.58+float3(.042,.036,.027),loose);
    // Pedestrian crossings and scored curb stones survive in the urban
    // sectors. Pavement markings wear away in larger, connected patches.
    bool district=arena==0 || arena==2 || arena==4;
    if(district) {
        float gap=max(abs(offset.x),abs(offset.y));
        float crossingFade=smoothstep(.22,.62,.48*cloud+.52*gritNoise(p*.34));
        float footprint=.32*metresPerPixel+.022;
        float zebra=(1.-smoothstep(1.37,1.58,abs(gap-12.5)))*
                    (1.-smoothstep(.234-footprint,.234+footprint,abs(frac(x*.7)-.5)));
        float rimLine=band(gap-15.,.19)*step(0.,x*sign(vertical?offset.y:-offset.x));
        tar+=float3(.39,.374,.314)*(zebra+rimLine)*crossingFade*detail;
        float curb=band(across-9.62,.36)*smoothstep(9.,10.4,crossing);
        float joint=1.-smoothstep(.075,.12,abs(frac(along*.25)-.5));
        s.albedo=lerp(s.albedo,float3(.185,.183,.16)*(.94+.23*cloud-.49*joint),curb*.88);
        s.slope+=acrossAxis*(.21*curb*sign(x));
    }
    s.albedo=lerp(s.albedo,tar,road);
    s.slope=lerp(s.slope,acrossAxis*(.065*aggregate.y-.27*sign(x)*shoulder),road);
    s.wet=lerp(s.wet,.024+.06*worn+.10*smoothstep(.51,.68,cloud),road);
    s.rough=lerp(s.rough,.66-.21*worn,road);
}

// The apron is ground projected. Its center is the simulation's unloading
// point and both sides stay clear for the harvesting unit's drive train.
void apron(float2 off,float owner,inout float3 base,inout float3 glow) {
    float2 q=abs(off);
    if(q.x>5.56 || q.y>5.5) return;
    float groove=abs(frac(off.y*.7)-.5);
    float hatch=step(.49,frac(.59*(off.y-q.x)));
    float guide=abs(frac((off.y-.48*q.x)/2.69)-.5);
    float pulse=.55+.45*cos(2.36*off.y+4.*eye.w);
    float3 floorPaint=lerp(float3(.075,.098,.112),float3(.166,.19,.205),smoothstep(.02,.13,groove));
    if(q.x>4.17) floorPaint=lerp(float3(.026,.034,.045),float3(.95,.5,.031),hatch);
    else if(q.x<2.82 && q.y<4.2) {
        float arrows=1.-smoothstep(.102,.156,guide);
        floorPaint=lerp(floorPaint,float3(.98,.64,.105),arrows);
        glow+=float3(.83,.45,.05)*pulse*arrows*.72;
    }
    glow+=team(owner)*band(q.x-3.85,.082)*(.68+.75*pulse);
    base=floorPaint*(.81+.24*gritNoise(off*1.58));
}
// Wake marks carry a heading in radians. A +12 bias tags the twin curtains
// of spray from a hover drive, outside the range of wrapped hull headings.
float wake(float2 off,float heading) {
    bool hover=heading>6.;
    float angle=heading-(hover?12.:0.);
    float2 side=float2(cos(angle),sin(angle));
    float x=abs(dot(off,side)), z=dot(off,float2(-side.y,side.x));
    if(z< -5. || z>20. || x>11.) return 0.;
    float froth=gritNoise(float2(1.7*x,z*.56-eye.w*3.1)+gritNoise(off*1.72));
    float v=x-(hover?3.9+.3*z:3.3+.39*z)-(1.+.04*z)*(froth-.5);
    float bow=(band(v,.29)+.46*band(v+.86,.15))*
              smoothstep(-5.,-1.,z)*(1.-smoothstep(3.,16.,z));
    float prop=abs(x-(hover?3.23:1.55));
    float churn=(1.-smoothstep(.15,.55+.13*max(0.,z),prop))*
                smoothstep(hover?-3.:3.,5.,z)*(1.-smoothstep(6.,20.,z));
    return (bow+churn)*(.066+1.23*froth*froth);
}
void markings(float2 p,inout float3 albedo, inout float3 glow, inout float ao, inout float3 normal, bool wet) {
    float px=metresPerPixel;
    int count=int(grid.z);
    int2 tile=clamp(int2((p+grid.x)/grid.y),0,count-1);
    int2 span=int2(mark[tile.y*count+tile.x].xy);
    for(int id=0;id<5;id++) {
        float4 flag=relays[id];
        if(flag.w==0.) continue;
        float d=distance(p,flag.xy);
        float3 hue=team(flag.z);
        glow+=hue*(band(d-flag.w,.095+px*.26)*.76+band(d-flag.w+.54,.035)*.30
            +.084*(1.-smoothstep(0.,flag.w,d))+.56*band(d-2.6,.07));
        ao*=.52+.48*smoothstep(0.,5.,d);
    }
    float track=0., blood=0.;
    [loop] for(int i=span.x;i<span.y;i++) {
        float4 v=mark[i];
        float2 off=p-v.xy;
        if(v.z< -100.) {
            if(wet) continue;
            if(v.z< -300.) {
                // Dark pool under a fallen soldier. Irregular capillaries
                // run a little farther than the central stain.
                float radius=-300.-v.z;
                float r=length(off*float2(.91,1.08))/radius;
                if(r<1.46) {
                    float edge=r+.45*(gritNoise(p*2.7)-.5)+.28*(gritNoise(p*.95)-.5);
                    float stain=1.-smoothstep(.72,.99,edge);
                    stain+=.56*step(.79,gritNoise(p*4.4))*(1.-smoothstep(1.,1.45,r));
                    blood=max(blood,min(1.,stain)*v.w);
                }
            } else if(v.z< -200.) {
                // The old slab is broken at the seams. Exposed concrete and
                // the dark perimeter survive under subsequent construction.
                float2 wall=abs(off)-float2(-200.-v.z,v.w);
                float d=max(wall.x,wall.y);
                if(d>1.55) continue;
                float grain=gritNoise(p*2.87);
                float wear=gritNoise(p*.46);
                d+=.49*(grain-.5)+.77*(wear-.5);
                float slab=1.-smoothstep(-.24,.42,d);
                float2 joint=abs(frac((off+1.57)/3.14)-.5);
                float seam=1.-smoothstep(.009,.058,min(joint.x,joint.y));
                float border=1.-smoothstep(.34,1.15,abs(d+.35));
                float3 cement=float3(.195,.183,.16)*(.54+.68*grain)*(.52+.70*wear);
                cement*=1.-.52*seam;
                albedo=lerp(albedo,cement,slab*(.4+.43*wear));
                albedo*=1.-.61*border;
                ao*=1.-.22*border;
            } else {
                // Raised, fractured lip and an inward-facing crater bowl.
                float radius=-100.-v.z;
                float2 q=off/radius;
                float r=length(q);
                if(r>1.34) continue;
                float dust=gritNoise(p*3.71);
                float rocks=gritNoise(p*1.35);
                float rough=gritNoise(p*.52);
                float d=r+.215*(rough-.5)+.123*(rocks-.5)+.06*(dust-.5);
                float halo=1.-smoothstep(.46,1.17,d);
                float pit=1.-smoothstep(.36,.78,d);
                float lip=1.-smoothstep(.02,.23,abs(d-.74));
                float chips=smoothstep(.57,.74,.47*rocks+.53*dust);
                float3 soil=float3(.055,.041,.032)*(.49+.74*dust+.54*rough);
                albedo=lerp(albedo,soil,.62*halo+.33*pit);
                albedo+=float3(.19,.168,.135)*lip*(.22+.79*chips);
                albedo*=1.-.33*pit;
                ao*=1.-.37*pit;
                float slope=(.33*smoothstep(.63,.86,d)*lip-.61*pit)*smoothstep(.03,.46,r);
                float2 tilt=q/max(.01,r)*slope+.23*(float2(rocks,dust)-.5)*halo;
                normal=normalize(normal+float3(tilt.x,0.,tilt.y));
            }
            continue;
        }
        if(v.z>=92. && v.w>7.) {
            if(wet) continue;
            float2 code=v.zw-float2(100.,0.);
            float2 bins=round(code/16.);
            float2 stepXZ=code-16.*bins;
            float size=length(stepXZ);
            float2 fwd=stepXZ/max(.001,size);
            float along=dot(off,fwd),side=dot(off,float2(fwd.y,-fwd.x));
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
                float2 q=abs(float2(side,along))-float2(boot?.28:.89,.5*size);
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
                glow+=(cool?float3(.073,.135,.185):float3(.211,.125,.043))*lamp*lamp;
            } else if(v.w>30.) {
                float r=v.w-30.;
                float light=1.-smoothstep(0.,r,length(off));
                glow+=float3(.9,.22,.036)*light*light;
            } else if(v.w>=20.) apron(off,v.w-20.,albedo,glow);
            else if(wet) albedo+=float3(.68,.92,1.)*wake(off,v.w);
            continue;
        }
        if(v.z<0.) {
            float2 delta=abs(off)-float2(-v.z,abs(v.w));
            float d=length(max(delta,float2(0,0)));
            ao*=1.-.49*exp(-.51*d);
            if(v.w<0.) glow+=team(0.)*band(d-.52,.11+px*.45);
            continue;
        }
        float d=length(off);
        if(v.w<0.) {
            // Player color for normal range, amber for low power, red for an invalid site.
            float3 hue=v.w < -2.5?float3(1.,.51,.075):v.w < -1.5?float3(1.,.12,.06):team(0.);
            float rim=d-v.z;
            float rimLine=band(rim,.055+px*.83);
            albedo*=1.-.52*band(rim,.11+px*2.15);
            glow+=hue*(rimLine*1.35+.042*(1.-smoothstep(-2.,0.,rim)));
            continue;
        }
        ao*=1.-.62*exp(-2.*dot(off,off)/(v.z*v.z));
        if(v.w>0.) {
            float a=atan2(off.x,off.y);
            float rim=d-v.z;
            glow+=team(v.w-1.)*(.25*exp(-2.*abs(rim)) + 1.35*band(rim,.085+.35*px)
                +.88*band(rim-.52,.095)*step(.89,cos(4.*a)));
            albedo*=1.-.57*band(rim,.27+px*.7);
        }
    }
    if(track>0.) {
        float pressure=.54+.25*gritNoise(p*1.63);
        albedo*=1.-pressure*track;
        ao*=1.-.14*track;
    }
    if(blood>0.) {
        float3 pigment=lerp(float3(.069,.004,.006),float3(.27,.012,.008),gritNoise(p*2.57));
        albedo=lerp(albedo,pigment,blood*.94);
        ao*=1.-.12*blood;
    }
    if(viewport.w>0. && px<.9) {
        float2 cell=abs(frac(p/viewport.w)-.5);
        float edge=min(cell.x,cell.y)*viewport.w;
        glow+=float3(.09,.23,.27)*band(edge,.055)*(1.-smoothstep(.3,.9,px));
    }
}
// Analytic slopes of a skewed triangular wave lattice. Each frequency
// travels independently, with its derivative transformed back to world XZ.
float3 waveKernel(float2 uv,float2 cell) {
    float2 g=float2(hash(cell),hash(cell+float2(17.,113.)))*2.-1.;
    float q=max(0.,.5-dot(uv,uv));
    float h=dot(g,uv);
    return q*q*q*float3(q*h,q*g-8.*h*uv);
}
float3 waveBand(float2 p,float2 axis,float2 scale) {
    float2 side=float2(-axis.y,axis.x);
    float2 uv=scale*float2(dot(axis,p),dot(side,p));
    float2 lattice=floor(uv+(uv.x+uv.y)*.366025404);
    float2 d=uv-lattice+(lattice.x+lattice.y)*.211324865;
    float2 next=d.x>d.y?float2(1,0):float2(0,1);
    float3 wave=waveKernel(d,lattice)+waveKernel(d-next+.211324865,lattice+next)+
                waveKernel(d-.577350269,lattice+1.);
    float2 slope=wave.yz*scale;
    return float3(58.*wave.x,14.*(axis*slope.x+side*slope.y)/scale.y);
}

// Distance to the zero contour is packed in metres/32 in the shore mesh.
// The open sea below the Pier backdrop uses the separate sea pass.
float3 channel(float2 p,float d,int arena,float cloud,out float3 normal,out bool isWater) {
    bool quay=arena==0 || arena==4;
    float px=metresPerPixel;
    float t=eye.w;
    float detail=1.-smoothstep(.21,.88,px);
    float grit=(gritNoise(p*.61)+.26*gritNoise(p*2.7)-.63)*detail;
    float bank=d+(quay?0.:.87*grit);
    normal=float3(0,1,0);
    isWater=bank>=0.;
    if(!isWater) {
        if(quay) {
            float s=p.x+p.y;
            float hatch=lerp(.4,smoothstep(.43,.58,frac(s*.59)),detail);
            float rail=1.-smoothstep(.31,.41,abs(bank+.75));
            float3 paint=lerp(float3(.032,.043,.053),float3(.91,.48,.042),hatch);
            return lerp(float3(.081,.11,.14),paint,rail)*(.83+.32*grit);
        }
        float3 stone=arena==2?float3(.54,.79,.98):arena==3?float3(.4,.31,.14):float3(.84,.49,.21);
        return stone*(.51+.34*smoothstep(.05,1.52,-bank)+.29*grit);
    }

    float2 flow=float2(-.49,.18)*t;
    float broad=gritNoise(p*.019+flow*.14);
    float wind=smoothstep(.18,.81,gritNoise(p*.008-flow*.14));
    float2 bend=float2(broad,wind)*8.5;
    float3 swell=waveBand(p+bend+flow*2.7,float2(.63,.777),float2(.021,.045));
    float3 crossSea=waveBand(p+bend-float2(.76,.38)*t,float2(.971,-.24),float2(.042,.112));
    float2 twist=float2(swell.x,crossSea.x)*.97;
    float3 chop=waveBand(p+twist+flow*.97,float2(.831,.556),float2(.106,.29));
    float3 cap=0.;
    [branch] if(px<.52) {
        cap=waveBand(p+twist*.42+float2(.21,-.37)*t,float2(-.57,.821),float2(.39,.66));
        cap*=1.-smoothstep(.24,.52,px);
    }
    float2 tilt=(.068*swell.yz+.055*crossSea.yz+.071*chop.yz*detail+.046*cap.yz)*(.71+.49*wind);
    normal=normalize(float3(tilt.x,1.,tilt.y));
    float3 deep=float3(.005,.047,.096), shallow=float3(.026,.346,.352);
    if(arena==1) {deep=float3(.011,.096,.141); shallow=float3(.146,.52,.39);}
    if(arena==2) {deep=float3(.024,.081,.196); shallow=float3(.193,.58,.77);}
    if(arena==3) {deep=float3(.006,.078,.092); shallow=float3(.059,.46,.281);}
    if(arena==4) {deep=float3(.009,.058,.127); shallow=float3(.053,.43,.48);}
    if(arena==5) {deep=float3(.012,.105,.15); shallow=float3(.134,.55,.416);}
    float shoal=exp(-max(0.,bank+3.1*(cloud-.5))*.073);

    float crest=.49*swell.x+.39*crossSea.x+.58*chop.x;
    float3 water=lerp(deep,shallow,shoal)*(.65+.38*broad+.18*wind+.2*crest*detail+.1*grit+.11*cloud);
    // Keep the horizon cool with a brighter band toward grazing rays.
    // DXR blends actual vessel and embankment hits over this fallback.
    float3 V=normalize(eye.xyz+(lens.xyz-float3(p.x,.04,p.y))*lens.w);
    float3 skyDir=reflect(-V,normal);
    float fresnel=.026+.81*pow(1.-saturate(dot(V,normal)),4.);
    float3 sky=lerp(float3(.61,.787,.89),float3(.045,.151,.273),smoothstep(.05,.84,skyDir.y));
    water=lerp(water,sky,saturate(fresnel+.13+.08*shoal));
    float2 bed=p*float2(.57,.72)+tilt*1.8;
    float filigree=abs(.52-gritNoise(bed+flow*.33));
    float luster=(1.-smoothstep(.015,.049+.21*px,filigree))*min(1.,.28/max(px,.02));
    water+=float3(.11,.24,.21)*shoal*detail*luster*(.59+.62*cap.x);
    float foam=smoothstep(.42,.75,crest+.25*cap.x+.16*wind);
    float bubbles=gritNoise(p*1.43+tilt+flow*.82);
    float tide=bank-.61-.86*swell.x-.77*grit;
    float roll=1.-smoothstep(.08,.51,abs(tide));
    float surf=.38*roll+.43*band(tide,.079)+.29*band(tide-1.42-.6*crossSea.x,.069);
    water*=.67+.33*smoothstep(0.,1.4,bank);
    water+=float3(.67,.89,.92)*((.41*foam*detail+surf)*(.16+.96*bubbles*bubbles)+.41*exp(-bank*2.9));
    float rim=max(abs(p.x),abs(p.y));
    water*=1.-.52*smoothstep(grid.x-4.,grid.x,rim);
    water+=float3(.66,.38,.07)*band(rim-grid.x+1.6,.11)*step(.68,frac((p.x+p.y)*.25));
    return water;
}
