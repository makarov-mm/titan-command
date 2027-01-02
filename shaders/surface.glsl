// The body, gun and suspension move independently. Rust and scratches
// belong to each part, while wet soil reaches up from a common wheel line.
// The upper bits vary the finish between units of the same model.
void vehicleFinish(inout Finish f, float code, int arena, bool enamel, bool rubber) {
    float lot=floor((code-4.)/256.);
    float axle=floor(code)-4.-lot*256.;
    bool sea=axle==254.;
    vec2 uv=faceUV(local,facing);
    vec2 id=lot*vec2(2.31,4.59);
    vec3 grain=relief(uv*1.35+id);
    float age=noise(uv*.43+id);
    float wet=scene.weather.w;
    float grit=.66*grain.x+.34*age;
    f.grain=grit;
    f.base*=.74+.54*grit;
    f.rough+=.21*(grit-.5);
    vec2 slope=grain.yz*.041;
#ifndef TC_LITE
    // Exposed edges lose their topcoat first. Elongated scuffs reveal the
    // primer and then a glint of bare steel. Drips run down vertical faces.
    float detail=resolved(.64);
    float rim=1.-smoothstep(.85,1.,max(facing.x,max(facing.y,facing.z)));
    float runoff=noise(uv*vec2(3.8,.33)+id);
    float cut=noise(uv*vec2(.73,6.1)-id);
    float abrasion=.42*grain.x+.58*cut+.16*rim;
    // Fine pitting, tool marks and flecks only resolve in the workshop.
    // Break the edges up instead of applying a uniform scratch overlay.
    float fine=resolved(.17);
    BRANCH if(fine>0.) {
        // Explicit gradients remain valid inside divergent material branches.
        vec4 finish=FINISH_SAMPLE(uv*.5+id,faceUV(localX,facing)*.5,faceUV(localY,facing)*.5);
        vec2 xy=2.*finish.rg-1.;
        float etch=fine*(.42*(finish.b-.5)+.46*(finish.a-.12));
        float strength=rubber?.27f:enamel?.48f:.73f;
        abrasion+=.86*etch;
        slope-=xy*inversesqrt(max(.01,1.-dot(xy,xy)))*(strength*fine);
        f.base*=1.+.42*etch;
        f.rough+=.21*etch;
        grit+=.32*etch;
    }
    float primer=smoothstep(.67,.79,abrasion)*detail;
    float steel=smoothstep(.79,.90,abrasion)*detail;
    float rust=smoothstep(.64,.88,.51*runoff+.29*age+.2*grain.x+.10*rim)*(1.-facing.y);
    // Rubber seals collect road dirt but have no steel substrate.
    if(rubber) {
        f.base*=.61+.28*primer;
        f.rough=.84-.12*primer;
        f.metal=0.;
        steel=rust=0.;
    } else {
        float bare=smoothstep(.5,.8,f.metal);
        f.metal=mix(f.metal,.88,.70*bare)*(1.-rust);
        f.rough+=.09*bare*(runoff-.5);
    }
    f.base=mix(f.base,vec3(.17,.064,.021),rust*(sea?.68f:.43f));
    if(enamel) f.base=mix(f.base,vec3(.062,.065,.060),primer*.72);
    f.base=mix(f.base,vec3(.36,.34,.30),steel*.83);
    f.metal=mix(f.metal,.87,steel);
    f.rough+=.18*rust-.21*steel;
#endif
    f.normal=embossed(f.normal,faceSlope(slope,facing));
    // Aircraft stay clear of ground spray. Salt collects around the
    // waterline of boats, while rain darkens mud on tracks and feet.
    float height=spot.y-.25*axle;
    float mud=(1.-smoothstep(.22,2.95,height+2.35*(grit-.43)))*(.37+.29*wet);
    float salt=.45*band(spot.y-.47+.43*(grit-.5),.17);
    float cover=sea?salt:axle==255.?0.0f:mud;
    float damp=wet*smoothstep(.32,.68,grit+.18*facing.y);
    cover*=.84+.28*age;
    f.rough-=.075*damp;
    f.base*=1.-.12*damp;
    vec3 soil=sea?vec3(.32,.33,.31):localClay(arena)*mix(1.47,.56,wet);
    f.base=mix(f.base,soil*(.52+.96*age),cover);
    f.rough=mix(f.rough,.82-.36*wet,cover);
    f.rough=clamp(f.rough-.11*wet*facing.y,.17,.94);
    f.metal*=1.-cover;
    // Scorch clusters stay in part space through turret rotation and
    // recede with repairs. The fractional field contains 0..0.4 wear.
    float hurt=clamp(2.5*fract(code),0.,1.);
    BRANCH if(hurt>0.) {
        vec2 dent=fract(uv*.38+id+grain.yz*.055)-V2(.5);
        float radius=length(dent)+.12*(grit-.5);
        float scar=1.-smoothstep(.055,.18+.12*hurt,radius);
        float charMask=clamp(scar+smoothstep(.74-.39*hurt,.92-.26*hurt,grit),0.,1.)*hurt;
        float lip=band(radius-.13,.035)*hurt*(rubber?0.0f:1.0f);
        f.base=mix(f.base,vec3(.014,.011,.010),.94*charMask)+V3(.14*lip);
        f.metal=mix(f.metal,.06,charMask);
        f.rough=mix(f.rough,.94,charMask);
        f.normal=embossed(f.normal,faceSlope(dent*(2.5*scar*hurt),facing));
    }
}

