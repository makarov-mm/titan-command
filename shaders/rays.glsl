// Ray-query variant only. Physical storage pointers address the same
// 32-byte vertices and uint32 indices used by indexed raster draws.
layout(set=0,binding=5) uniform accelerationStructureEXT geometry;
#ifdef TC_METAL
// Bind the same packed mesh buffers directly. The user instance ID is
// the first triangle, while the instance index selects a paint record.
layout(set=0,binding=6,std430) readonly buffer MaterialMap { vec4 instances[]; } hitTable;
layout(set=0,binding=7,std430) readonly buffer VertexWords { uint data[]; } metalVertices;
layout(set=0,binding=8,std430) readonly buffer IndexWords { uint data[]; } metalIndices;
#define vertexWords metalVertices.data
#define indexWords metalIndices.data
#else
layout(buffer_reference,std430,buffer_reference_align=4) readonly buffer Words { uint data[]; };
layout(set=0,binding=6,std430) readonly buffer MaterialMap {
    Words vertices;
    Words indices;
    vec4 instances[];
} hitTable;
#define vertexWords hitTable.vertices.data
#define indexWords hitTable.indices.data
#endif

float visibilityRay(vec3 p,vec3 direction,float reach) {
    rayQueryEXT q;
    rayQueryInitializeEXT(q,geometry,gl_RayFlagsOpaqueEXT|gl_RayFlagsTerminateOnFirstHitEXT,
                          255,p,.015,direction,reach);
    while(rayQueryProceedEXT(q)) {}
    return rayQueryGetIntersectionTypeEXT(q,true)==gl_RayQueryCommittedIntersectionNoneEXT?1.:0.;
}

// Sample several stable, short directions. Nearby silhouettes darken the
// indirect sky term under overhangs and around feet without temporal noise.
float skyAccess(vec3 p,vec3 normal,float reach) {
    vec3 T=normalize(cross(normal,abs(normal.y)<.8?vec3(0,1,0):vec3(1,0,0)));
    vec3 B=cross(normal,T);
    float loss=0.;
    const vec2 dirs[4]=vec2[](vec2(.798,.06),vec2(-.06,.798),vec2(-.798,-.06),vec2(.06,-.798));
    for(int i=0;i<4;i++) {
        vec3 direction=.6*normal+dirs[i].x*T+dirs[i].y*B;
        rayQueryEXT q;
        rayQueryInitializeEXT(q,geometry,gl_RayFlagsOpaqueEXT,255,p,.015,direction,reach);
        while(rayQueryProceedEXT(q)) {}
        if(rayQueryGetIntersectionTypeEXT(q,true)!=gl_RayQueryCommittedIntersectionNoneEXT)
            loss+=1.-smoothstep(.0,reach,rayQueryGetIntersectionTEXT(q,true));
    }
    return 1.-.145*loss;
}

#ifdef TC_METAL
layout(set=0,binding=4) uniform sampler2DShadow reflectedShadow;
vec4 reflectionHit(vec3 origin,vec3 direction) {
#else
vec3 tracedReflection(vec3 origin,vec3 direction,vec3 environment) {
#endif
    rayQueryEXT q;
    rayQueryInitializeEXT(q,geometry,gl_RayFlagsOpaqueEXT,255,origin,.018,direction,112.);
    while(rayQueryProceedEXT(q)) {}
    if(rayQueryGetIntersectionTypeEXT(q,true)==gl_RayQueryCommittedIntersectionNoneEXT)
#ifdef TC_METAL
        return vec4(0.);
#else
        return environment;
#endif
    float distance=rayQueryGetIntersectionTEXT(q,true);
    vec3 hitPos=origin+direction*distance;
    // A visible reflector must not reveal geometry outside the sight mask.
    float fade=(1.-smoothstep(42.,112.,distance))*
               (1.-smoothstep(0.,.62,fogAt(.5+hitPos.xz/(2.*scene.grid.x))));
    if(fade<=0.)
#ifdef TC_METAL
        return vec4(0.);
#else
        return environment;
#endif
    uint triangle=rayQueryGetIntersectionInstanceCustomIndexEXT(q,true)+rayQueryGetIntersectionPrimitiveIndexEXT(q,true);
    int id=rayQueryGetIntersectionInstanceIdEXT(q,true);
    vec2 uv=rayQueryGetIntersectionBarycentricsEXT(q,true);
    vec3 weights=vec3(1.-uv.x-uv.y,uv.x,uv.y);
    vec3 normal=vec3(0);
    vec4 look=hitTable.instances[id];
    vec4 reflected=vec4(0);
    for(uint i=0;i<3;i++) {
        uint off=indexWords[3u*triangle+i]*8u;
        vec2 zAO=unpackSnorm2x16(vertexWords[off+4]);
        normal+=weights[i]*vec3(unpackSnorm2x16(vertexWords[off+3]),zAO.x);
        vec4 c=livery(unpackUnorm4x8(vertexWords[off+7]),look);
        reflected+=weights[i]*reflectionMaterial(c,zAO.y,look);
    }
    mat4x3 basis=rayQueryGetIntersectionObjectToWorldEXT(q,true);
    normal=surfaceNormal(basis[0],basis[1],basis[2],normal);
    float sun=max(0.,dot(normal,scene.sun.xyz));
    vec3 shadowUV=reflectionShadowUV(hitPos,normal);
    if(scene.limits.z<.5 && shadowUV.z>0. && sun>0.) {
#ifdef TC_METAL
        sun*=textureLod(reflectedShadow,shadowUV,0.);
#else
        sun*=step(textureLod(shadow,shadowUV.xy,0.).r,shadowUV.z);
#endif
    }
    vec3 radiance=distantLight(reflected,normal,sun,look);
#ifdef TC_METAL
    // Shade the reflected surface at the hit, not the water underneath
    // the camera. Use the same visibility-filtered lights as the main pass.
    if(scene.weather.y<0.) for(int i=0;i<int(scene.limits.x);++i) {
        vec4 lamp=scene.lamps[i].place;
        vec3 delta=lamp.xyz-hitPos;
        float r2=max(.25,dot(delta,delta));
        float fall=1.-r2/(lamp.w*lamp.w);
        if(fall<=0.) continue;
        vec4 hue=scene.lamps[i].color;
        vec3 L=delta*inversesqrt(r2);
        float wrap=clamp((dot(normal,L)+.3)/1.3,0.,1.);
        float glint=pow(max(0.,dot(reflect(-L,normal),-direction)),24.);
        radiance+=hue.rgb*(fall*fall/(1.+r2*hue.w))*(reflected.rgb*wrap+.12*glint);
    }
    return vec4(radiance,fade);
#else
    return mix(environment,radiance,fade);
#endif
}
