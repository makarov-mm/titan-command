// The same soil ends up in the ruts and on the running gear.
vec3 localClay(int arena) {
    if(arena==6) return vec3(.115,.059,.030);
    if(arena==7) return vec3(.138,.072,.036);
    if(arena==8) return vec3(.082,.084,.057);
    if(arena==9) return vec3(.10,.10,.099);
    if(arena==10) return vec3(.164,.089,.036);
    if(arena==11) return vec3(.271,.215,.136);
    if(arena==12) return vec3(.128,.087,.063);
    if(arena==13) return vec3(.334,.216,.122);
    if(arena==14) return vec3(.056,.035,.017);
    if(arena==15) return vec3(.15,.24,.31);
    if(arena==16) return vec3(.076,.073,.047);
    return arena==2?vec3(.215,.235,.255):arena==3?vec3(.058,.040,.026):
           arena==1?vec3(.180,.090,.050):arena==5?vec3(.250,.172,.105):vec3(.105,.088,.070);
}

// Ground detail is in metres, continuous across terrain chunks. High
// octaves fade as the projected footprint of a pixel grows.
struct Surface {
    vec3 albedo;
    vec2 slope;
    float wet;
    float rough;
    float paved;
    float retention;
};

// Water collects first where the slab or road crown is low. Lowering the
// water line shrinks each individual pool before the damp film dries.
void settle(inout Surface s,vec2 p,float broad,float grit) {
    float depth=scene.weather.z, wetness=scene.weather.w;
    float paved=s.paved;
    if(wetness>.001) {
        float basin=.53*noise(p*.089)+.24*noise(p*.342)+.23*broad+.052*grit;
        // Stable catchments give every piece of pavement a drying curve.
        // The same locations darken, lose roughness and reflect the sky.
        // No camera-relative or moving cloud noise enters the water level.
        float drying=paved*(1.-depth);
        float catchment=noise(p*.041+V2(.32*broad));
        float hold=clamp(1.48*(catchment-.5)+.92*(basin-.5)+s.retention,-1.,1.);
        wetness+=drying*hold*wetness*(1.-wetness);
        float level=.925-.42*wetness;
        float pool=smoothstep(level-.021,level+.024,basin);
        float fill=pool*wetness*(.38+.61*paved);
        float damp=wetness*(.36+.44*paved+.19*pool);
        s.albedo*=1.-.45*damp;
        s.wet=max(s.wet,damp*.37+fill*.65);
        s.rough*=1.-.49*damp;
        // A short expanding capillary wave breaks up each sky reflection.
        if(scene.front.z>.02 && pool>.01) {
            vec2 tile=floor(p*.57);
            vec2 q=fract(p*.57)-V2(.5);
            float age=fract(scene.eye.w*2.35+hash(tile));
            float rim=length(q)-age*.46;
            float wave=(1.-smoothstep(.012,.065,abs(rim)))*(1.-age);
            s.slope+=q*(wave*pool*scene.front.z*.86);
        }
    }
    if(depth>.001) {
        vec3 drift=relief(.152*p+V2(broad*.31));
        float layer=depth+.55*(drift.x-.5)+.46*(broad-.5)+.16*grit;
        // Thin powder on the tarmac leaves markings visible. Deeper drifts
        // linger on soft ground after the road has thawed.
        float cover=smoothstep(.04,.77,layer-.31*paved)*smoothstep(0.,.26,depth);
        cover*=1.-.24*paved;
        vec3 snow=mix(vec3(.57,.66,.77),vec3(.84,.88,.93),.35*drift.x+.65*broad);
        s.albedo=mix(s.albedo,snow*(.97+.10*grit),cover);
        s.slope=mix(s.slope,drift.yz*.13,cover);
        s.wet*=1.-.95*cover;
        s.rough=mix(s.rough,.78,cover);
    }
}

