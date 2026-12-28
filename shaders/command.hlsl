// Titan Command compatibility rasterizer. Matrices and vertex data are the
// same column-major, reversed-Z data submitted to Vulkan. Only flip clip Y,
// as D3D maps the top of the viewport to +1 rather than -1.
struct Paint {float4 hull,stripe,lamp;};
cbuffer ViewData : register(b0) {
    float4x4 view,light;
    float4 eye,sun,viewport,grid,lens;
    float4 relays[5];
    Paint paint[8];
    float4 reconnaissance;
    float4 weather,front;
};
cbuffer ObjectData : register(b1) {
    float4x4 model;
    float4 properties;
};
Texture2D<float> depthMap : register(t0);
Texture2D<float4> atlas : register(t1);
Buffer<float4> mark : register(t2);
Texture2D<float4> image : register(t3);
SamplerState bilinear : register(s0);
SamplerComparisonState compareZ : register(s1);

struct SurfaceVertex {
    float4 position:SV_Position;
    float3 world:TEXCOORD0;
    float4 n:TEXCOORD1;
    float4 tint:TEXCOORD2;
    nointerpolation float4 params:TEXCOORD3;
    float3 local:TEXCOORD4;
    float3 face:TEXCOORD5;
    float3 clipXYW:TEXCOORD6;
};
float4 shadowVS(float3 p:POSITION):SV_Position {
    float4 q=mul(light,mul(model,float4(p,1)));
    q.y=-q.y;
    return q;
}

float4 livery(float4 color,float4 params) {
    float4 tint = float4(color.rgb*color.rgb, color.a*255.);
    // PaintRole in outpost.hpp is only meaningful on player models, including
    // their previews and fragments. Return the original material to frag.
    int role = int(tint.a+.5);
    bool mech = params.x==1.;
    if(role>=32 && role<=36 && (mech || params.x==3. || params.x==4.)) {
        Paint teamColor = paint[clamp(int(params.z),0,7)];
        if(role==32) tint = float4(teamColor.hull.rgb,mech?0.:3.);
        if(role==33) tint = float4(teamColor.stripe.rgb,mech?6.:3.);
        if(role==34) tint = float4(teamColor.lamp.rgb,mech?17.:15.);
        if(role==35) tint = float4(teamColor.hull.rgb*.32,0.);
        if(role==36) tint = float4(teamColor.lamp.rgb,21.);
    }
    return tint;
}

SurfaceVertex sceneVS(float3 p:POSITION,float4 n:NORMAL,float2 uv:TEXCOORD,float4 color:COLOR) {
    SurfaceVertex v;
    float4 w=mul(model,float4(p,1));
    float3x3 columns=transpose((float3x3)model);
    float3 yz=cross(columns[1],columns[2]);
    float3 vnormal=yz*n.x+cross(columns[2],columns[0])*n.y+cross(columns[0],columns[1])*n.z;
    if(dot(columns[0],yz)<0) vnormal=-vnormal;
    v.world=w.xyz;
    v.position=mul(view,w);
    v.clipXYW=v.position.xyw;
    v.position.y*=-1;
    v.n=float4(dot(vnormal,vnormal)>1.e-16?normalize(vnormal):n.xyz,n.w);
    v.tint=livery(color,properties);
    v.params=properties;
    v.local=p;
    v.face=n.xyz;
    return v;
}

float fogCell(int2 p,int n,int start) {
    p=clamp(p,0,n-1);
    int cell=p.y*n+p.x;
    return mark[start+(cell>>2)][cell&3];
}
float fogAt(float2 uv) {
    int start=int(reconnaissance.x),n=int(reconnaissance.y);
    if(start<4096 || n<=0)return 0.;
    float2 q=saturate(uv)*n-.5;
    int2 p=int2(floor(q));
    float2 f=frac(q);
    return lerp(lerp(fogCell(p,n,start),fogCell(p+int2(1,0),n,start),f.x),
                lerp(fogCell(p+int2(0,1),n,start),fogCell(p+1,n,start),f.x),f.y);
}
float hash(float2 p) {
    float3 q=frac(p.xyx*float3(.1031,.103,.0973));
    q+=dot(q,q.yzx+33.33);
    return frac((q.x+q.y)*q.z);
}
float gritNoise(float2 p) {
    float2 g=floor(p),f=frac(p);
    f=f*f*(3.-2.*f);
    return lerp(lerp(hash(g),hash(g+float2(1,0)),f.x),lerp(hash(g+float2(0,1)),hash(g+1.),f.x),f.y);
}

