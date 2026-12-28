// Screen-space passes between the scene and the display. The scene keeps
// the world height of each pixel in alpha. Under the fixed camera height
// alone recovers a complete position, so no depth resolve is needed.
// step_: size of a source texel in uv, then of the target in pixels.
// tune:  meaning depends on the pass, see each function.

// tune: metres per target pixel, vertical share of the screen-down axis,
// vertical share of the view axis.
vec3 viewPoint(vec2 pixel,float height,vec4 tune) {
    vec2 at=pixel*tune.x;
    return vec3(at,(height-at.y*tune.y)/tune.z);
}
float heightAt(vec2 pixel,vec4 step_) {
    vec2 q=clamp(pixel,V2(.5),step_.zw-V2(.5));
    return FETCH(source,q/step_.zw).a;
}
// Obscurance of the sky by nearby geometry, over two footprints: contact
// at the foot of a wall and the broad shade of a street between houses.
vec2 obscurance(vec2 pixel,vec4 step_,vec4 tune) {
    float h=heightAt(pixel,step_);
    vec3 p=viewPoint(pixel,h,tune);
    vec3 r=viewPoint(pixel+vec2(1,0),heightAt(pixel+vec2(1,0),step_),tune)-p;
    vec3 l=p-viewPoint(pixel-vec2(1,0),heightAt(pixel-vec2(1,0),step_),tune);
    vec3 d=viewPoint(pixel+vec2(0,1),heightAt(pixel+vec2(0,1),step_),tune)-p;
    vec3 u=p-viewPoint(pixel-vec2(0,1),heightAt(pixel-vec2(0,1),step_),tune);
    // The smaller step stays on the same surface at a silhouette.
    vec3 n=normalize(cross(abs(r.z)<abs(l.z)?r:l,abs(d.z)<abs(u.z)?d:u));
    if(n.z<0.) n=-n;
    // Sixteen rotations repeat over a 4x4 tile, which the finishing pass
    // averages away completely.
    vec2 tile=floor(fract(pixel*.25)*4.);
    float turn=fract((tile.x*5.+tile.y*11.)/16.+.03)*6.2832;
    float sum=0.;
    LOOP for(int i=0;i<12;i++) {
        float k=(float(i)+.5)/12.;
        float a=turn+float(i)*2.39996;
        float reach=mix(.35,8.5,k*k);
        vec2 off=vec2(cos(a),sin(a))*max(1.2,reach/tune.x);
        vec3 v=viewPoint(pixel+off,heightAt(pixel+off,step_),tune)-p;
        float dd=dot(v,v);
        float open=1.-smoothstep(8.,15.,sqrt(dd));
        sum+=max(0.,dot(v,n)-.10-.012*reach)/(dd+.35)*(.55+.45*reach)*open;
    }
    return vec2(clamp(1.-sum*(1./12.)*1.55,0.,1.),fract(h/64.));
}

// Four bilinear taps cover a 4x4 footprint.
vec3 halve(vec2 uv,vec4 step_) {
    vec2 d=step_.xy;
    return .25*(SAMPLE(source,uv+d*vec2(-1,-1)).rgb+SAMPLE(source,uv+d*vec2(1,-1)).rgb+
                SAMPLE(source,uv+d*vec2(-1,1)).rgb+SAMPLE(source,uv+d*vec2(1,1)).rgb);
}
vec3 emitted(vec3 c) {
    // Weight by the encoded value. A single hot pixel cannot flood the chain.
    float peak=max(c.r,max(c.g,c.b));
    vec3 light=decodeRadiance(min(c,V3(.975)));
    return light*smoothstep(.62,.88,peak)*(1.-.75*peak);
}
vec3 bright(vec2 uv,vec4 step_) {
    vec2 d=step_.xy;
    return .25*(emitted(SAMPLE(source,uv+d*vec2(-1,-1)).rgb)+emitted(SAMPLE(source,uv+d*vec2(1,-1)).rgb)+
                emitted(SAMPLE(source,uv+d*vec2(-1,1)).rgb)+emitted(SAMPLE(source,uv+d*vec2(1,1)).rgb));
}
vec3 widen(vec2 uv,vec4 step_) {
    vec2 d=step_.xy;
    vec3 c=4.*SAMPLE(source,uv).rgb;
    c+=2.*(SAMPLE(source,uv+vec2(d.x,0)).rgb+SAMPLE(source,uv-vec2(d.x,0)).rgb+
           SAMPLE(source,uv+vec2(0,d.y)).rgb+SAMPLE(source,uv-vec2(0,d.y)).rgb);
    c+=SAMPLE(source,uv+d).rgb+SAMPLE(source,uv-d).rgb+
       SAMPLE(source,uv+vec2(d.x,-d.y)).rgb+SAMPLE(source,uv+vec2(-d.x,d.y)).rgb;
    return c/16.;
}

// tune: arena, strength of the shading, of the bloom and of the vignette.
vec3 finish(vec2 uv,vec4 step_,vec4 tune) {
    vec2 d=step_.xy, pixel=floor(uv*step_.zw);
    // A display larger than the scene tightens the bilinear footprint near
    // texel centers. The positive weights preserve thin lines.
    vec2 f=fract(uv/d-V2(.5));
    uv+=.65*d*f*(V2(1.)-f)*(2.*f-V2(1.));
    vec4 center=SAMPLE(source,uv);
    // Restore the edge contrast lost to the resolve.
    vec3 around=.25*(SAMPLE(source,uv+vec2(d.x,0)).rgb+SAMPLE(source,uv-vec2(d.x,0)).rgb+
                     SAMPLE(source,uv+vec2(0,d.y)).rgb+SAMPLE(source,uv-vec2(0,d.y)).rgb);
    vec3 detail=center.rgb-around;
    vec3 c=clamp(center.rgb+.55*detail/(1.+9.*abs(detail)),V3(0.),V3(.992));
    c=decodeRadiance(c);
    if(tune.y>0.) {
        vec2 size=floor(.5/d+V2(.51));
        vec2 grid=floor(uv*size-V2(1.5));
        float code=fract(center.a/64.), sum=0., weight=0.;
        LOOP for(int y=0;y<4;y++) LOOP for(int x=0;x<4;x++) {
            vec2 at=clamp(grid+vec2(float(x),float(y))+V2(.5),V2(.5),size-V2(.5));
            vec2 s=FETCH(shade,at/size).rg;
            float gap=abs(s.g-code);
            float w=1./(1.+900.*min(gap,1.-gap));
            sum+=w*s.r;
            weight+=w;
        }
        float ao=sum/max(.001,weight);
        // Direct sunlight fills a corner that has lost its view of the sky.
        float lit=smoothstep(.35,2.2,max(c.r,max(c.g,c.b)));
        c*=mix(1.,ao,tune.y*(1.-.55*lit));
    }
    c+=SAMPLE(glow,uv).rgb*tune.z;
    vec2 screen=uv-V2(.5);
    c*=1.-tune.w*dot(screen,screen);
    c=develop(c,int(tune.x+.5));
    // Triangular dither below one code value removes the banding of smooth
    // water and fog gradients.
    float a=fract(52.9829189*fract(dot(pixel,vec2(.06711056,.00583715))));
    float b=fract(52.9829189*fract(dot(pixel+V2(47.),vec2(.00583715,.06711056))));
    return c+V3((a+b-1.)*(1.4/255.));
}
