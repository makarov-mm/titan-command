// Ground detail is in metres, continuous across terrain chunks. A noise
// sample carries both its value and analytic slope. Attenuate high octaves
// as the projected footprint grows, including at the far side of the map.
vec3 relief(vec2 p) {
    vec2 g=floor(p),f=fract(p);
    vec2 u=f*f*(3.-2.*f),du=6.*f*(1.-f);
    float a=hash(g),b=hash(g+vec2(1,0)),c=hash(g+vec2(0,1)),d=hash(g+1.);
    float k=a-b-c+d;
    return vec3(a+(b-a)*u.x+(c-a)*u.y+k*u.x*u.y,
                du*(vec2(b-a,c-a)+k*u.yx));
}

// Unjittered reflection coordinates come from the same world pass as the
// main view. Clear pixels contain transparent black, so interpolate the
// premultiplied silhouettes against a sky gradient after distortion.
vec3 poolColor(vec2 offset,vec3 sky) {
#if defined(TC_METAL) && (defined(TC_RAYS) || defined(TC_SURFACE))
    // The Metal lighting pass replaces the planar mirror.
    return sky;
#else
    vec2 uv=gl_FragCoord.xy/scene.viewport.xy;
    vec2 edge=min(uv,1.-uv);
    vec4 reflected=textureLod(mirrorImage,uv+offset/(metresPerPixel()*scene.viewport.xy),0.);
    float fade=smoothstep(.001,.024,min(edge.x,edge.y));
    return mix(sky,reflected.rgb+sky*(1.-reflected.a),fade);
#endif
}

const mat2 windAxis=mat2(.8,-.6,.6,.8);
struct Surface {
    vec3 albedo;
    vec2 slope;
    float wet;
    float rough;
    float paved;
};

// Water collects first where the slab or road crown is low. Lowering the
// water line shrinks each individual pool before the damp film dries.
void settle(inout Surface s,vec2 p,float stains,float grit) {
    float depth=scene.weather.z, wetness=scene.weather.w;
    float paved=s.paved;
    if(wetness>.001) {
        float basin=.53*noise(p*.089)+.24*noise(p*.342)+.23*stains+.052*grit;
        float line=.925-.42*wetness;
        float pool=smoothstep(line-.021,line+.024,basin);
        float fill=pool*wetness*(.38+.61*paved);
        float damp=wetness*(.36+.44*paved+.19*pool);
        s.albedo*=1.-.39*damp;
        s.wet=max(s.wet,damp*.37+fill*.65);
        s.rough*=1.-.49*damp;
        // A short expanding capillary wave breaks up each sky reflection.
        if(scene.front.z>.02 && pool>.01) {
            vec2 tile=floor(p*.57);
            vec2 q=fract(p*.57)-vec2(.5,.5);
            float age=fract(scene.eye.w*2.35+hash(tile));
            float rim=length(q)-age*.46;
            float wave=(1.-smoothstep(.012,.065,abs(rim)))*(1.-age);
            s.slope+=q*wave*pool*scene.front.z*.86;
        }
    }
    if(depth>.001) {
        vec3 drift=relief(.152*p+stains*.31);
        float layer=depth+.55*(drift.x-.5)+.46*(stains-.5)+.16*grit;
        // Thin powder on the tarmac leaves markings visible. Deeper drifts
        // linger on soft ground after the road has thawed.
        float cover=smoothstep(.04,.77,layer-.31*paved)*smoothstep(0.,.26,depth);
        cover*=1.-.24*paved;
        vec3 snow=mix(vec3(.48,.62,.75),vec3(.86,.917,.955),.35*drift.x+.65*stains);
        s.albedo=mix(s.albedo,snow*(.95+.19*grit),cover);
        s.slope=mix(s.slope,drift.yz*.128,cover);
        s.wet*=1.-.95*cover;
        s.rough=mix(s.rough,.82,cover);
    }
}