float shadowAt(float3 p,float3 n) {
    if(grid.w<=0) return 1.;
    // Offset by the projected size of a shadow texel in world units.
    // The undisturbed geometric normal keeps scratches and waves from
    // introducing shadow acne. Use a smaller radius in the software pass.
    float texel=2.*grid.w/max(length(light[0].xyz),.00001);
    float cosine=saturate(dot(n,sun.xyz));
    float slope=sqrt(saturate(1.-cosine*cosine));
    float3 q=mul(light,float4(p+n*texel*(.47+.61*slope),1)).xyz;
    if(any(abs(q.xy)>.998) || q.z<=0 || q.z>=1) return 1.;
    float2 uv=q.xy*.5+.5;
    float depthTexel=texel*length(light[2].xyz);
    float bias=.000045+depthTexel*(.32+.25*slope);
    [branch] if(grid.w>=1./512.)
        return depthMap.SampleCmpLevelZero(compareZ,uv,q.z+bias);
    // Four bilinear PCF taps form a separable [1 2 1] tent. Evaluate
    // the receiver plane at each tap to keep flat roofs clean in motion.
    float2 f=frac(uv/grid.w-.5);
    float2 a=3.-2.*f,b=1.+2.*f;
    float2 low=-(1.-f)/a-f,high=1.+f/b-f;
    float2 dx=low*grid.w,dy=high*grid.w;
    float2 tilt=float2(dot(n,normalize(light[0].xyz)),dot(n,normalize(light[1].xyz)));
    tilt*=-depthTexel/max(.35,cosine);
    float z=q.z+bias;
    float c00=depthMap.SampleCmpLevelZero(compareZ,uv+dx,z+dot(low,tilt));
    float c01=depthMap.SampleCmpLevelZero(compareZ,uv+float2(dx.x,dy.y),z+dot(float2(low.x,high.y),tilt));
    float c10=depthMap.SampleCmpLevelZero(compareZ,uv+float2(dy.x,dx.y),z+dot(float2(high.x,low.y),tilt));
    float c11=depthMap.SampleCmpLevelZero(compareZ,uv+dy,z+dot(high,tilt));
    return (a.x*(a.y*c00+b.y*c01)+b.x*(a.y*c10+b.y*c11))*.0625;
}

