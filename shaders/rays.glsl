// Ray-query variant only. Physical storage pointers address the same
// 32-byte vertices and uint32 indices used by indexed raster draws.
layout(set=0,binding=5) uniform accelerationStructureEXT geometry;
layout(buffer_reference,std430,buffer_reference_align=4) readonly buffer Words { uint data[]; };
layout(set=0,binding=6,std430) readonly buffer MaterialMap {
    Words vertices;
    Words indices;
    vec4 instances[];
} hitTable;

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

vec3 tracedReflection(vec3 origin,vec3 direction,vec3 environment) {
    rayQueryEXT q;
    rayQueryInitializeEXT(q,geometry,gl_RayFlagsOpaqueEXT,255,origin,.018,direction,112.);
    while(rayQueryProceedEXT(q)) {}
    if(rayQueryGetIntersectionTypeEXT(q,true)==gl_RayQueryCommittedIntersectionNoneEXT)
        return environment;
    uint triangle=rayQueryGetIntersectionInstanceCustomIndexEXT(q,true)+rayQueryGetIntersectionPrimitiveIndexEXT(q,true);
    int id=rayQueryGetIntersectionInstanceIdEXT(q,true);
    vec2 uv=rayQueryGetIntersectionBarycentricsEXT(q,true);
    vec3 weights=vec3(1.-uv.x-uv.y,uv.x,uv.y);
    vec3 normal=vec3(0);
    vec3 albedo=vec3(0);
    float lamp=0.;
    for(uint i=0;i<3;i++) {
        uint off=hitTable.indices.data[3u*triangle+i]*8u;
        normal+=weights[i]*vec3(unpackSnorm2x16(hitTable.vertices.data[off+3]),
                                unpackSnorm2x16(hitTable.vertices.data[off+4]).x);
        vec4 c=livery(unpackUnorm4x8(hitTable.vertices.data[off+7]),hitTable.instances[id]);
        albedo+=c.rgb*weights[i];
        if(c.a==15. || c.a==17. || c.a==21.) lamp+=weights[i];
    }
    mat4x3 basis=rayQueryGetIntersectionObjectToWorldEXT(q,true);
    normal=surfaceNormal(mat3(basis),normal);
    float distance=rayQueryGetIntersectionTEXT(q,true);
    float sun=max(0.,dot(normal,scene.sun.xyz));
    vec3 radiance=albedo*(vec3(.29,.38,.5)*(.82+.26*normal.y)+vec3(1.19,1.08,.86)*sun+1.5*lamp);
    return mix(radiance,environment,smoothstep(42.,112.,distance));
}
