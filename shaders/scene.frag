#version 450
#include "common.glsl"
layout(location=0) in vec3 world;
layout(location=1) in vec4 n;
layout(location=2) in vec4 tint;
layout(location=3) flat in vec4 params;
layout(location=0) out vec4 color;
layout(set=0,binding=1) uniform sampler2D shadow;
layout(set=0,binding=3,std430) readonly buffer GroundGrid { vec4 mark[]; };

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
    vec3 coord=(scene.light*vec4(world+N*.052,1)).xyz;
    vec2 uv=coord.xy*.5+.5;
    if(any(greaterThan(abs(coord.xy),vec2(.998)))) return 1.;
    vec2 texel=1./vec2(textureSize(shadow,0));
    float lit=0.;
    for(int y=-1;y<2;y++) for(int x=-1;x<2;x++)
        lit+=step(texture(shadow,uv+vec2(x,y)*texel).r,coord.z+.000075);
    return lit/9.;
}
vec3 team(float owner) {
    return owner<-.5?vec3(1.,.51,.075):owner<.5?vec3(.035,.84,1.):vec3(1.,.12,.06);
}
float band(float r,float width) {
    return 1.-smoothstep(width,width+scene.viewport.z,abs(r));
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
void markings(inout vec3 albedo, inout vec3 glow, inout float ao, bool wet) {
    vec2 p=world.xz;
    float px=scene.viewport.z;
    ivec2 tile=clamp(ivec2((p+120.)/15.),ivec2(0),ivec2(15));
    ivec2 span=ivec2(mark[tile.y*16+tile.x].xy);
    for(int i=0;i<3;i++) {
        vec4 flag=scene.relays[i];
        if(flag.w==0.) continue;
        float d=distance(p,flag.xy);
        vec3 hue=team(flag.z);
        glow+=hue*(band(d-flag.w,.095+px*.26)*.76+band(d-flag.w+.54,.035)*.30
            +.084*(1.-smoothstep(0.,flag.w,d))+.56*band(d-2.6,.07));
        ao*=.52+.48*smoothstep(0.,5.,d);
    }
    for(int i=span.x;i<span.y;i++) {
        vec4 v=mark[i];
        vec2 off=p-v.xy;
        if(v.z==0.) {
            if(wet) albedo+=vec3(.68,.92,1.)*wake(off,v.w);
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
        ao*=1.-.62*exp(-2.*dot(off,off)/(v.z*v.z));
        if(v.w>0.) {
            float a=atan(off.x,off.y);
            float rim=d-v.z;
            glow+=team(v.w-1.)*(.25*exp(-2.*abs(rim)) + 1.35*band(rim,.085+.35*px)
                +.88*band(rim-.52,.095)*step(.89,cos(4.*a)));
            albedo*=1.-.57*band(rim,.27+px*.7);
        }
    }
    if(scene.viewport.w>0.) {
        vec2 cell=abs(fract(p*.5)-.5);
        glow+=vec3(.035,.12,.15)*band(.5-max(cell.x,cell.y),.004)*.54;
    }
}
// Distance to the zero contour is packed in metres/32 in the shore mesh.
// The open sea below the Pier backdrop uses the separate sea pass.
vec3 channel(vec2 p,float d,int arena,float cloud,out vec3 normal) {
    bool quay=arena==0 || arena==4;
    float px=scene.viewport.z;
    float t=scene.eye.w;
    float grit=noise(p*.61)+.26*noise(p*2.7)-.63;
    float bank=d+(quay?0.:.87*grit);
    normal=vec3(0,1,0);
    if(bank<0.) {
        if(quay) {
            float s=p.x+p.y;
            float hatch=smoothstep(.43,.58,fract(s*.59));
            float rail=1.-smoothstep(.31,.41,abs(bank+.75));
            vec3 paint=mix(vec3(.032,.043,.053),vec3(.91,.48,.042),hatch);
            return mix(vec3(.081,.11,.14),paint,rail)*(.83+.32*grit);
        }
        vec3 stone=arena==2?vec3(.54,.79,.98):arena==3?vec3(.4,.31,.14):vec3(.84,.49,.21);
        return stone*(.51+.34*smoothstep(.05,1.52,-bank)+.29*grit);
    }

    // Swells and oblique cat's paws move at different speeds. Modulate
    // the specular normal rather than displacing the navigable surface.
    vec2 flow=vec2(.35,-.23)*t;
    float swell=noise(p*vec2(.12,.42)+flow);
    float ripple=noise(p*vec2(.32,1.07)+1.62*swell-flow*1.71);
    float fleck=noise(p*vec2(.62,2.13)+swell+flow*2.2);
    normal=normalize(vec3(.16*(ripple-.5),1.,.22*(fleck-.5)+.18*(swell-.5)));
    vec3 deep=vec3(.012,.121,.235), shallow=vec3(.048,.48,.55);
    if(arena==1) {deep=vec3(.016,.14,.208); shallow=vec3(.145,.53,.42);}
    if(arena==2) {deep=vec3(.024,.121,.286); shallow=vec3(.16,.52,.73);}
    if(arena==3) {deep=vec3(.006,.137,.15); shallow=vec3(.033,.5,.317);}
    if(arena==4) {deep=vec3(.017,.113,.242); shallow=vec3(.042,.37,.45);}
    if(arena==5) {deep=vec3(.005,.151,.233); shallow=vec3(.114,.54,.426);}
    float shoal=1.-smoothstep(.5,16.,bank+3.*(cloud-.5));
    vec3 water=mix(deep,shallow,shoal*shoal);
    water*=.61+.47*cloud+.29*swell+.19*ripple;
    float glint=smoothstep(.68,.96,.53*ripple+.47*fleck);
    water+=vec3(.44,.62,.74)*glint*glint;
    float lace=max(0.,1.-abs(ripple-.51)*8.);
    water+=vec3(.065,.13,.115)*shoal*lace*lace;
    float wash=bank-.33-.56*swell-.23*sin(1.72*t+p.x*.39+p.y*.41);
    float surf=band(wash,.074+px*.21)+.53*band(wash-1.11-fleck*.65,.042);
    water*=.62+.38*smoothstep(0.,1.4,bank);
    water+=vec3(.58,.8,.86)*(surf*(.21+fleck*fleck)+.56*exp(-bank*2.9));
    // The playing square ends at the line of buoys.
    float rim=max(abs(p.x),abs(p.y));
    water*=1.-.52*smoothstep(116.,120.,rim);
    water+=vec3(.66,.38,.07)*band(rim-118.4,.11)*step(.68,fract((p.x+p.y)*.25));
    return water;
}
void main() {
    int m=int(tint.a+.5);
    int arena=int(scene.sun.w+.5);
    bool mech=params.x==1.;
    bool sea=params.x==2.;
    bool deck=!mech && !sea && m==16;
    vec3 N=normalize(n.xyz);
    vec3 L=scene.sun.xyz, V=scene.eye.xyz;
    vec3 base=tint.rgb,emission=vec3(0);
    float spec=.055, gloss=32.,ao=max(.2,n.w);
    vec2 p=world.xz;
    vec2 q=p+world.y*vec2(.37,.84);
    float grain=hash(floor(q*11.))-.5;
    float stains=.45*noise(q*.065)+.3*noise(q*.27)+.25*noise(q*1.25);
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
        base*=1.24;
        emission+=params.y*vec3(.4,.13,.04);
    } else if(m==254 && params.x==0.) {
        base=channel(p,32.*n.w,arena,stains,N);
        spec=.11;
        gloss=41.;
        ao=1.;
        markings(base,emission,ao,n.w>0.);
    } else if(sea) {
        vec2 drift=vec2(.65,.12)*scene.eye.w;
        float ripples=noise(vec2(p.x*.25,p.y*1.2)+noise(q*.33)+drift);
        float shimmer=noise(vec2(p.x*.48,p.y*2.7)+1.4*noise(p*.7)-drift*.64);
        float edge=max(abs(p.x),abs(p.y))-125.;
        base=mix(vec3(.009,.058,.094),vec3(.032,.19,.246),stains)*(.7+.43*ripples);
        base+=vec3(.32,.43,.48)*pow(ripples*.58+shimmer*.42,6.);
        base*=.69+.31*smoothstep(0.,8.,edge);
        base+=vec3(.16,.29,.26)*smoothstep(.38,.82,shimmer)*exp(-abs(edge-ripples)*.83);
        spec=.15;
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
        if(deck && arena!=3 && arena!=5) {
            vec2 tile=fract((p+.15)/7.5);
            vec2 gap=min(tile,1.-tile)*7.5;
            float joint=1.-smoothstep(.012,.042+scene.viewport.z*.65,min(gap.x,gap.y));
            float slab=hash(floor((p+.15)/7.5));
            base*=arena==2?vec3(.69,.78,.85):arena==1?vec3(.59,.53,.45):
                arena==4?vec3(.25,.33,.31):vec3(.235,.285,.32);
            base*=.83+.18*slab+.31*(stains-.4)-.29*joint;
            vec2 delta=abs(abs(p)-vec2(9.,110.));
            base*=1.-.13*(1.-smoothstep(.2,1.5,min(delta.x,delta.y)));
            if(arena==0) {
                float wet=smoothstep(.43,.64,noise(p*.092)*.68+noise(p*.51)*.2+noise(p*2.)*.12);
                base=mix(base,vec3(.124,.194,.23),wet*.73);
                base+=vec3(.07,.106,.12)*wet*max(0.,noise(q*.056)-.28);
            }
        }
        if(deck && arena==3) base*=vec3(.69,.61,.8);
        if(deck && arena==5) base*=vec3(.84,.80,.71);
        base*=.85+.29*stains+.097*grain;
        if(deck) markings(base,emission,ao,false);
    }
    float light=lightSample(N);
    float lambert=max(0.,dot(N,L));
    float shine=pow(max(0.,dot(N,normalize(L+V))),gloss)*spec;
    float edge=pow(1.-clamp(dot(N,V),0.,1.),4.);
    vec3 sky=mix(vec3(.18,.17,.19),vec3(.40,.49,.63),N.y*.5+.5);
    vec3 direct=vec3(1.19,1.025,.82);
    vec3 result=(sky*base+direct*(lambert*base+shine)*light)*ao+emission;
    if(mech) result+=vec3(.26,.39,.5)*edge*.42;
    if(params.x==3.) result+=params.y*vec3(.51,.16,.07);
    if(params.x==4.) {
        vec3 c=params.y>.5?vec3(.03,1.,.51):vec3(1.,.075,.03);
        result=mix(result*.55,c,.33+.17*sin(world.y*7.)+.31*edge);
    }
    if(!mech && !sea) {
        float border=max(abs(p.x),abs(p.y));
        result=mix(result,result*vec3(.50,.61,.68)+vec3(.009,.021,.036),smoothstep(119.,148.,border));
    }
    vec2 screen=gl_FragCoord.xy/scene.viewport.xy-.5;
    result*=1.-.48*dot(screen,screen);
    // Gentle highlight roll-off with a blue-black toe.
    result=max(vec3(.002),result-.008);
    result=result*(1.39+.22*result)/(1.+.87*result);
    color=vec4(pow(result,vec3(.47)),1);
}