// Object kinds in params.x: 0 map geometry, 1 Titan rig, 2 open sea,
// 3 buildings and vehicles, 4 placement preview, 5 minerals, 6 workshop floor,
// 7 scenery outside the playing field.
void dress(inout Finish f,vec4 tint,vec4 params,float vertexLight,int arena) {
    int m=int(tint.a+.5);
    int kind=int(params.x+.5);
    vec2 p=spot.xz;
    // Stains run on over steps in height. The reduced pipeline leaves out
    // the octaves that its lower resolution hardly shows.
    vec2 q=p+spot.y*vec2(.37,.84);
    float broad=.45*noise(q*.065)+.3*noise(q*.27);
#ifdef TC_LITE
    broad+=.125;
#else
    broad+=.25*noise(q*1.25);
#endif
    f.base=tint.rgb;
    f.glow=V3(0.);
    f.rough=.80;
    f.metal=0.;
    f.ao=max(.2,vertexLight);
    f.film=0.;
    f.grain=broad;
    bool coat=m>=40 && m<=42;
    if(coat) {
        // Team paint covers the upper plates. Side armor and brackets stay
        // in dark primer, so a column reads as steel with an owner's color.
        vec3 primer=mix(vec3(.060,.064,.070),tint.rgb,.10);
        float top=smoothstep(.25,.80,abs(f.normal.y));
        if(m==40) f.base=mix(mix(primer,tint.rgb*.85,.62),tint.rgb,top);
        if(m==42) f.base=primer*1.15;
        f.rough=m==41?.42f:.50f;
        f.metal=m==42?.35f:.08f;
    }
    if(kind==1) {
        if(m==1 || m==2 || m==3 || m==16) {
            f.base=m==1?vec3(.020,.020,.021):vec3(.034,.036,.040);
            f.rough=m==1?.88f:.58f;
            f.metal=m==1?0.0f:.55f;
        }
        if(m==4) {f.base*=.50; f.rough=.46; f.metal=.60;}
        if(m==7) {f.base*=.80; f.rough=.36; f.metal=.88;}
        if(m==0 || m==6) {f.rough=.52; f.metal=.10;}
        if(m==13 || m==17) f.glow=tint.rgb*3.6;
        if(m==21) {f.glow=tint.rgb*.55; f.base*=.25; f.rough=.14;}
        if(m==15) {f.glow=tint.rgb*.10; f.rough=.20;} // ore in an open hopper
        if(m<=4 || m==6 || m==7 || coat)
            vehicleFinish(f,params.w,arena,coat || m==0 || m==6,m==3);
        f.glow+=max(0.,params.y)*vec3(.9,.28,.08);
        return;
    }
    if(m==1) f.base*=.60;
    if(m==2) {f.base*=.62; f.rough=.44; f.metal=.75;}
    if(m==3) f.rough=.52;
    if(m==4) {f.base=mix(f.base*.17,vec3(.040,.042,.045),.4); f.rough=.46; f.metal=.55;}
    if(m==5) f.glow=vec3(5.2,2.7,1.05);
    if(m==6) f.glow=vec3(2.3,3.7,5.2);
    if(m==7) f.glow=vec3(5.6,.22,.08);
    if(m==8) f.glow=vec3(.12,3.9,1.2);
    if(m==9) f.glow=vec3(4.6,1.55,.09);
    if(m>=5 && m<=9) f.base*=.09;
    if(m==10 || m==12) {
        float edge=1.-clamp(dot(f.normal,toEye),0.,1.);
        f.base=mix(vec3(.009,.021,.027),vec3(.047,.094,.118),edge*edge);
        f.rough=.085+.055*broad;
    }
    if(m==11) {f.glow=vec3(1.45,.82,.34); f.rough=.2;}
    if(m==15) f.glow=tint.rgb*3.8;
    if(m==16) {
        Surface ground;
#ifdef TC_LITE
        float grit=0.;
#else
        float grit=(noise(q*1.67)-.5)*resolved(.6);
#endif
        terrain(ground,p,arena,broad,f.normal);
        roads(ground,p,arena,broad,grit);
        settle(ground,p,broad,grit);
        Decal d;
        d.albedo=ground.albedo;
        d.glow=V3(0.);
        d.pool=V3(0.);
        d.slope=ground.slope*(1.-ground.wet*.96);
        d.ao=f.ao;
        d.foam=0.;
        d.char_=0.;
        markings(d,p,false);
        f.base=d.albedo;
        f.glow=d.glow+d.pool*d.albedo;
        f.ao=d.ao;
        f.film=ground.wet*(1.-.85*d.char_);
        f.rough=mix(mix(ground.rough,.92,d.char_),.10,smoothstep(.15,.9,f.film));
        f.normal=tilted(f.normal,d.slope);
        return;
    }
    if(m>=18 && m<=21 && (kind==0 || kind==7)) {
        vegetation(f,m);
        return;
    }
    if(m==17 && kind==0) {
        bedrock(f,arena);
        return;
    }
    if(m==13 || m==14) {
        if(kind==0) masonry(f,m);
        else f.rough=.85;
    } else if(m==0 && kind==0 && arena==1) outcrop(f,arena);
    else if((kind==0 || kind==7) && m<=3) {
        vec3 wear=relief(faceUV(local,facing)*.34);
        vec3 pores=relief(faceUV(local,facing)*1.32);
        f.base*=.80+.28*wear.x+.16*(pores.x-.5)+.10*(broad-.5);
        f.normal=embossed(f.normal,faceSlope(wear.yz*(.070*.34)+pores.yz*(.031*1.32),facing)*(m==0?1.5f:.6f));
        f.rough=clamp(f.rough+.25*(wear.x-.5),.2,.95);
    } else if(kind==3 && params.w>=4. && (m<=4 || coat)) {
        vehicleFinish(f,params.w,arena,coat || m==3,false);
    } else if(m<=3 || coat) f.base*=.86+.28*broad;
    // Buildings and cranes. The fraction of params.w is hull damage.
    if((kind==3 || kind==4) && abs(params.w)>.5 && params.w<4. && (m<=3 || coat))
        cladding(f,m==2?2:m==0?0:3,params.w>1.5?.6f:1.0f);
    if(kind==5 && (m==3 || m==15)) {
        // Minerals are glassy. A clear facet returns light from inside the
        // prism, most of all at the tip and at a grazing angle.
        bool rock=m==3 && max(tint.r,max(tint.g,tint.b))<.115;
        float graze=1.-clamp(abs(dot(f.normal,toEye)),0.,1.);
        f.rough=rock?.85f:.12f;
        f.metal=0.;
        f.glow=rock?V3(0.):tint.rgb*(m==15?.30f+.8*graze:.06f+.40*graze*graze);
    }
    if(kind==3 && params.w<0.) {
        // Powered-down buildings retain some paint, with cold windows and unlit lamps.
        if(dot(f.glow,f.glow)>.001) f.base=vec3(.020,.026,.032);
        f.glow=V3(0.);
        f.base=.55*mix(f.base,V3(luma(f.base)),.42);
    }
    if(kind==3) f.glow+=max(0.,params.y)*vec3(.95,.30,.12);
}