// Scattered fragments, at most one per cell. The offset, size and presence
// of each one is random, and the warped domain hides the lattice.
// Returns coverage, contact shadow and the slope of the rounded top.
vec4 fragments(vec2 p,float pitch,float presence,float radius) {
    vec2 q=p/pitch;
    vec2 id=floor(q);
    float seed=hash(id+V2(3.7));
    if(seed>presence) return V4(0.);
    float twist=hash(id+vec2(41.3,7.9)),size=radius*(.45+.55*hash(id+vec2(9.1,63.7)));
    vec2 off=(q-id-V2(.5)-.36*vec2(twist-.5,seed/presence-.5)*2.)*pitch;
    // Irregular outline from two chamfered axes.
    vec2 turned=vec2(off.x*cos(6.3*twist)+off.y*sin(6.3*twist),off.y*cos(6.3*twist)-off.x*sin(6.3*twist));
    vec2 r=abs(turned)*vec2(1.,1.25+.6*twist);
    float d=max(max(r.x,r.y),.74*(r.x+r.y))-size;
    float cover=1.-smoothstep(-.5*footing,.5*footing+.04,d);
    vec2 lee=off+scene.sun.xz*(.55*size);
    float shade=(1.-smoothstep(.1*size,1.25*size+footing,length(lee)))*(1.-cover);
    return vec4(cover,shade,off/max(size,.05)*cover);
}

// Slab seams are deepened on the unlit edge. Concrete spalls and grit fade
// into the damp patches, leaving a smooth film over the lowest surfaces.
void hardstand(inout Surface s,vec2 p,vec3 grain,vec3 fine,float mottling,bool pier) {
    vec2 uv=(p+V2(.15))/7.5;
    vec2 cell=floor(uv+V2(.5));
    float slab=hash(cell);
    vec2 joint=(uv+V2(.5)-cell-V2(.5))*7.5;
    bool upright=abs(joint.x)<abs(joint.y);
    float seam=upright?joint.x:joint.y;
    float width=.05+.5*footing;
    // Coverage keeps a joint thinner than a pixel from growing with distance.
    float groove=(1.-smoothstep(.3*width,width,abs(seam)))*min(1.,.055/footing+.12);
    float lip=1.-smoothstep(.05,.42+width,abs(seam));
    float grade=.36*mottling+.30*noise(p*.107)+.16*grain.x;
#ifdef TC_LITE
    float edge=.65*lip;
    grade+=.09;
#else
    float edge=lip*(.35+.65*noise(p*.9));
    grade+=.18*noise(p*.023);
#endif
    // Recast slabs are paler, older ones have darkened with rubber and oil.
    s.albedo=pier?vec3(.238,.234,.224):vec3(.208,.212,.196);
    s.albedo*=.90+.14*slab+(slab>.90?.10f:0.0f)-(slab<.08?.10f:0.0f);
    s.albedo*=.80+.42*grade;
    // Broad weathering ignores the joints and ties the yard together.
    float grime=smoothstep(.40,.86,.46*noise(p*.017)+.32*noise(p*.047+V2(3.1))+.22*grain.x);
    s.albedo*=mix(V3(1.),vec3(.62,.60,.57),grime);
    s.albedo*=1.-.13*edge;
    s.albedo*=1.-.62*groove;
    s.slope+=(upright?vec2(1,0):vec2(0,1))*(.16*sign(seam)*(lip-groove));
#ifndef TC_LITE
    // Settled slabs crack from one joint to the next. The mask changes from
    // slab to slab, so a crack cannot continue through a whole yard.
    BRANCH if(hash(cell+V2(5.3))>.78) {
        vec3 fault=relief(.16*p+V2(slab*37.)+V2(grain.x*.05));
        float crack=1.-smoothstep(.003,.010+.05*footing,abs(fault.x-.52));
        s.albedo*=1.-.42*crack;
        s.slope+=crack*fault.yz*.3;
    }
#endif
    // Oil below parked machinery.
    float oil=smoothstep(.72,.86,.72*noise(p*.19+V2(4.7))+.28*grain.x);
    s.albedo*=1.-.36*oil;
    s.rough=.80-.34*oil;
    s.wet=smoothstep(.70,.78,grade-.08*slab+.12*noise(p*.28))*.18;
}

