// Look up the compute result at the visible surface. Reject a different
// depth at silhouette edges so thin parts keep the raster shadow term.
layout(set=0,binding=5) uniform sampler2D raySurface;
layout(set=0,binding=6) uniform sampler2D rayLight;
layout(set=0,binding=7) uniform sampler2D rayColor;
vec2 lightUV() {return gl_FragCoord.xy/scene.viewport.xy;}
float coverage() {
    vec4 point=textureLod(raySurface,lightUV(),0.);
    float pixel=scene.viewport.z/gl_FragCoord.w*scene.viewport.x/float(textureSize(raySurface,0).x);
    return point.w==0.?0.:1.-smoothstep(.65*pixel,2.4*pixel,length(point.xyz-world));
}
float skyAccess(vec3 p,vec3 normal,float reach) {
    return mix(1.,textureLod(rayLight,lightUV(),0.).g,coverage());
}
// Reconstruct from the four closest samples on this surface. A ray miss
// still contributes sky, but a foreground silhouette must not leak into
// water or a puddle behind it. The mask distinguishes all three materials.
const int reflectionMask=8|16|32;
vec3 filteredReflection(vec3 environment,int material,vec3 normal) {
    ivec2 size=textureSize(raySurface,0);
    // At native resolution there is exactly one ray per pixel. Keep the
    // material check at MSAA silhouettes where the center can miss a part.
    if(all(equal(size,ivec2(scene.viewport.xy)))) {
        ivec2 cell=ivec2(gl_FragCoord.xy);
        vec4 point=texelFetch(raySurface,cell,0);
        float pixel=scene.viewport.z/gl_FragCoord.w;
        if((int(point.w)&reflectionMask)!=material || length(point.xyz-world)>pixel)
            return environment;
        vec4 hit=texelFetch(rayColor,cell,0);
        return hit.rgb+environment*(1.-hit.a);
    }
    vec2 pos=lightUV()*vec2(size)-.5;
    ivec2 base=ivec2(floor(pos));
    vec2 f=fract(pos);
    float pixel=scene.viewport.z/gl_FragCoord.w*scene.viewport.x/float(size.x);
    vec4 hit=vec4(0.);
    float sum=0.;
    for(int y=0;y<2;++y) for(int x=0;x<2;++x) {
        ivec2 cell=clamp(base+ivec2(x,y),ivec2(0),size-1);
        vec4 point=texelFetch(raySurface,cell,0);
        vec3 delta=(point.xyz-world)/pixel;
        vec2 w=1.-abs(f-vec2(x,y));
        float a=w.x*w.y;
        if((int(point.w)&reflectionMask)!=material) continue;
        // Keep small, steep metal facets distinct from adjacent panels.
        // Water is a continuous receiver even when its wave normal changes.
        float offset=abs(dot(delta,normal));
        a*=1.-smoothstep(.12,material==8?.52:.85,offset);
        a*=1.-smoothstep(3.,9.,dot(delta,delta));
        hit+=texelFetch(rayColor,cell,0)*a;
        sum+=a;
    }
    // Normalize partial footprints near the shore. Fade only the last
    // subpixel of support instead of leaving a sky fringe around objects.
    return environment+(hit.rgb-environment*hit.a)*(smoothstep(0.,.12,sum)/max(.001,sum));
}