void weather(inout Finish f,vec4 params,vec3 geometric,int m) {
    int kind=int(params.x+.5);
    if((kind==1 || kind==3) && params.w>0. && fract(params.w)>0.) {
        float damage=2.5*fract(params.w);
        vec2 uv=local.xz+local.y*vec2(.57,.84);
        float gouge=noise(uv*.54);
        float grit=noise(uv*2.35);
        float soot=smoothstep(.61-.32*damage,.84-.24*damage,.78*gouge+.22*grit);
        float chips=smoothstep(.73,.88,grit)*soot;
        f.base=mix(f.base,vec3(.012,.011,.011),.92*soot);
        f.base=mix(f.base,vec3(.20,.19,.175),chips*.61);
        f.glow*=1.-.79*soot;
        f.rough=mix(f.rough,.95,soot);
        f.metal*=1.-soot;
        // Fires still smoulder behind the deepest holes.
        float ember=smoothstep(.80,.96,gouge)*smoothstep(.55,1.,damage)*(.6+.4*sin(scene.eye.w*5.+20.*grit));
        f.glow+=vec3(3.4,.75,.10)*(ember*.55);
    }
    // A thin rain film catches skylight on roofs, armour and exposed steel.
    // Avoid washing out windows, lamps, whitecaps and the ground material.
    if(kind<=3 && kind!=2 && m!=16 && m!=254 && scene.front.z>.01) {
        float rain=scene.front.z*smoothstep(.15,.91,geometric.y)*(.62+.38*f.grain);
        f.rough=mix(f.rough,max(.16,f.rough*.55),rain);
        f.base*=1.-.16*rain;
    }
    // Accumulation on roofs and exposed machinery follows up-facing
    // geometry. Leave team paint legible and avoid covering the water.
    if(m!=16 && kind!=2 && kind<=3 && scene.weather.z>.04) {
        float flake=smoothstep(.09,.92,scene.weather.z+.59*(f.grain-.51));
        float cap=flake*smoothstep(.71,.985,geometric.y)*(kind==0?.80f:.42f);
        f.base=mix(f.base,vec3(.74,.79,.86),cap);
        f.rough=mix(f.rough,.75,cap);
        f.metal*=1.-cap;
        f.glow*=1.-.7*cap;
    }
}