// Slab seams are deepened on the unlit edge. Concrete spalls and grit fade
// into the damp patches, leaving a smooth film over the lowest surfaces.
void hardstand(inout Surface s,vec2 p,vec3 fine,float chips,float mottling,bool pier) {
    s.paved=0.;
    vec2 uv=(p+.15)/7.5;
    float slab=hash(floor(uv));
    vec2 joint=(fract(uv+.5)-.5)*7.5;
    float seam=abs(joint.x)<abs(joint.y)?joint.x:joint.y;
    vec2 axis=abs(joint.x)<abs(joint.y)?vec2(1,0):vec2(0,1);
    float width=.084+.52*metresPerPixel();
    float chipped=1.-smoothstep(.012,width+.13*chips,abs(seam));
    float lip=1.-smoothstep(.08,.30+width,abs(seam));
    float grade=.32*mottling+.29*noise(p*.107)+.19*fine.x+.2*noise(p*.023);
    float age=smoothstep(.35,.76,grade+.18*lip);
    s.albedo=pier?vec3(.238,.273,.295):vec3(.21,.245,.224);
    s.albedo=mix(s.albedo,vec3(.139,.099,.063),.38*age);
    s.albedo*=.81+.24*slab+.55*(grade-.48)-.32*chipped+.06*lip;
    // Large stains follow yard drainage and break the repeating slab grid.
    float dirty=smoothstep(.57,.74,.34*noise(p*.019)+.31*mottling+.35*fine.x);
    s.albedo*=1.-.33*dirty;
    s.slope+=axis*(.24*sign(seam)*lip);
    // Stagger the fracture mask so a crack cannot continue through each slab.
    vec3 fault=relief(.285*p+fine.x*.065);
    float fracture=(1.-smoothstep(.006,.035+width*.22,abs(fault.x-.53)))
                    *smoothstep(.57,.74,grade+.13*slab);
    s.albedo*=1.-fracture*.49;
    s.slope+=fracture*fault.yz*.4;
    float pools=grade-.08*slab+.12*noise(p*.28);
    s.wet=smoothstep(.593,.65,pools)*.21;
    s.rough=.66;
}