float3 team(float owner) {
    return owner<-.5?float3(1.,.51,.075):paint[clamp(int(owner),0,7)].lamp.rgb;
}
// Interpolate clip W alongside XY. It is one at the camera focus plane.
static float metresPerPixel;
float band(float r,float width) {
    return 1.-smoothstep(width,width+metresPerPixel,abs(r));
}
#include "overlay.hlsli"
#include "land.hlsli"
#ifdef TC_DXR
#include "dxr.hlsli"
#endif
float4 scenePS(SurfaceVertex input):SV_Target {
    float clipW=max(input.clipXYW.z,1.e-4);
    metresPerPixel=viewport.z*clipW;
    const float3 world=input.world, localPos=input.local, localNormal=input.face;
    const float4 n=input.n,tint=input.tint,params=input.params;
    if(params.y<0.) {
        float sampleMask=frac(52.9829189*frac(dot(floor(input.position.xy),float2(.06711056,.00583715))));
        clip(sampleMask+params.y);
    }
    float fog=fogAt(.5+world.xz/(2.*grid.x));
    float3 shroud=float3(.022,.055,.083)+float3(.016,.029,.035)*gritNoise(world.xz*.048);
    [branch] if(fog>=.99) return float4(shroud,1);
    int m=int(tint.a+.5);
    int arena=int(sun.w+.5);
    bool mech=params.x==1.;
    bool sea=params.x==2.;
    bool water=false;
    bool deck=!mech && !sea && m==16;
    float3 N=normalize(n.xyz);
    float3 geometric=N;
    float film=0.;
    float3 L=sun.xyz;
    float3 V=normalize(eye.xyz+(lens.xyz-world)*lens.w);
    float3 base=tint.rgb,emission=float3(0,0,0);
    float spec=.055, gloss=32.,ao=max(.2,n.w);
    float2 p=world.xz;
    float2 q=p+world.y*float2(.37,.84);
    float detail=1.-smoothstep(.21,.88,metresPerPixel);
    float grain=(gritNoise(q*1.67)-.5)*detail;
    float stains=lerp(.28+.44*gritNoise(q*.018),.45*gritNoise(q*.065)+.3*gritNoise(q*.27)+.25*gritNoise(q*1.25),detail);
    if(params.x==6.) {
        float r=length(p);
        float2 planeLines=abs(frac(p*.5)-.5);
        float v=band(.5-max(planeLines.x,planeLines.y),.002);
        float a=atan2(p.x,p.y);
        float3 studio=lerp(float3(.029,.092,.127),float3(.004,.012,.023),smoothstep(3.,21.,r));
        studio+=float3(.008,.04,.05)*v;
        studio+=float3(.025,.35,.47)*(band(r-8.,.028)+.42*band(r-8.28,.018)
            +step(.75,cos(a*120.))*band(r-8.68,.22)*.68);
        studio*=.43+.57*shadowAt(world,N);
        studio*=.6+.4*smoothstep(0.,6.,r);
        return float4(pow(max(studio,.001),.47),1);
    }
    if(mech) {
        spec=.33; gloss=44.;
        if(m==1 || m==2 || m==3 || m==16) {
            base=float3(.014,.019,.025);
            spec=m==1?.11:.044;
        }
        if(m==4) base*=.43;
        if(m==7) {base*=.74; spec=.64;}
        if(m==13 || m==17) emission=base*2.9;
        if(m==21) {emission=base*.36; spec=.65;}
        if(m==0 || m==6 || m==4 || m==7) {
            float3 face=abs(localNormal);
            float2 uv=face.y>.65?localPos.xz:face.z>face.x?localPos.xy:localPos.zy;
            float patina=gritNoise(uv*1.13);
            float scuffs=gritNoise(uv*float2(.89,6.42));
            float close=1.-smoothstep(.08,.34,metresPerPixel);
            float chipped=smoothstep(.68,.91,.58*scuffs+.42*patina)*close;
            base=lerp(base*(.9+.23*patina),float3(.315,.331,.358),chipped*.47);
            gloss=53.+38.*patina;
            spec*=.73+.37*patina;
        }
        base*=1.16;
        emission+=max(0.,params.y)*float3(.4,.13,.04);
    } else if(m==254 && params.x==0.) {
        base=channel(p,32.*n.w,arena,stains,N,water);
        spec=water?.127:.12;
        gloss=water?275.:38.;
        ao=1.;
        markings(p,base,emission,ao,N,water);
    } else if(sea) {
        base=channel(p,32.,arena,stains,N,water);
        spec=.13;
        gloss=136.;
        ao=1.;
    } else {
        if(m==1) base*=.55;
        if(m==2) {base*=.81;spec=.32;}
        if(m==4) {base*=.17;spec=.22;}
        if(m==5) emission=float3(1.7,.84,.3);
        if(m==6) emission=float3(.75,1.3,1.8);
        if(m==7) emission=float3(2.,.04,.01);
        if(m==8) emission=float3(.02,1.3,.42);
        if(m==9) emission=float3(1.4,.48,.015);
        if(m>=5 && m<=9) base*=.09;
        if(m==10 || m==12) {base=float3(.042,.095,.134);spec=.63;}
        if(m==11) emission=float3(.75,.43,.19);
        if(m==15) emission=base*2.2;
        if(deck) {
            Surface ground;
            terrain(ground,p,arena,stains,grain,N,world.y);
            roads(ground,p,arena,stains,detail,grain);
            settle(ground,p,stains,grain);
            base=ground.albedo;
            film=ground.wet;
            float2 slope=ground.slope*(1.-film*.96);
            N=normalize(N-float3(slope.x,0.,slope.y));
            spec=lerp(.068,.58,film);
            gloss=lerp(14.+38.*(1.-ground.rough),148.,film);
            markings(p,base,emission,ao,N,false);
        }
        if(!deck) base*=.85+.29*stains+.097*grain;
        if(params.x==0. && (m==13 || m==14)) {
            float3 face=abs(localNormal);
            float2 uv=face.y>.66?world.xz:face.x>face.z?world.zy:world.xy;
            float2 brick=uv*float2(1.25,2.1);
            brick.x+=floor(brick.y)*.5;
            float seam=max(abs(frac(brick.x)-.5),abs(frac(brick.y)-.5));
            float3 grit=relief(uv*1.73);
            if(m==14) base=lerp(base,float3(.26,.112,.057),(.9-smoothstep(.35,.52,seam))*.57);
            base*=.69+.38*grit.x+.21*stains;
            N=normalize(N+float3(grit.y,grit.z,grit.y)*.09);
        }
        if(params.x==3. && abs(params.w)>.5 && m<=3) {
            float3 face=abs(localNormal);
            float2 uv=face.y>.65?localPos.xz:face.z>face.x?localPos.xy:localPos.zy;
            float2 seam=abs(frac((uv+float2(.127,.321))/float2(3.12,1.86)+.5)-.5);
            float joint=1.-smoothstep(.006,.069,min(seam.x,seam.y));
            float wear=.46*gritNoise(uv*.38)+.54*gritNoise(uv*float2(3.9,.27));
            float patina=smoothstep(.65,.97,wear+joint*.18);
            base=lerp(base*(.69+.52*wear-.31*joint),float3(.28,.11,.041),patina*.47);
            spec=m==2?.29:.11;
        }
        if(params.x==5. && m==3 && tint.r>.5) {
            spec=.97; gloss=56.;
            emission+=.15*base;
        }
    }
    if(params.x==3. && params.w<0.) {
        // Powered-down buildings retain some paint, with cold windows and unlit lamps.
        if(dot(emission,emission)>.001) base=float3(.023,.037,.053);
        emission=float3(0.,0.,0.);
        base=.55*lerp(base,dot(base,float3(.21,.72,.07)),.42);
    }
    // The fractional part carries hull damage. Keep the integer paint mode.
    if((params.x==1. || params.x==3.) && params.w>0. && frac(params.w)>0.) {
        float damage=2.5*frac(params.w);
        float2 uv=localPos.xz+localPos.y*float2(.57,.84);
        float gouge=gritNoise(uv*.54);
        float grit=gritNoise(uv*2.35);
        float soot=smoothstep(.61-.32*damage,.84-.24*damage,.78*gouge+.22*grit);
        float chips=smoothstep(.73,.88,grit)*soot;
        base=lerp(base,float3(.014,.012,.013),.90*soot);
        base=lerp(base,float3(.36,.34,.29),chips*.61);
        emission*=1.-.79*soot;
        spec*=1.-.82*soot+.78*chips;
    }
#ifdef TC_DXR
    float sunlight=dxrSun(world,geometric,L,ao);
#else
    float sunlight=shadowAt(world,geometric);
#endif
    float lambert=max(0.,dot(N,L));
    float shine=pow(max(0.,dot(N,normalize(L+V))),gloss)*spec;
    float edge=pow(1.-clamp(dot(N,V),0.,1.),4.);
    // Hemisphere lighting picks up cool skylight and a smaller warm bounce
    // from the local soil. Keep the shadow bias on the unperturbed surface.
    bool cold=arena==2 || arena==4;
    float3 bounce=arena==5 || arena==1?float3(.271,.174,.098):
                arena==3?float3(.108,.149,.063):float3(.136,.134,.152);
    float3 sky=lerp(bounce,cold?float3(.358,.458,.637):float3(.326,.412,.527),
                 clamp(N.y*.62+.48,0.,1.));
    float3 direct=cold?float3(1.09,1.05,.966):float3(1.32,1.088,.818);
    // Project the wind-driven cloud map along the sun vector. Broad soft
    // bands cross roofs, roads and water together, with small sunbreaks
    // travelling through the shadow of a slower, higher layer.
    float irradiance=1.;
    if(weather.x>.001) {
        float2 ray=p-world.y*L.xz/max(.1,L.y);
        float2 air=ray-front.xy;
        float veil=.58*gritNoise(air*.0091)+.26*gritNoise((air+.39*front.xy)*.018)+
                   .16*gritNoise(air*.036-.17*front.xy);
        float cloud=smoothstep(.525,.737,veil+.495*(weather.x-.25));
        float sunbreak=1.-smoothstep(.20,.42,veil);
        irradiance=lerp(1.11,.34,cloud)+.31*sunbreak*weather.y;
        sky*=lerp(float3(1.,1.,1.),float3(.895,.969,1.08),cloud);
        direct=lerp(direct,float3(1.08,1.11,1.19),.66*cloud);
        // Accumulation on roofs and exposed machinery follows up-facing
        // geometry. Leave team paint legible and avoid covering the water.
        if(!deck && !sea && m!=254 && params.x!=7. && params.x!=5. && weather.z>.04) {
            float flake=smoothstep(.09,.92,weather.z+.59*(stains-.51));
            float cap=flake*smoothstep(.71,.985,geometric.y);
            cap*=params.x==0.?.73:.45;
            base=lerp(base,float3(.665,.771,.87)*(.91+.18*stains),cap);
            spec*=1.-.69*cap;
        }
    }
    float3 result=(sky*base+direct*(lambert*base+shine)*sunlight*irradiance)*ao+emission;
    if(film>.001) {
        float3 skyFilm=lerp(float3(.116,.188,.259),float3(.24,.35,.459),clamp(irradiance,0.,1.));
        float fresnel=pow(1.-max(0.,dot(N,V)),3.);
        result=lerp(result,skyFilm*(.58+.42*sunlight)*ao+emission,film*(.29+.48*fresnel));
    }
    if(!deck && !sea && m!=254 && spec>.095) {
        float3 R=reflect(-V,N);
        float horizon=smoothstep(-.21,.38,R.y);
        float3 env=lerp(bounce*.68,float3(.49,.666,.866),horizon);
#ifdef TC_DXR
        if(spec>.3) env=dxrReflection(world+geometric*.032,R,env);
#endif
        float fresnel=pow(1.-clamp(dot(N,V),0.,1.),4.);
        result+=env*spec*(.09+.61*fresnel)*ao*(.49+.51*sunlight);
    }
#ifdef TC_DXR
    if(water || film>.04) result=dxrWater(world,N,V,result,film);
#endif
    if(mech) result+=float3(.26,.39,.5)*edge*.26;
    if(params.x==3.) result+=max(0.,params.y)*float3(.51,.16,.07);
    if(params.x==4.) {
        float3 c=params.y>.5?float3(.03,1.,.51):float3(1.,.075,.03);
        result=lerp(result*.55,c,.33+.17*sin(world.y*7.)+.31*edge);
    }
    if(!mech && !sea) {
        float border=max(abs(p.x),abs(p.y));
        result=lerp(result,result*float3(.50,.61,.68)+float3(.009,.021,.036),
                   smoothstep(grid.x-1.,grid.x+28.,border));
    }
    // Let the background geometry disappear into the same horizon on
    // ultrawide displays and at the corners of the battlefield.
    float horizon=smoothstep(grid.x+45.,grid.x+534.,max(abs(p.x),abs(p.y)));
    result=lerp(result,float3(.014,.034,.052),params.x==7.?1.:horizon);
    float2 screen=input.clipXYW.xy*(.5/clipW);
    result*=1.-.34*dot(screen,screen);
    // Gentle highlight roll-off with a blue-black toe.
    result=max(float3(.002,.002,.002),result-.008);
    result=result*(1.39+.22*result)/(1.+.87*result);
    float3 display=pow(result,float3(.47,.47,.47));
    // Keep stale terrain readable, then close the unexplored edge entirely.

    float grey=dot(display,float3(.24,.65,.11));
    float3 memory=lerp(display,grey,.60)*float3(.36,.44,.55)+float3(.018,.035,.042);
    display=lerp(display,memory,smoothstep(.0,.64,fog));
    return float4(lerp(display,shroud,smoothstep(.64,.99,fog)),1);
}
