// Material of one pixel before lighting. Colors are linear albedo, the
// slopes are analytic, and roughness follows the usual perceptual scale.
struct Finish {
    vec3 base;
    vec3 glow;
    vec3 normal;
    float rough;
    float metal;
    float ao;
    float film;     // water standing on the surface
    float grain;    // wear, reused by snow and soot
};

// Weathered concrete and chipped brick. Texture coordinates stay in metres
// across separately modelled pillars, lintels and shattered parapets.
void masonry(inout Finish f,int material) {
    vec2 uv=faceUV(spot,abs(f.normal));
    vec3 stains=relief(uv*vec2(.73,.137));
    vec3 pores=relief(uv*1.73);
    vec3 scar=relief(uv*.2+V2(pores.x*.07));
    float bare=smoothstep(.38,.72,.68*scar.x+.22*pores.x+.1*stains.x);
    float mortar=0.;
    if(material==14) {
        vec2 brick=uv*vec2(1.25,2.1);
        brick.x+=floor(brick.y)*.5;
        float seam=max(abs(fract(brick.x)-.5),abs(fract(brick.y)-.5));
        mortar=smoothstep(.38,.51,seam)*resolved(.9);
        vec3 clay=vec3(.235,.090,.056)*(.72+.50*hash(floor(brick)));
        f.base=mix(f.base,mix(clay,vec3(.235,.225,.200),.69*mortar),bare);
    }
    float soot=smoothstep(.42,.82,.59*stains.x+.25*scar.x+.16*pores.x);
    float fissure=1.-smoothstep(.008,.045+footing*.07,abs(scar.x-.49));
    // Rain leaves long dark runs below every ledge.
    float runs=smoothstep(.50,.85,noise(uv*vec2(1.9,.09))*.7+.3*stains.x);
    f.base*=1.10-.40*soot+.24*(pores.x-.5)-.42*fissure-.20*runs;
    vec2 slope=.12*pores.yz*resolved(.6)+.05*stains.yz+scar.yz*(fissure*.26+.053*mortar);
    f.normal=normalize(f.normal-faceSlope(slope,abs(f.normal)));
    f.rough=.88;
}

// Coated steel panels of buildings and vehicles. Model coordinates make oil
// streaks, chips, seams and fasteners move with a swinging turret or with a
// structure rising out of the building site.
void cladding(inout Finish f,int m,float strength) {
    vec2 uv=faceUV(local,facing);
    vec2 coord=uv+vec2(.127,.321);
    float bulk=m==0?1.0f:0.0f;
    vec2 pitch=vec2(3.12,1.86)*(m==0?1.52f:1.0f);
    vec2 cell=floor(coord/pitch+V2(.5));
    vec2 seam=(coord/pitch-cell)*pitch;
    float joint=.5*min(pitch.x-2.*abs(seam.x),pitch.y-2.*abs(seam.y));
    float panel=hash(cell+V2(m==0?11.0f:3.0f));
    float fine=resolved(.62);
    float crease=band(joint,.020)*(.35+.65*fine);
    float rivet=band(length(abs(seam)-.5*pitch+V2(.17)),.045)*fine*(1.-bulk);
    vec3 patina=relief(uv*vec2(1.31,.62));
    float drip=noise(uv*vec2(3.4,.24));
    float wear=.42*noise(uv*.38)+.33*patina.x+.25*drip;
    float grime=1.-smoothstep(.05,3.4,local.y+1.1*wear);
    float rim=(1.-smoothstep(.02,.19,joint))*(1.-bulk);
    float scrape=smoothstep(.57,.80,noise(uv*vec2(.53,8.))+.16*rim)*(1.-bulk);
    float chip=smoothstep(.66,.94,.34*rim+.36*scrape+.42*patina.x)*fine;
    f.base*=1.+strength*(.34*(panel-.5)+.52*(wear-.5));
    f.base=mix(f.base,f.base*vec3(.42,.38,.35),.62*grime*strength);
    // Rust bleeds out of the lower seams. Chips show the primer and steel.
    float oxidation=smoothstep(.62,.86,wear+.10*grime+.14*crease+.16*(patina.x-.5));
    f.base=mix(f.base,vec3(.115,.050,.024),oxidation*strength*.40*(1.-.6*bulk));
    f.base=mix(f.base,vec3(.27,.28,.29),chip*.55);
    f.metal=mix(f.metal,.85,chip*.7);
    f.rough=clamp(f.rough+.16*(wear-.5)+.14*grime+.10*oxidation-.12*chip,.16,.95);
    f.base*=1.-.60*crease;
    f.base+=vec3(.040,.043,.046)*(rivet+.6*rim*fine);
    f.grain=wear;
    f.normal=embossed(f.normal,faceSlope(patina.yz*vec2(1.31,.62)*(.016+.02*bulk),facing));
}

