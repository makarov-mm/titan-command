// The pixel stage of the scene, common to all backends. An entry point
// fills in the interpolated inputs and supplies three hooks:
//   planarMirror  reflected geometry on the water plane, or the given sky
//   raySun, raySky, rayMirror  ray traced replacements, with TC_RAYS
CONST int PolishedMetal=8, WaveSurface=24, WetFilm=40;
GLOBAL Finish skin;
GLOBAL Water pool;
GLOBAL bool liquid;
GLOBAL vec3 geometric;

// Material of the visible surface, without any lighting.
void survey(vec4 tint,vec4 params,vec4 n) {
    int m=int(tint.a+.5);
    int kind=int(params.x+.5);
    int arena=int(scene.sun.w+.5);
    vec2 p=spot.xz;
    geometric=unitOrUp(n.xyz);
    toEye=unitOrUp(scene.eye.xyz+(scene.lens.xyz-spot)*scene.lens.w);
    setDaylight(arena);
    liquid=false;
    if((m==254 && kind==0) || kind==2) {
        float broad=.45*noise(p*.065)+.3*noise(p*.27)+.25*noise(p*1.25);
        pool=channel(p,kind==2?48.0f:32.0f*n.w,arena,broad);
        liquid=!pool.shore;
        skin.base=pool.bank;
        skin.glow=V3(0.);
        skin.normal=normalize(vec3(-pool.tilt.x,1.,-pool.tilt.y));
        skin.rough=.8;
        skin.metal=0.;
        skin.ao=1.;
        skin.film=0.;
        skin.grain=broad;
        if(kind==0) {
            Decal d;
            d.albedo=pool.bank;
            d.glow=V3(0.);
            d.pool=V3(0.);
            d.slope=V2(0.);
            d.ao=1.;
            d.foam=0.;
            d.char_=0.;
            markings(d,p,liquid);
            skin.base=d.albedo;
            skin.glow=d.glow+d.pool*(liquid?pool.body:d.albedo);
            skin.ao=d.ao;
            pool.foam=clamp(pool.foam+1.3*d.foam,0.,1.);
            if(liquid) {
                pool.tilt+=clamp(d.slope,V2(-.36),V2(.36));
                skin.normal=normalize(vec3(-pool.tilt.x,1.,-pool.tilt.y));
            }
        }
    } else {
        skin.normal=geometric;
        dress(skin,tint,params,n.w,arena);
    }
}

// Workshop floor, a dark hall with the ring of a turntable.
vec3 showroom(vec2 p,float visible) {
    float r=length(p);
    vec2 cell=abs(fract(p*.5)-V2(.5));
    float v=band(.5-max(cell.x,cell.y),.002);
    float a=polarAngle(p);
    vec3 studio=mix(vec3(.050,.056,.062),vec3(.006,.008,.011),smoothstep(3.,24.,r));
    studio*=(1.+.5*v)*(.35+1.1*visible)*(.6+.4*smoothstep(0.,6.,r));
    return studio+vec3(.55,.26,.05)*(band(r-8.,.028)+.42*band(r-8.28,.018)
        +step(.75,cos(a*120.))*band(r-8.68,.22)*.5);
}

vec3 seaRadiance(Light l,int kind) {
    vec2 p=spot.xz;
    vec3 sheen=skyRadiance(reflect(-toEye,vec3(0.,1.,0.)),.05);
    vec3 image=sheen;
    BRANCH if(scene.limits.w<.5) {
#ifdef TC_RAYS
        image=rayMirror(spot+vec3(0.,.045,0.),reflect(-toEye,skin.normal),sheen,WaveSurface,vec3(0.,1.,0.));
#else
        image=planarMirror(pool.tilt*2.15,sheen);
#endif
    }
    vec3 result=shadeWater(pool,l,skin.normal,image,1.)*(kind==2?1.0f:mix(.7,1.,skin.ao))+skin.glow;
    if(kind==0) {
        // The playing square ends at the line of buoys.
        float rim=max(abs(p.x),abs(p.y));
        result*=1.-.52*smoothstep(scene.grid.x-4.,scene.grid.x,rim);
        result+=vec3(.95,.50,.08)*(band(rim-scene.grid.x+1.6,.11)*step(.68,fract((p.x+p.y)*.25)));
    }
    return result;
}