struct Light {
    vec3 view;
    float sun;      // direct visibility including cloud cover
    float cloud;
    float access;   // sky visibility of the traced variants
};
vec3 illuminate(Finish f,Light l,vec3 geometric,vec3 mirror,float mirrored) {
    vec3 L=scene.sun.xyz, V=l.view, N=f.normal;
    float nl=max(0.,dot(N,L)), nv=clamp(dot(N,V),.04,1.);
    vec3 diffuse=f.base*(1.-f.metal);
    vec3 f0=mix(V3(.04),f.base,f.metal);
    vec3 zenith=mix(skyZenith,V3(luma(skyZenith))*vec3(.98,1.02,1.08),.6*l.cloud);
    // Sky light arrives over the hemisphere, and sunlit ground returns a
    // warm share to walls and undersides.
    vec3 above=mix(skyHorizon,zenith,.5+.5*N.y);
    vec3 ambient=mix(skyBounce*(.55+.45*l.sun),above,smoothstep(-.75,.70,N.y))*l.access;
    vec3 direct=mix(sunBeam,V3(luma(sunBeam))*vec3(.93,1.,1.10),.6*l.cloud)*l.sun;
    vec3 color=diffuse*(ambient*f.ao+direct*(nl*mix(1.,f.ao,.35)));
    // Clamp the lobe. Tiny glints on thin geometry otherwise flicker.
    color+=direct*f0*(nl*min(9.,highlight(N,V,L,max(f.rough,.17))));
    vec3 R=reflect(-V,N);
    vec3 environment=mix(skyRadiance(R,f.rough),mirror,mirrored);
#if defined(TC_METAL) && defined(TC_RAYS)
    // Broad reflections on brushed metal, crisp ones on polished panels.
    float polish=f.metal*mirrored*(1.-smoothstep(.2,.48,f.rough));
    environment*=1.+.24*polish;
#endif
    color+=environment*mirrorTint(f0,f.rough,nv)*(f.ao*mix(.45+.55*l.sun,1.,.6)*l.access);
    color+=lampLight(N,V,diffuse,f0,f.rough);
    return color+f.glow;
}

