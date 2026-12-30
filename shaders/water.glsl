// Compact waves on a triangular grid. Return elevation and its analytic
// gradient together. The kernel and its derivatives vanish at the perimeter,
// so the nearest three vertices are sufficient even across triangle seams.
vec3 waveKernel(vec2 uv,vec2 cell) {
    vec2 g=vec2(hash(cell),hash(cell+vec2(17.,113.)))*2.-V2(1.);
    float q=max(0.,.5-dot(uv,uv));
    float h=dot(g,uv);
    return q*q*q*vec3(q*h,q*g-8.*h*uv);
}
vec3 waveBand(vec2 p,vec2 axis,vec2 scale) {
    vec2 uv=scale*vec2(dot(axis,p),axis.x*p.y-axis.y*p.x);
    vec2 lattice=floor(uv+V2(dot(uv,V2(.366025404))));
    vec2 d=uv-lattice+V2(dot(lattice,V2(.211324865)));
    vec2 next=d.x>d.y?vec2(1,0):vec2(0,1);
    vec3 wave=waveKernel(d,lattice)+
              waveKernel(d-next+V2(.211324865),lattice+next)+
              waveKernel(d-V2(.577350269),lattice+V2(1.));
    vec2 slope=scale*wave.yz;
    return vec3(58.*wave.x,(14./scale.y)*(axis*slope.x+vec2(-axis.y,axis.x)*slope.y));
}
struct Water {
    vec3 body;      // light scattered back out of the column
    vec2 tilt;
    float foam;     // coverage of surf and whitecaps
    float shoal;
    bool shore;     // quay edge or beach above the waterline
    vec3 bank;      // its albedo
};
// Distance to the zero contour is packed in metres/32 in the shore mesh.
// The open sea below the Pier backdrop uses the separate sea pass.
Water channel(vec2 p,float d,int arena,float broadCloud) {
    Water w;
    w.body=V3(0.);
    w.tilt=V2(0.);
    w.foam=0.;
    w.shoal=0.;
    w.shore=false;
    w.bank=V3(0.);
    bool quay=arena==0 || arena==4 || arena==6 || arena==8 || arena==9 || arena==16;
    float t=scene.eye.w;
    float detail=1.-smoothstep(.21,.88,footing);
    float grit=(noise(p*.61)+.26*noise(p*2.7)-.63)*detail;
    float bank=d+(quay?0.0f:.87f*grit);
    if(bank<0.) {
        w.shore=true;
        if(quay) {
            float s=p.x+p.y;
            float hatch=mix(.4,smoothstep(.43,.58,fract(s*.59)),detail);
            float rail=1.-smoothstep(.31,.41,abs(bank+.75));
            vec3 paint=mix(vec3(.030,.034,.038),vec3(.44,.25,.026),hatch);
            w.bank=mix(vec3(.105,.110,.112),paint,rail)*(.80+.34*grit);
        } else {
            vec3 stone=arena==2?vec3(.62,.70,.78):arena==3?vec3(.21,.165,.095):arena==5?vec3(.56,.43,.27):vec3(.40,.235,.135);
            if(arena==11) stone=vec3(.546,.457,.283);
            if(arena==13) stone=vec3(.52,.365,.202);
            if(arena==15) stone=vec3(.54,.77,.88);
            if(arena==7 || arena==10) stone=vec3(.259,.177,.083);
            w.bank=stone*(.46+.54*smoothstep(.05,1.9,-bank)+.24*grit);
        }
    } else {
        // Refract the fetch around islands and through patches of wind shelter.
        // The swell, cross sea, chop and capillary bands move independently.
        // No wrapping coordinates or repeating wave phases are used.
        vec2 flow=vec2(-.49,.18)*t;
        float broad=noise(p*.019+flow*.14);
        float shelter=noise(p*.009-flow*.13);
        vec2 drift=vec2(noise(p*.041-flow*.12),noise(p*.027+flow*.13+V2(17.)))-V2(.5);
        vec2 q=p+drift*7.4+vec2(broad,shelter)*9.6;
        float wind=smoothstep(.19,.89,shelter*.62+broad*.38);
        vec3 swell=waveBand(q+flow*2.7,vec2(.63,.777),vec2(.021,.045));
        vec3 cross_=waveBand(q-vec2(.76,.38)*t,vec2(.971,-.24),vec2(.042,.112));
        vec2 twist=drift*2.+vec2(swell.x,cross_.x)*.83;
        vec3 chop=waveBand(p+twist+flow*.97,vec2(.831,.556),vec2(.106,.29));
        vec3 cap=waveBand(p+twist*.42+vec2(.21,-.37)*t,vec2(-.57,.821),vec2(.39,.66));
        float fine=1.-smoothstep(.21,.56,footing);
        vec2 tilt=swell.yz*.150+cross_.yz*.120+chop.yz*(.135*detail)+cap.yz*(.080*fine);
        tilt*=(.57+.80*wind)*mix(.60,1.,smoothstep(0.,18.,bank));
        w.tilt=tilt;

        vec3 deep=vec3(.0048,.026,.046), shallow=vec3(.040,.165,.165);
        if(arena==1) {deep=vec3(.007,.040,.055); shallow=vec3(.080,.215,.165);}
        if(arena==2) {deep=vec3(.007,.032,.062); shallow=vec3(.075,.230,.300);}
        if(arena==3) {deep=vec3(.008,.036,.034); shallow=vec3(.045,.140,.082);}
        if(arena==4) {deep=vec3(.006,.029,.049); shallow=vec3(.045,.165,.180);}
        if(arena==5) {deep=vec3(.006,.044,.066); shallow=vec3(.090,.285,.245);}
        if(arena==6) {deep=vec3(.009,.028,.034); shallow=vec3(.078,.106,.091);}
        if(arena==7) {deep=vec3(.008,.035,.038); shallow=vec3(.100,.160,.093);}
        if(arena==8) {deep=vec3(.010,.045,.045); shallow=vec3(.092,.173,.123);}
        if(arena==9) {deep=vec3(.007,.028,.046); shallow=vec3(.083,.135,.158);}
        if(arena==10) {deep=vec3(.020,.054,.041); shallow=vec3(.162,.194,.081);}
        if(arena==11) {deep=vec3(.004,.062,.105); shallow=vec3(.059,.343,.285);}
        if(arena==12) {deep=vec3(.009,.051,.072); shallow=vec3(.111,.299,.243);}
        if(arena==13) {deep=vec3(.015,.072,.077); shallow=vec3(.219,.255,.121);}
        if(arena==14) {deep=vec3(.008,.035,.038); shallow=vec3(.078,.158,.104);}
        if(arena==15) {deep=vec3(.004,.033,.066); shallow=vec3(.080,.302,.395);}
        if(arena==16) {deep=vec3(.022,.035,.026); shallow=vec3(.104,.139,.068);}
        float depth=max(0.,bank+4.2*(broadCloud-.5)+2.2*grit);
        w.shoal=exp(-depth*(arena==11?.047f:.085f));
        float crest=.49*swell.x+.39*cross_.x+.58*chop.x;
        w.body=mix(deep,shallow,w.shoal*w.shoal*.55+w.shoal*.45);
        w.body*=.70+.40*broad+.62*max(-.55,crest)+.10*broadCloud;
        w.body+=shallow*.10*max(0.,crest);
        // Thin transient ribbons of focused light below the surface.
        vec2 bed=p*vec2(.57,.72)+tilt*1.8;
        float filigree=abs(.52-noise(bed+flow*.33));
        float luster=1.-smoothstep(.015,.083,filigree);
        w.body*=1.+1.15*w.shoal*detail*luster*(.59+.62*cap.x);
        // Wind rips a short-lived patch of whitecaps off the steepest waves.
        float bubbles=noise(p*1.43+tilt+flow*.82);
        float lace=smoothstep(.28,.80,.62*bubbles+.38*noise(p*3.1-flow));
        float foam=smoothstep(.44,.74,crest+.25*cap.x+.16*wind)*detail;
        float tide=bank-.61-.86*swell.x-.77*grit;
        float roll=1.-smoothstep(.08,.61,abs(tide));
        float surf=.55*roll+.50*band(tide,.09)+.34*band(tide-1.42-.6*cross_.x,.08)+.17*band(tide-3.1-1.1*swell.x,.10);
        w.foam=clamp(.62*foam*lace+surf*(.22+.95*lace)+.55*exp(-bank*2.6),0.,1.);
        if(arena==8) {w.foam*=.33; w.tilt*=.55;}
        w.body*=.60+.40*smoothstep(0.,1.4,bank);
    }
    return w;
}