// Leaf clusters, evergreen fans, grass and bark use the same material IDs
// on every renderer. Use world coordinates so neighbouring sprays share
// broad patches of sun and small veins fade before they start to shimmer.
void vegetation(inout Finish f,int m) {
    vec2 p=toWind(spot.xz);
    if(m==21) {
        vec3 bark=relief(vec2((p.x+.38*p.y)*2.1,spot.y*.37)+V2(f.grain*.69));
        f.base*=.61+.62*bark.x;
        f.normal=normalize(f.normal-vec3(.8,0.,.6)*(.27*bark.y*resolved(.62)));
        f.rough=.95;
        return;
    }
    bool needle=m==19;
    vec2 uv=p+spot.y*vec2(.57,-.84);
    vec3 canopy=relief(uv*(needle?1.31f:.91f));
    float light=.61*canopy.x+.39*f.grain;
    float fine=resolved(.63);
#ifndef TC_LITE
    vec3 vein=relief((p.yx+spot.y*vec2(.76,.38))*vec2(2.42,1.67)+V2(.31*canopy.x));
    light+=fine*.39*(vein.x-.5);
    canopy.yz+=fine*.47*vein.zy;
#endif
    float tips=smoothstep(.35,.76,light);
    float cavity=1.-smoothstep(.20,.56,light);
    f.base*=mix(vec3(.58,.65,.63),vec3(1.35,1.26,1.08),tips);
    f.ao*=1.-.39*cavity;
    f.rough=needle?.84f:.71f;
    vec2 slope=fromWind(canopy.yz);
    vec3 reliefNormal=vec3(slope.x,dot(canopy.yz,vec2(.57,-.84)),slope.y);
    reliefNormal-=f.normal*dot(f.normal,reliefNormal);
    f.normal=normalize(f.normal-reliefNormal*((m==20?.09f:.28f)*resolved(1.08)));
    f.grain=light;
}

// The same fracture cuts across the summit and the wall. Oblique world
// coordinates avoid projection changes at a rounded edge. Analytic slopes
// disturb the normal without sampling derivatives inside a material branch.
void bedrock(inout Finish f,int arena) {
    vec2 p=toWind(spot.xz);
    vec3 chips=relief((p+spot.y*vec2(.52,-.81))*.76);
    vec3 strata=relief(vec2(p.x*.23+spot.y*.12,p.y*.064+spot.y*.69));
    float grain=.53*chips.x+.47*strata.x;
    float wall=1.-smoothstep(.42,.91,f.normal.y);
    float sediment=(arena==1 || arena==5 || arena==13)?1.0f:.54f;
    float level=spot.y*.49+p.x*.051+.72*f.grain+.18*grain;
    float bed=fract(level);
    float seam=(1.-smoothstep(.0,.13+.24*footing,min(bed,1.-bed)))*wall*sediment;
    float tone=hash(vec2(floor(level),7.1));
    f.base*=1.+.62*(grain-.5)+.46*(f.grain-.5)+wall*sediment*.42*(tone-.5);
    f.base*=1.-.49*seam;
    vec2 slope=chips.yz*.34+strata.yz*vec2(.12,.044);
    float vertical=dot(chips.yz,vec2(.52,-.81))*.34+.32*strata.z;
#ifndef TC_LITE
    // Recessed joints, with small highlights where the exposed lip catches light.
    vec2 fault=(p+spot.y*vec2(.18,-.21))*vec2(.22,.31)+vec2(.19*grain,.18*f.grain);
    vec2 cell=floor(fault);
    vec2 offset=fract(fault);
    float nearD=8.,farD=8.,blockTint=0.;
    vec2 slopeDir=V2(0.);
    // The nearest pair of fracture centres defines a straight joint.
    // Warping it with the fine grain chips away at both edges.
    for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x) {
        vec2 tile=vec2(float(x),float(y));
        float seed=hash(cell+tile);
        vec2 delta=tile+V2(.15)+.70*vec2(seed,fract(38.1*seed))-offset;
        float d=dot(delta,delta);
        farD=min(farD,max(nearD,d));
        if(d<nearD) {
            nearD=d;
            slopeDir=delta;
            blockTint=seed;
        }
    }
    float edge=farD-nearD;
    float fissure=(1.-smoothstep(.0,.068+.12*footing,edge))*smoothstep(.16,.67,f.grain);
    float lip=1.-smoothstep(.0,.07,abs(edge-.10));
    float detail=resolved(.64);
    vec3 grit=relief((p+spot.y*vec2(-.83,.41))*1.56);
    f.base*=1.+detail*(.40*(grit.x-.5)+.36*(blockTint-.5)+.11*lip-.54*fissure);
    f.ao*=1.-.34*fissure*detail;
    slope+=detail*(.21*grit.yz+.84*fissure*slopeDir);
    vertical+=detail*.21*dot(grit.yz,vec2(-.83,.41));
#endif
    vec2 horizontal=fromWind(slope);
    vec3 gradient=vec3(horizontal.x,vertical,horizontal.y);
    gradient-=f.normal*dot(f.normal,gradient);
    f.normal=normalize(f.normal-gradient*resolved(1.6));
    f.rough=.94-.16*grain;
    f.grain=grain;
}

// Exposed rock. Bedding planes run level through neighboring outcrops and
// the softer strata have weathered back.
void outcrop(inout Finish f,int arena) {
    vec2 uv=faceUV(spot,abs(f.normal));
    vec3 rough_=relief(uv*.62);
    vec3 pits=relief(uv*1.9+V2(rough_.x));
    if(arena==1) {
        float level=spot.y*.55+1.25*noise(spot.xz*.07)+.35*rough_.x;
        float bed=fract(level);
        float ledge=1.-smoothstep(0.,.16,bed);
        float tone=hash(vec2(floor(level),7.1));
        float side=1.-smoothstep(.55,.9,f.normal.y);
        f.base*=mix(1.,.78+.42*tone,side);
        f.base*=1.-.42*ledge*side;
        f.base=mix(f.base,f.base*vec3(.80,.68,.62),side*smoothstep(.55,.8,noise(uv*vec2(.8,.07))));
    }
    f.base*=vec3(.74,.70,.70)+V3(.34*rough_.x+.18*(pits.x-.5));
    f.normal=normalize(f.normal-faceSlope(.42*rough_.yz*.62+.10*pits.yz*resolved(.5),abs(f.normal)));
    f.rough=.90;
}