void terrain(inout Surface s,vec2 p,int arena,float broad,vec3 geometry) {
    vec2 uv=toWind(p);
    vec3 wide=relief(uv*.053);
    vec3 grain=relief(p*.51+V2(wide.x*.47));
    // The two finest octaves are skipped where a pixel would average them.
    float close=resolved(.75), nearest=resolved(.32);
    vec3 fine=vec3(.5,0.,0.), grit=fine;
    BRANCH if(close>0.) fine=mix(fine,relief(uv*1.71+V2(grain.x*.29)),close);
#ifndef TC_LITE
    BRANCH if(nearest>0.) grit=mix(grit,relief(p*4.3+V2(fine.x)),nearest);
#endif
    float mottling=.52*wide.x+.29*broad+.19*grain.x;
    float grad=1.-geometry.y;
    s.slope=V2(0.);
    s.wet=0.;
    s.rough=.86;
    s.paved=0.;
    s.retention=0.;
    if(arena==6 || arena==8 || arena==9) {
        // Iron stains, flood silt and successive repairs break up the paved blocks.
        hardstand(s,p,grain,fine,mottling,false);
        vec3 deposit=relief(p*vec2(.085,.044)+V2(.35*wide.x));
        float deposition=smoothstep(.39,.73,.60*deposit.x+.26*broad+.14*grain.x);
        if(arena==6) {
            vec3 runoff=relief(p*vec2(.48,.068)+V2(.26*grain.x));
            float oxide=smoothstep(.38,.73,.46*deposition+.39*runoff.x+.15*fine.x);
            s.albedo*=vec3(.62,.60,.59);
            s.albedo=mix(s.albedo,vec3(.208,.067,.024)*(.68+.74*grain.x),oxide*.85);
            float ash=smoothstep(.53,.87,.27*grain.x+.58*wide.x+.15*fine.x);
            s.albedo*=1.-ash*.67;
            s.slope+=.16*runoff.yz*oxide;
            s.wet+=.14*ash;
        } else if(arena==8) {
            vec3 silt=mix(vec3(.095,.077,.044),vec3(.072,.103,.042),wide.x);
            float tide=smoothstep(.37,.69,.36*mottling+.54*deposit.x+.1*fine.x);
            s.albedo=mix(s.albedo*vec3(.66,.77,.73),silt*(.58+.76*grain.x),tide);
            s.wet+=.36*deposition;
            s.rough-=.16*deposition;
            s.slope+=.19*grain.yz*tide;
        } else {
            // Different paving contracts on neighbouring blocks. Aggregate
            // and repair seams stay visible even under a thin film of rain.
            vec2 lot=floor((p-vec2(117.,27.))/vec2(50.,40.));
            float age=hash(lot);
            vec3 recast=mix(vec3(.66,.72,.81),vec3(1.,1.02,1.04),age);
            s.albedo*=recast*(1.-.18*deposition);
            vec4 rubble=fragments(p+V2(.86*wide.x),2.1,.28*deposition,.41);
            s.albedo=mix(s.albedo*(1.-.66*rubble.y),vec3(.077,.081,.090),rubble.x);
            s.slope+=.77*rubble.zw;
        }
        s.paved=arena==8?.43f:.88f;
        s.slope+=.061*grain.yz;
    } else if(arena==7) {
        // Broken ribbons of fallen leaves over olive grass and shaded humus.
        vec3 mat=relief(p*vec2(.29,.14)+V2(wide.x*.60));
        float grass=smoothstep(.37,.69,.54*mat.x+.34*broad+.12*fine.x);
        s.albedo=mix(vec3(.147,.075,.037),vec3(.162,.168,.061),grass);
        float litter=smoothstep(.39,.70,.58*wide.x+.22*mat.x+.20*fine.x);
        vec4 leaves=fragments(p+V2(.65*mat.x),.96,.21+.71*litter,.34);
        vec3 fallen=mix(vec3(.32,.058,.012),vec3(.61,.286,.041),grain.x);
        s.albedo=mix(s.albedo,fallen,.38*litter+.60*leaves.x);
        s.albedo*=(.73+.56*mottling)*(1.-.42*leaves.y);
        s.slope=.24*grain.yz+.14*mat.yz+.42*leaves.zw;
    } else if(arena==10) {
        // Two farms on either side of the road. Furrows turn with the
        // field, stopping at grass margins and tractor headlands.
        vec2 plot=(p-vec2(130.,36.))/vec2(100.,80.);
        vec2 cell=floor(plot);
        float variety=hash(cell+V2(3.));
        bool rotated=hash(cell+V2(61.))>.5;
        vec2 rows=rotated?p.yx:p;
        vec2 delta=(V2(.5)-abs(fract(plot)-V2(.5)))*vec2(100.,80.);
        float margin=smoothstep(.9,4.4,min(delta.x,delta.y)+1.4*(grain.x-.5));
        float run=rows.x+.33*sin(rows.y*.063)+.11*grain.x;
        float phase=run*4.3;
        float furrow=sin(phase)*resolved(1.46);
        float rut=abs(abs(fract(run/19.)-.5)*19.-1.55);
        float lane=1.-smoothstep(.20,.60,rut);
        vec3 crop=variety<.23?vec3(.163,.088,.041):variety<.49?vec3(.118,.153,.049):
                  mix(vec3(.41,.234,.058),vec3(.52,.377,.118),wide.x);
        crop*=(.80+.42*grain.x+.15*furrow-.25*lane)*(.70+.56*broad);
        s.albedo=mix(vec3(.095,.114,.039)*(.74+.55*fine.x),crop,margin);
        s.slope=.20*grain.yz+.13*fine.yz+margin*vec2(rotated?0.0f:1.0f,rotated?1.0f:0.0f)*
                (.26*cos(phase)*resolved(1.46));
        s.rough=.94;
    } else if(arena==11) {
        // The coastal apron is level. Vegetation thickens into higher,
        // sheltered ground, while coral fragments collect on the dry sand.
        float cover=smoothstep(.41,.68,.4*wide.x+.3*broad+.24*grain.x+.06*fine.x+.13*min(1.,spot.y));
        vec3 sand=mix(vec3(.42,.32,.187),vec3(.63,.53,.352),mottling);
        vec3 scrub=mix(vec3(.048,.108,.042),vec3(.134,.202,.057),fine.x);
        vec4 coral=fragments(p+V2(wide.x),2.25,.25*(1.-cover),.44);
        s.albedo=mix(sand,scrub,cover)*(.83+.31*grain.x)*(1.-.48*coral.y);
        s.albedo=mix(s.albedo,vec3(.27,.204,.149),coral.x);
        s.slope=(.18+.23*cover)*grain.yz+.11*wide.yz+.65*coral.zw;
    } else if(arena==12 || arena==14) {
        // Fallen petals on short turf or dark pine duff under mossy boulders.
        float fringe=smoothstep(.35,.71,.56*wide.x+.37*broad+.13*fine.x);
        vec3 moss=relief(.64*p+V2(.83*grain.x));
        float growth=smoothstep(.34,.63,.36*moss.x+.48*mottling+.16*grit.x+.13*grad);
        vec3 turf=arena==12?vec3(.108,.149,.046):vec3(.041,.084,.033);
        vec3 loam=arena==12?vec3(.146,.117,.075):vec3(.095,.062,.032);
        vec4 flake=fragments(p+V2(.56*moss.x),.77,.16+.79*fringe,.29);
        vec3 fleck=arena==12?mix(vec3(.71,.219,.308),vec3(.97,.766,.75),fine.x):
                             mix(vec3(.129,.082,.041),vec3(.278,.193,.085),fine.x);
        // Keep the large clearings readable beneath the fine grass blades.
        vec3 blades=relief(uv*vec2(1.84,.77)+V2(.42*moss.x));
        growth=.55*growth+.45*smoothstep(.28,.64,.65*wide.x+.35*broad);
        s.albedo=mix(loam,turf,growth)*(.58+.48*broad+.29*moss.x+.12*blades.x);
        s.albedo=mix(s.albedo,fleck,(arena==12?.32:.61)*flake.x+.012*fringe)*(1.-.22*flake.y);
        s.slope=.14*grain.yz+.14*moss.yz+.14*fromWind(blades.yz)+.19*flake.zw;
        s.rough=.95;
    } else if(arena==16) {
        // Cracked concrete in the abandoned courtyards, grass in the joints.
        hardstand(s,p,grain,fine,mottling,false);
        vec2 seams=abs(fract(p/5.+V2(.5))-V2(.5))*5.;
        float split=1.-smoothstep(.10,.51,min(seams.x,seams.y));
        float cover=smoothstep(.41,.70,.41*wide.x+.33*broad+.26*grain.x+.16*split+.15*grad);
        vec3 weed=mix(vec3(.05,.074,.022),vec3(.187,.174,.059),fine.x);
        s.albedo=mix(s.albedo*vec3(.64,.66,.55),weed*(.62+.58*mottling),cover);
        s.rough=mix(.72,.93,cover);
        s.paved=1.-cover;
        s.slope+=.16*grain.yz*cover;
    } else if(arena==0 || arena==4) {
        hardstand(s,p,grain,fine,mottling,arena==0);
        if(arena==4) {
            // Grass takes over from the joints and the low corners.
            vec2 joint=abs(fract((p+V2(.15))/7.5)-V2(.5))*7.5;
            float seam=1.-smoothstep(.05,1.1,min(joint.x,joint.y));
            float turf=smoothstep(.50,.72,.55*noise(p*.031+V2(8.2))+.45*mottling+.11*seam*grain.x*1.6+.12*(fine.x-.5));
            turf=max(turf,smoothstep(.10,.9,spot.y+.37*grain.x-.18));
            vec3 grass=mix(vec3(.060,.082,.038),vec3(.140,.150,.066),.55*fine.x+.45*grain.x);
            s.albedo=mix(s.albedo,grass*(.72+.6*grit.x),turf);
            s.slope=mix(s.slope,.30*grain.yz+.20*fine.yz,turf);
            s.rough=mix(s.rough,.92,turf);
            s.wet*=1.-turf;
        }
        s.slope+=.030*grain.yz;
    } else if(arena==2 || arena==15) {
        // Wind-carved snow over patches of bare blue ice.
        vec3 carve=relief(uv*vec2(.050,.34)+V2(wide.x*2.1+grain.x*.22));
        vec3 swell=relief(uv*vec2(.017,.049)+V2(5.1));
        float ice=smoothstep(.60,.72,.55*swell.x+.30*wide.x+.15*grain.x);
        if(arena==15) ice=smoothstep(.40,.63,.43*swell.x+.39*wide.x+.18*grain.x);
        float trough=1.-smoothstep(.22,.60,carve.x);
        vec3 snow=mix(vec3(.70,.755,.835),vec3(.60,.67,.77),trough);
        snow*=.93+.10*broad+.05*(grain.x-.5);
        vec3 blue=mix(vec3(.20,.33,.42),vec3(.33,.48,.57),grain.x);
        vec3 vein=relief(p*.19+V2(wide.x*1.7));
        float crack=1.-smoothstep(.006,.030+.03*footing,abs(vein.x-.5));
        blue=mix(blue,vec3(.62,.72,.78),.65*crack);
        s.albedo=mix(snow,blue,ice);
        s.slope=mix(fromWind(carve.yz*vec2(.02,.20))+.10*fromWind(wide.yz)+.05*grain.yz,.03*grain.yz,ice);
        s.rough=mix(.74,.26,ice);
        s.wet=.34*ice;
    } else if(arena==3) {
        // Tufts, trampled soil and dead leaves. Open clearings are drier.
        float root=smoothstep(.56,.76,.60*mottling+.14*grain.x+.26*noise(p*.013)+grad*.63);
        float clearing=smoothstep(.30,.72,.6*noise(p*.024+V2(2.6))+.4*wide.x);
        vec3 tuft=relief(p*1.05+V2(grain.x*.6));
        float blades=.5*tuft.x+.32*fine.x+.18*grit.x;
        vec3 greens=mix(vec3(.030,.052,.018),vec3(.092,.122,.036),smoothstep(.22,.78,blades));
        greens=mix(greens,greens*vec3(1.42,1.12,.80)+vec3(.018,.010,0.),clearing);
        vec3 soil=mix(vec3(.066,.044,.027),vec3(.150,.104,.062),.6*grain.x+.4*fine.x);
        s.albedo=mix(greens,soil,root);
        float litter=smoothstep(.70,.84,fine.x*.7+.3*tuft.x)*(.35+.65*root);
        s.albedo=mix(s.albedo,vec3(.145,.092,.038),litter*.55);
        s.slope=mix(.34*tuft.yz*vec2(.5,.5)+.22*grain.yz,.20*grain.yz,root)+.16*fromWind(wide.yz);
        s.rough=.90;
    } else if(arena==5 || arena==13) {
        // Long dunes with finer ripples on the windward side. Iron sand
        // settles in the troughs.
        vec3 dune=relief(uv*vec2(.021,.061)+V2(wide.x*.5));
        float w=uv.y*2.35+dune.x*8.6+wide.x*7.4+grain.x*.5;
        float mask=smoothstep(.30,.66,dune.x+.25*(wide.x-.5))*resolved(1.4);
        float wave=sin(w)+.30*sin(w*1.94+1.3);
        s.albedo=mix(vec3(.455,.290,.155),vec3(.610,.440,.262),.55*mottling+.45*dune.x);
        if(arena==13) {
            float gravel=smoothstep(.38,.72,.43*wide.x+.37*broad+.20*fine.x);
            s.albedo=mix(vec3(.358,.222,.111),vec3(.685,.532,.286),.34*mottling+.66*gravel);
        }
        s.albedo*=1.+.055*wave*mask+.10*(grain.x-.5)+.10*(broad-.5);
        s.slope=fromWind(vec2(.05,1.)*(.17*cos(w)*mask))+.33*fromWind(dune.yz*vec2(.021,.061)*6.)+.045*grain.yz;
        s.rough=.88;
    } else {
        // Bare sandstone shelves between drifts of coarse red sand.
        vec3 strata=relief(uv*vec2(.060,.19)+V2(wide.x*1.76+grain.x*.24));
        float level=strata.x*3.1+wide.x*1.3+.10*grain.x;
        float shelf=fract(level), rim=1.-smoothstep(0.,.16,shelf);
        float rock=smoothstep(.44,.62,.62*mottling+.38*strata.x);
        vec3 sand=mix(vec3(.330,.168,.086),vec3(.455,.262,.146),.6*grain.x+.4*broad);
        vec3 stone=mix(vec3(.250,.112,.062),vec3(.420,.216,.122),.5*shelf+.5*fine.x);
        s.albedo=mix(sand,stone,rock);
        s.albedo*=1.-.36*rim*rock;
        s.slope=mix(.11*grain.yz,fromWind(strata.yz*vec2(.10,.24))*(.30+1.05*rim)+.12*grain.yz,rock);
        vec3 fault=relief(p*.31+V2(grain.x*.12));
        float crack=(1.-smoothstep(.006,.030+.05*footing,abs(fault.x-.48)))*rock;
        s.albedo*=1.-.42*crack;
        s.rough=.87;
    }
    if(arena==1 || arena==5 || arena==3 || arena==13) {
        // Loose stones and their contact shadows.
        vec2 bent=p+2.2*V2(wide.x)+1.1*vec2(grain.x,-grain.x);
        float amount=arena==1?.34f:arena==5?.09f:.10f;
        vec4 big=fragments(bent,3.4,amount*(.4+1.2*mottling),.66);
        vec4 small=fragments(bent*vec2(1.,-1.)+V2(13.),1.25,.55*amount*close,.26);
        vec3 stone=arena==1?vec3(.335,.180,.108):arena==5 || arena==13?vec3(.430,.318,.205):vec3(.150,.150,.128);
        s.albedo*=(1.-.55*big.y)*(1.-.42*small.y);
        s.albedo=mix(s.albedo,stone*(.80+.45*fine.x),max(big.x,.85*small.x));
        s.slope+=.95*big.zw+.7*small.zw;
    }
    s.slope+=fromWind(fine.yz)*(arena==2?.035f:.075f);
    s.albedo*=1.+(arena==2?.05f:.10f)*(fine.x-.5)+(arena==2?.05f:.13f)*(grit.x-.5);
}