void terrain(inout Surface s,vec2 p,int arena,float cloud,float grit,vec3 geometry) {
    float px=metresPerPixel();
    float sharp=1.-smoothstep(.22,.62,px);
    vec2 uv=windAxis*p;
    vec3 wide=relief(uv*.053);
    vec3 grain=relief(p*.51+wide.x*.47);
    vec3 fine=relief(uv*1.35+grain.x*.29);
    float ridges=abs(2.*grain.x-1.);
    float mottling=.52*wide.x+.29*cloud+.19*grain.x;
    float chips=smoothstep(.56,.88,fine.x+.19*(grain.x-.5))*sharp;
    float grad=1.-geometry.y;
    s.slope=vec2(0.);
    s.wet=0.;
    s.rough=.81;
    s.paved=0.;
    if(arena==0 || arena==4) {
        hardstand(s,p,grain,chips,mottling,arena==0);
        if(arena==4) {
            float turf=smoothstep(.04,1.08,world.y+.37*grain.x);
            s.albedo=mix(s.albedo,mix(vec3(.067,.119,.076),vec3(.253,.31,.123),mottling),turf);
            s.slope+=turf*(.22*grain.yz+.15*wide.yz);
        }
        s.slope+=.032*grain.yz;
    } else if(arena==2) {
        // Polar drifts, hard blue wind crust and freshly deposited snow.
        vec2 stretch=vec2(.047,.62);
        vec3 drift=relief(uv*stretch+wide.x*2.+grain.x*.23);
        float trough=1.-smoothstep(.19,.62,drift.x+.19*(cloud-.42));
        float crust=smoothstep(.52,.81,mottling+trough*.13);
        s.albedo=mix(vec3(.53,.641,.715),vec3(.164,.251,.315),crust);
        s.albedo*=1.02-.21*trough+.23*(cloud-.5);
        s.slope=transpose(windAxis)*(drift.yz*vec2(.012,.153)+.13*wide.yz);
        s.rough=.75-.41*crust;
        s.wet=.22*crust;
    } else if(arena==3) {
        // Patchy canopy cover, exposed root soil and dried litter on the hills.
        float root=smoothstep(.52,.76,.62*mottling+.13*grain.x+.25*noise(p*.013)+grad*.63);
        float shade=smoothstep(.29,.71,wide.x+.37*(grain.x-.5));
        vec3 greens=mix(vec3(.039,.108,.052),vec3(.142,.243,.054),shade);
        vec3 dirt=mix(vec3(.133,.086,.051),vec3(.271,.176,.071),grain.x);
        s.albedo=mix(greens,dirt,root)*(.91+.61*(grain.x-.45));
        s.albedo*=mix(vec3(.82,.93,.91),vec3(1.37,1.21,.93),smoothstep(.2,.8,noise(p*.025)));
        s.albedo=mix(s.albedo,s.albedo*s.albedo*3.+vec3(.123,.101,.027),chips*.38);
        s.slope=.245*grain.yz+transpose(windAxis)*(.18*wide.yz);
    } else if(arena==5) {
        // A windward face carries close parallel ripples. The lee side is
        // softer, with darker iron sand in the troughs.
        float w=dot(p,vec2(.64,2.38))+wide.x*7.+grain.x*.35;
        float wave=sin(w)+.26*sin(w*2.+.9);
        float exposed=smoothstep(.21,.74,mottling+geometry.z*.55);
        s.albedo=mix(vec3(.49,.251,.089),vec3(.872,.622,.302),mottling);
        s.albedo*=.92+.19*exposed+.078*wave*exposed+.27*(cloud-.5);
        s.slope=vec2(.24,.91)*(.156*cos(w)*exposed)+.057*grain.yz;
        s.rough=.86;
    } else {
        // Sedimentary sandstone. The ridges and eroded fragments share
        // the same height field, keeping strata continuous along the road.
        vec3 strata=relief(uv*vec2(.093,.25)+wide.x*1.76+grain.x*.24);
        float level=strata.x+.36*wide.x+.096*grain.x;
        float striation=abs(fract(level*2.7)-.5);
        float shelf=smoothstep(.33,.51,striation);
        float rock=smoothstep(.29,.71,mottling+.1*grain.x);
        s.albedo=mix(vec3(.266,.102,.049),vec3(.606,.316,.145),rock);
        s.albedo*=1.-shelf*.21+.21*(grain.x-.5);
        s.slope=transpose(windAxis)*(strata.yz*vec2(.14,.28)*(.37+.85*shelf))+.13*grain.yz;
    }
    s.slope+=transpose(windAxis)*fine.yz*(.09+.18*chips)*sharp;
    s.albedo*=1.+.112*(fine.x-.5)*sharp+.096*grit-.16*chips-.06*ridges;
    if(arena==1 || arena==5) {
        // Scattered stone chips sit in shallow pockets below the mesa faces.
        // Generate a single offset pebble per cell, with its own rim shadow.
        vec2 cell=uv*.67+1.4*wide.x;
        vec2 id=floor(cell);
        float seed=hash(id);
        vec2 local=fract(cell)-.5+.34*(vec2(seed,hash(id+46.1))-.5);
        float r=.095+.18*seed;
        float amount=smoothstep(.35,.76,mottling+.4*grain.x-.29*seed)*sharp;
        float pebble=1.-smoothstep(r-.09,r+.14,length(local));
        float shade=1.-smoothstep(r,r+.19,length(local+vec2(-.052,-.066)));
        s.albedo*=1.+(.5*pebble-.63*shade)*amount;
        s.slope-=transpose(windAxis)*local*(pebble*amount*2.7);
    }
}

