// HUD pixels. Text and icons share an atlas without mip levels. An icon
// drawn below its native size averages its footprint, so thin outlines
// neither break up nor shimmer. ICON(uv) samples the atlas.
vec4 overlay(vec2 uv,vec4 tint,vec2 dx,vec2 dy) {
    vec4 c=V4(0.);
    if(uv.x< -16.) {
        // Fog of war over the radar map.
        c=vec4(.012,.017,.022,fogAt(vec2(uv.x+20.,uv.y)));
    } else {
        bool locked=uv.x>1.;
        if(locked) uv.x-=2.;
        // Match Atlas::width and Atlas::height for both filtering axes.
        vec2 span=(abs(dx)+abs(dy))*vec2(4096.,2560.);
        int taps=int(clamp(ceil(max(span.x,span.y)*.5-.15),1.,4.));
        LOOP for(int y=0;y<taps;y++) LOOP for(int x=0;x<taps;x++) {
            vec2 at=(vec2(float(x),float(y))+V2(.5))/float(taps)-V2(.5);
            vec4 t=ICON(uv+at.x*dx+at.y*dy);
            c+=vec4(t.rgb*t.a,t.a);
        }
        c=vec4(c.rgb/max(c.a,.001),c.a/float(taps*taps))*tint;
        if(locked) c.rgb=vec3(.98,1.,.93)*dot(c.rgb,vec3(.16,.42,.07));
    }
    return c;
}