// Keep hard road edges in sync with surfaceAt. Shallow roadside aggregate,
// worn tarmac and muddy ruts soften the boundary without hiding the lanes.
void roads(inout Surface s,vec2 p,int arena,float broad,float grit) {
    // The survey road ends before the fast ice. Match titan::roadDistrict.
    if(arena==15 && p.x>=280.) return;
    float a=float(arena);
    vec2 span=vec2(200.,160.);
    vec2 axis=p-vec2(13.*a,9.*(a-6.*floor(a/6.)));
    vec2 offset=axis+.5*span;
    offset=offset-span*floor(offset/span)-.5*span;
    if(abs(p.y)>400.) offset.y=p.y-(sign(p.y)*460.+13.);
    bool vertical=abs(offset.x)<abs(offset.y);
    float along=vertical?axis.y:axis.x;
    float x=vertical?offset.x:offset.y;
    float across=abs(x),crossing=max(abs(offset.x),abs(offset.y));
    float detail=resolved(.9);
    float wet=sin(.051*p.x+.033*p.y+2.*a)+.65*cos(.063*p.y-.024*p.x+a)+.36*sin(.119*p.x+.105*p.y);
    wet+=1.12*scene.weather.w;
    float mud=smoothstep(.88,1.26,wet+.42*(noise(p*.21)-.5)+.34*(noise(p*.83)-.5));
    float edge=across+.63*(broad-.5)+.19*grit;
    if(arena!=0) edge+=.44*(noise(p*.78)-.5);
    float road=1.-smoothstep(8.43,9.56,edge);
    s.paved=max(s.paved,road);
    if(mud>0. && road<1.) {
        // Churned earth with standing water in the deepest ruts.
        vec3 clod=relief(p*.94);
        vec3 bed=relief(.13*p+V2(clod.x*.10));
        vec3 swale=relief(.31*p-V2(bed.x*.5));
        float low=.62*bed.x+.38*swale.x;
        float pool=smoothstep(.605,.645,low+.030*(clod.x-.5)+.10*(wet-1.20));
        vec3 clay=localClay(arena);
        // The soil darkens steadily towards the waterline.
        clay*=mix(1.15,.55,smoothstep(.30,.60,low))*(.90+.20*clod.x+.16*grit);
        s.albedo=mix(s.albedo,mix(clay,clay*.40,pool),mud);
        s.slope=mix(s.slope,(.34*clod.yz*.94+.12*swale.yz)*(1.-pool),mud);
        s.wet=mix(s.wet,.10+.88*pool,mud);
        s.rough=mix(s.rough,.74-.25*smoothstep(.45,.60,low),mud);
    }
    if(edge>11.8) return;
    vec3 aggregate=relief(vec2(x*.86,along*.33));
    vec2 acrossAxis=vertical?vec2(1,0):vec2(0,1);
    float shoulder=smoothstep(7.5,9.,edge);
    float loose=1.-smoothstep(8.8,11.8,edge+aggregate.x-.5);
    float track=abs(abs(across-4.25)-1.68);
    float clean=smoothstep(.17,.62,broad+.21*grit);
    float paint=detail*(.30+.55*clean)*smoothstep(9.,10.8,crossing);
    float stripe=band(across-8.12,.086);
    float dash=band(across,.11)*(1.-smoothstep(.20,.25,abs(fract(along*.115)-.5)));
    vec3 tar=vec3(.062,.064,.068)*(.80+.34*broad+.20*grit+.22*shoulder+.24*(aggregate.x-.5));
    // Polished wheel paths, resurfaced strips and black arcs at junctions.
    float worn=1.-smoothstep(.17,1.15,track+aggregate.x*.16);
    float patchy=hash(floor(vec2(along*.053,step(0.,x)+7.*float(vertical))));
    // A convex centre drains before the wheel ruts and gutters. Reuse
    // the resurfacing pattern to break up long strips of standing water.
    float crown=1.-smoothstep(.4,6.6,across);
    float gutter=smoothstep(6.6,8.2,across);
    s.retention=road*(.72*worn+.48*gutter-.65*crown+.52*(patchy-.5));
    tar*=patchy>.72?.72f:1.0f;
    tar=mix(tar,vec3(.092,.090,.086),.35*worn);
    vec2 arc=abs(offset)-V2(16.);
    float bend=abs(abs(length(arc)-12.)-1.46);
    float skid=(1.-smoothstep(.12,.67,bend))*(1.-smoothstep(12.,17.,crossing));
    tar*=1.-.41*skid*(.41+.76*broad);
    tar=mix(tar,vec3(.46,.31,.075),paint*stripe);
    tar=mix(tar,vec3(.44,.44,.42),paint*dash);
    s.albedo=mix(s.albedo,s.albedo*.62+vec3(.030,.026,.020),loose);
    // Pedestrian crossings and scored curb stones survive in the urban
    // sectors. Pavement markings wear away in larger, connected patches.
    bool district=arena==0 || arena==2 || arena==4 || arena==6 || arena==8 || arena==9 || arena==16;
    if(district) {
        float gap=max(abs(offset.x),abs(offset.y));
        float crossingFade=smoothstep(.22,.62,.48*broad+.52*noise(p*.34));
        float zebra=(1.-smoothstep(1.37,1.58,abs(gap-12.5)))*
                    (1.-smoothstep(.19,.28,abs(fract(x*.7)-.5)));
        float halt=band(gap-15.,.19)*step(0.,x*sign(vertical?offset.y:-offset.x));
        tar=mix(tar,vec3(.42,.41,.38),min(1.,zebra+halt)*crossingFade*detail*.85);
        float curb=band(across-9.62,.30)*smoothstep(9.,10.4,crossing);
        float joint=1.-smoothstep(.075,.12,abs(fract(along*.25)-.5));
        s.albedo=mix(s.albedo,vec3(.300,.292,.270)*(.88+.23*broad-.45*joint),curb*.9);
        s.slope+=acrossAxis*(.34*curb*sign(x));
    }
    // Old impact scars sit in the asphalt rather than changing the road
    // mesh. Select a different impact location and diameter on every block.
    vec2 block=floor(p*.026);
    float hit=hash(block+V2(39.));
    vec2 crater=(fract(p*.026)-V2(.5))*38.46+19.*(vec2(hash(block+V2(53.)),hash(block-V2(2.)))-V2(.5));
    float reach=length(crater)+.86*(aggregate.x-.5)+.57*grit;
    float radius=1.6+hit*2.7;
    float rim=1.-smoothstep(.08,.54,abs(reach-radius));
    float soot=(1.-smoothstep(radius*.54,1.87*radius,reach))*smoothstep(.36,.8,hit);
    vec3 split=relief(p*.37+V2(broad*1.6));
    float cracks=(1.-smoothstep(.004,.034+.05*footing,abs(split.x-.48)))*smoothstep(.50,.80,broad+aggregate.x*.23);
    tar*=1.-.52*soot-.46*cracks;
    tar+=vec3(.075,.060,.045)*(rim*soot*1.6);
    s.albedo=mix(s.albedo,tar,road);
    s.slope=mix(s.slope,acrossAxis*(.05*aggregate.y-.27*sign(x)*shoulder),road);
    s.slope+=road*(.14*split.yz*cracks+.34*rim*soot*crater/max(1.,reach));
    s.wet=mix(s.wet,.02+.05*worn+.10*smoothstep(.56,.72,broad),road);
    s.rough=mix(s.rough,.74-.22*worn,road);
}