// Keep hard road edges in sync with surfaceAt. Shallow roadside aggregate,
// worn tarmac and muddy ruts soften the boundary without hiding the lanes.
void roads(inout Surface s,vec2 p,int arena,float cloud,float detail,float grit) {
    float a=float(arena);
    vec2 span=vec2(200.,160.);
    vec2 axis=p-vec2(13.,9.)*a;
    vec2 offset=mod(axis+.5*span,span)-.5*span;
    if(abs(p.y)>400.) offset.y=p.y-(sign(p.y)*460.+13.);
    bool vertical=abs(offset.x)<abs(offset.y);
    float along=vertical?axis.y:axis.x;
    float x=vertical?offset.x:offset.y;
    float across=abs(x),crossing=max(abs(offset.x),abs(offset.y));
    float wet=sin(.051*p.x+.033*p.y+2.*a)+.65*cos(.063*p.y-.024*p.x+a)+.36*sin(.119*p.x+.105*p.y);
    wet+=1.12*scene.weather.w;
    float mud=smoothstep(.84,1.31,wet+.56*(cloud-.5));
    float edge=across+.63*(cloud-.5)+.19*grit;
    if(arena!=0) edge+=.44*(noise(p*.78)-.5);
    float road=1.-smoothstep(8.43,9.56,edge);
    s.paved=road;
    if(mud>0. && road<1.) {
        vec3 gritBed=relief(p*.59);
        vec3 poolBed=relief(.23*p+gritBed.x*.25);
        float soil=.67*poolBed.x+.33*gritBed.x;
        float pool=smoothstep(.53,.67,soil+.15*(wet-1.08));
        vec3 clay=arena==2?vec3(.276,.341,.394):arena==3?vec3(.084,.048,.022):
                  arena==1 || arena==5?vec3(.214,.089,.034):vec3(.124,.081,.052);
        clay*=.47+.79*soil+.32*grit;
        vec3 liquid=arena==2?vec3(.059,.133,.16):vec3(.032,.038,.033);
        s.albedo=mix(s.albedo,mix(clay,liquid,pool*.79),mud*(.89+.11*gritBed.x));
        s.slope=mix(s.slope,.31*gritBed.yz+.29*poolBed.yz,mud);
        s.wet=mix(s.wet,.16+.83*pool,mud);
        s.rough=mix(s.rough,.52,mud);
    }
    if(edge>11.8) return;
    vec3 aggregate=relief(vec2(x*.86,along*.33));
    vec2 acrossAxis=vertical?vec2(1,0):vec2(0,1);
    float shoulder=smoothstep(7.5,9.,edge);
    float loose=1.-smoothstep(8.8,11.8,edge+aggregate.x-.5);
    float track=abs(abs(across-4.25)-1.68);
    float clean=smoothstep(.17,.62,cloud+.21*grit);
    float paint=detail*(.39+.48*clean)*smoothstep(9.,10.8,crossing);
    float stripe=band(across-8.12,.086);
    float dash=band(across,.11)*(1.-smoothstep(.20,.25,abs(fract(along*.115)-.5)));
    vec3 tar=vec3(.061,.07,.081)*(.76+.41*cloud+.26*grit+.29*shoulder+.31*(aggregate.x-.5));
    float worn=1.-smoothstep(.17,1.15,track+aggregate.x*.16);
    tar*=1.-.34*worn;
    // Pairs of black tire arcs at the junctions.
    vec2 arc=abs(offset)-vec2(16.);
    float bend=abs(abs(length(arc)-12.)-1.46);
    float skid=(1.-smoothstep(.12,.67,bend))*(1.-smoothstep(12.,17.,crossing));
    tar*=1.-.41*skid*(.41+.76*cloud);
    tar+=paint*(vec3(.74,.49,.106)*stripe+vec3(.54,.56,.52)*dash);
    s.albedo=mix(s.albedo,s.albedo*.58+vec3(.042,.036,.027),loose);
    // Pedestrian crossings and scored curb stones survive in the urban
    // sectors. Pavement markings wear away in larger, connected patches.
    bool district=arena==0 || arena==2 || arena==4;
    if(district) {
        float gap=max(abs(offset.x),abs(offset.y));
        float crossingFade=smoothstep(.22,.62,.48*cloud+.52*noise(p*.34));
        float zebra=(1.-smoothstep(1.37,1.58,abs(gap-12.5)))*
                    (1.-smoothstep(.19,.28,abs(fract(x*.7)-.5)));
        float line=band(gap-15.,.19)*step(0.,x*sign(vertical?offset.y:-offset.x));
        tar+=vec3(.39,.374,.314)*(zebra+line)*crossingFade*detail;
        float curb=band(across-9.62,.36)*smoothstep(9.,10.4,crossing);
        float joint=1.-smoothstep(.075,.12,abs(fract(along*.25)-.5));
        s.albedo=mix(s.albedo,vec3(.185,.183,.16)*(.94+.23*cloud-.49*joint),curb*.88);
        s.slope+=acrossAxis*(.21*curb*sign(x));
    }
    // Old impact scars sit in the asphalt rather than changing the road
    // mesh. Select a different impact location and diameter on every block.
    vec2 block=floor(p*.026);
    float hit=hash(block+39.);
    vec2 crater=(fract(p*.026)-.5)*38.46+19.*(vec2(hash(block+53.),hash(block-2.))-.5);
    float distance=length(crater)+.86*(aggregate.x-.5)+.57*grit;
    float radius=1.6+hit*2.7;
    float rim=1.-smoothstep(.08,.54,abs(distance-radius));
    float soot=(1.-smoothstep(radius*.54,1.87*radius,distance))*smoothstep(.36,.8,hit);
    vec3 split=relief(p*.37+cloud*1.6);
    float cracks=(1.-smoothstep(.006,.061,abs(split.x-.48)))*smoothstep(.52,.82,cloud+aggregate.x*.23);
    tar*=1.-.52*soot-.42*cracks;
    tar+=vec3(.16,.109,.066)*rim*soot*2.;
    s.albedo=mix(s.albedo,tar,road);
    s.slope=mix(s.slope,acrossAxis*(.065*aggregate.y-.27*sign(x)*shoulder),road);
    s.slope+=road*(.16*split.yz*cracks+.34*rim*soot*crater/max(1.,distance));
    s.wet=mix(s.wet,.024+.06*worn+.10*smoothstep(.51,.68,cloud),road);
    s.rough=mix(s.rough,.66-.21*worn,road);
}