vec3 shadeWater(Water w,Light l,vec3 N,vec3 mirror,float mirrored) {
    vec3 L=scene.sun.xyz, V=l.view;
    float nv=max(.04,dot(N,V));
    vec3 day=.44*sunBeam*l.sun+.62*mix(skyHorizon,skyZenith,.6);
    vec3 color=w.body*day;
    float fresnel=.026+.95*pow(1.-nv,5.);
    vec3 R=reflect(-V,N);
    vec3 sky=skyRadiance(vec3(R.x,abs(R.y),R.z),.05);
    // Lift the reflections. At the fixed camera angle the physical amount
    // would leave the surface without a visible sky or skyline.
    float reflection=1.9*fresnel+.05;
    if(scene.limits.w<.5) reflection+=.055*(1.-w.foam)*(1.-smoothstep(.04,.32,length(w.tilt)));
#if defined(TC_METAL) && defined(TC_RAYS)
    if(scene.limits.w<.5) reflection+=(1.-w.foam)*(.07+.09*(1.-nv));
#endif
    color=mix(color,mix(sky,mirror,mirrored),clamp(reflection,0.,1.));
    // In the camera turn that faces the sun, calm water would mirror it on
    // every wave at once. Steeper facets leave scattered flashes instead,
    // over a soft sheen.
    vec3 facet=normalize(N*vec3(6.5,1.,6.5));
    float glint=min(7.,highlight(facet,V,L,.20))+.40*highlight(N,V,L,.55);
    color+=sunBeam*(l.sun*glint*.075*max(0.,dot(N,L)));
    vec3 froth=V3(.62)*(sunBeam*(l.sun*max(.2,L.y))+.8*skyHorizon);
    color=mix(color,froth,clamp(w.foam,0.,1.)*.86);
    color+=lampLight(N,V,V3(.05),V3(.05),.2);
    return color;
}

// Fog of war. Keep remembered ground readable without color, and close the
// unexplored edge entirely.
vec3 obscure(vec3 color,vec2 p,float fog) {
    BRANCH if(fog>0.) {
        vec3 memory=mix(color,V3(luma(color)),.72)*vec3(.150,.185,.235)+vec3(.0015,.003,.0045);
        color=mix(color,memory,smoothstep(0.,.64,fog));
        BRANCH if(fog>.62) {
            vec3 shroud=vec3(.0035,.0075,.012)*(.55+.9*noise(p*.021+V2(scene.eye.w*.011)))*(.8+.4*noise(p*.071));
            color=mix(color,shroud,smoothstep(.62,.99,fog));
        }
    }
    return color;
}