vec3 solidRadiance(Light l,vec4 params,int m,int kind) {
    weather(skin,params,geometric,m);
#ifdef TC_RAYS
    if(kind!=7) {
        l.access=raySky(spot,geometric,kind==1?2.45f:5.7f);
        skin.ao*=mix(.71,1.,l.access);
    }
#endif
    vec3 image=V3(0.);
    float mirrored=0.;
    bool film=skin.film>.02;
    if(film || (m!=16 && skin.rough<.48 && kind!=7)) {
        vec3 R=reflect(-toEye,skin.normal);
        vec3 environment=skyRadiance(R,skin.rough);
        image=environment;
        mirrored=1.;
#ifdef TC_RAYS
        BRANCH if(scene.limits.w<.5 && (m==16 || dot(R,geometric)>.025))
            image=rayMirror(spot+geometric*.036,R,environment,m==16?WetFilm:PolishedMetal,geometric);
#else
        if(scene.limits.w<.5 && m==16) image=mix(planarMirror(skin.normal.xz*1.14,environment),environment,smoothstep(.06,.48,spot.y));
#endif
    }
    vec3 result=illuminate(skin,l,geometric,image,mirrored);
    // Thin blades and leaf edges transmit some sunlight. Keep the same
    // shadow visibility as the reflected light, including cloud shade.
    if((kind==0 || kind==7) && m>=18 && m<=20) {
        float back=max(0.,-dot(skin.normal,scene.sun.xyz));
        float rim=1.-abs(dot(skin.normal,l.view));
        float through=(.34*back+.16*rim*rim)*(m==19?.47f:1.0f);
        result+=sunBeam*skin.base*vec3(1.,.96,.68)*(through*l.sun*skin.ao);
    }
    // Grazing skylight separates machinery from the ground in shadow.
    // Use the geometric normal so the edge stays stable at battle zoom.
    if((kind==1 || (kind==3 && params.w>=4.)) && params.y>=0. && (m<=4 || m==7 || m>=40)) {
        float edge=1.-clamp(dot(geometric,toEye),0.,1.);
        float rim=edge*edge*edge*(.045+.085*skin.metal)*(1.-.75*skin.rough);
        result+=skyHorizon*(rim*skin.ao*l.access*smoothstep(-.5,.4,geometric.y));
    }
    // Standing water adds a clear film over the soil.
    if(film) {
        float nv=max(.04,dot(skin.normal,toEye));
        float cover=smoothstep(.05,.85,skin.film);
        vec3 sheen=mix(V3(luma(image)),image,.62)*mix(.55,1.,skin.ao);
        result=mix(result,sheen,cover*clamp(.11+1.9*pow(1.-nv,4.),0.,.75));
    }
    if(kind==4) {
        vec3 c=params.y>.5?vec3(.06,1.7,.75):vec3(2.,.13,.05);
        float edge=pow(1.-clamp(dot(geometric,toEye),0.,1.),3.);
        result=mix(result*.45,c,.24+.12*sin(spot.y*7.)+.36*edge);
    }
    return result;
}

// Radiance towards the viewer. Call survey() first.
vec3 radiate(vec4 tint,vec4 params,float fog) {
    int m=int(tint.a+.5);
    int kind=int(params.x+.5);
    vec2 p=spot.xz;
    float visible=1.;
    BRANCH if(scene.limits.z<.5) {
        visible=sunVisibility(spot,geometric);
#ifdef TC_RAYS
        // Keep contact shadows attached to the articulated meshes.
        visible=raySun(spot,geometric,visible);
#endif
    }
    vec3 result=V3(0.);
    BRANCH if(kind==6) result=showroom(p,visible);
    else {
        vec2 column=cloudColumn(spot);
        vec2 sky=cloudShade(column);
        Light l;
        l.view=toEye;
        l.sun=visible*sky.x;
        l.cloud=sky.y;
        l.access=1.;
        BRANCH if(liquid) result=seaRadiance(l,kind);
        else result=solidRadiance(l,params,m,kind);
#ifndef TC_LITE
        if(kind!=4 && kind!=7) result=mistLight(result,column,sky.x,fog);
#endif
        float border=max(abs(p.x),abs(p.y));
        if(kind!=1 && kind!=2)
            result=mix(result,mix(result,V3(luma(result)),.45)*vec3(.20,.24,.28)+vec3(.0012,.003,.0055),
                       smoothstep(scene.grid.x-1.,scene.grid.x+28.,border));
        // Let the background geometry disappear into the same horizon on
        // ultrawide displays and at the corners of the battlefield.
        float horizon=smoothstep(scene.grid.x+45.,scene.grid.x+534.,border);
        result=mix(result,vec3(.0022,.0050,.0085),kind==7?1.0f:horizon);
        result=obscure(result,p,fog);
    }
    return result;
}