// Weathered concrete and chipped brick. Texture coordinates stay in metres
// across separately modelled pillars, lintels and shattered parapets.
void masonry(int material, vec3 face, inout vec3 albedo, inout vec3 normal) {
    vec2 uv=face.y>.66?world.xz:face.x>face.z?world.zy:world.xy;
    vec3 stains=relief(uv*vec2(.73,.137));
    vec3 grit=relief(uv*1.73);
    vec3 scar=relief(uv*.2+grit.x*.07);
    float bare=smoothstep(.38,.72,.68*scar.x+.22*grit.x+.1*stains.x);
    float mortar=0.;
    if(material==14) {
        vec2 brick=uv*vec2(1.25,2.1);
        brick.x+=floor(brick.y)*.5;
        float seam=max(abs(fract(brick.x)-.5),abs(fract(brick.y)-.5));
        mortar=smoothstep(.38,.51,seam);
        vec3 clay=vec3(.304,.105,.061)*(.69+.53*hash(floor(brick)));
        albedo=mix(albedo,mix(clay,vec3(.224,.211,.181),.69*mortar),bare);
    }
    float soot=smoothstep(.42,.82,.59*stains.x+.25*scar.x+.16*grit.x);
    float fissure=1.-smoothstep(.008,.045+metresPerPixel()*.07,abs(scar.x-.49));
    albedo*=1.08-.36*soot+.26*(grit.x-.5)-.38*fissure;
    vec2 height=.1*grit.yz+.066*stains.yz+scar.yz*(fissure*.26+.053*mortar);
    vec3 slope=face.y>.66?vec3(height.x,0.,height.y):face.x>face.z?vec3(0.,height.y,height.x):vec3(height,0.);
    normal=normalize(normal-slope);
}
