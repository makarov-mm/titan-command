// Inline ray queries of Shader Model 6.5, the counterpart of rays.glsl.
// Instance indices are transient. A material record follows the TLAS order.
RaytracingAccelerationStructure casters : register(t4);
ByteAddressBuffer indexData : register(t5);
ByteAddressBuffer vertexData : register(t6);
StructuredBuffer<uint4> surfaces : register(t7);

float raySun(float3 p,float3 N,float visible) {
    RayDesc ray={p+.036*N+.019*scene.sun.xyz,.015,scene.sun.xyz,156.};
    // Geometry is opaque triangles only. No candidate processing needed.
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
    query.TraceRayInline(casters,RAY_FLAG_NONE,255,ray);
    query.Proceed();
    return lerp(visible,query.CommittedStatus()==COMMITTED_NOTHING?1.0f:0.0f,.70);
}

// Sample several stable, short directions. Nearby silhouettes darken the
// indirect sky term under overhangs and around feet without temporal noise.
float raySky(float3 p,float3 N,float reach) {
    static const float2 dirs[4]={float2(.798,.06),float2(-.06,.798),float2(-.798,-.06),float2(.06,-.798)};
    float3 T=normalize(cross(N,abs(N.y)<.8?float3(0,1,0):float3(1,0,0)));
    float3 B=cross(N,T);
    float loss=0.;
    for(int i=0;i<4;i++) {
        RayDesc ray={p+.047*N,.015,.6*N+dirs[i].x*T+dirs[i].y*B,reach};
        RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
        query.TraceRayInline(casters,RAY_FLAG_NONE,255,ray);
        query.Proceed();
        if(query.CommittedStatus()==COMMITTED_TRIANGLE_HIT) loss+=1.-smoothstep(0.,reach,query.CommittedRayT());
    }
    return 1.-.145*loss;
}

// A single specular bounce. Interpolate the actual indexed triangle and
// apply the same livery as the raster pass, including team lamps.
float3 rayMirror(float3 origin,float3 direction,float3 environment,int material,float3 N) {
    RayDesc ray={origin,.018,direction,112.};
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> hit;
    hit.TraceRayInline(casters,RAY_FLAG_NONE,255,ray);
    hit.Proceed();
    if(hit.CommittedStatus()!=COMMITTED_TRIANGLE_HIT) return environment;
    float t=hit.CommittedRayT();
    float3 at=origin+direction*t;
    // A visible reflector must not reveal geometry outside the sight mask.
    float fade=(1.-smoothstep(42.,112.,t))*(1.-smoothstep(0.,.62,fogAt(.5+at.xz/(2.*scene.grid.x))));
    if(fade<=0.) return environment;
    uint4 meta=surfaces[hit.CommittedInstanceIndex()];
    uint3 idx=indexData.Load3(4*(meta.x+3*hit.CommittedPrimitiveIndex()));
    float2 uv=hit.CommittedTriangleBarycentrics();
    float3 weights=float3(1.-uv.x-uv.y,uv.x,uv.y);
    float4 look=float4(asfloat(meta.y),0.,asfloat(meta.z),asfloat(meta.w));
    float3 normal=0.;
    float4 reflected=0.;
    [unroll] for(int i=0;i<3;i++) {
        uint off=idx[i]*32;
        uint2 n=vertexData.Load2(off+12);
        float4 normalAO=float4(int4(int(n.x<<16),int(n.x),int(n.y<<16),int(n.y))>>16)/32767.;
        normal+=normalAO.xyz*weights[i];
        uint rgba=vertexData.Load(off+28);
        float4 c=livery(float4(rgba&255,(rgba>>8)&255,(rgba>>16)&255,rgba>>24)/255.,look);
        reflected+=weights[i]*reflectionMaterial(c,normalAO.w,look);
    }
    float3x3 columns=transpose((float3x3)hit.CommittedObjectToWorld3x4());
    normal=surfaceNormal(columns[0],columns[1],columns[2],normal);
    float sun=max(0.,dot(normal,scene.sun.xyz));
    float3 shadowUV=reflectionShadowUV(at,normal);
    if(scene.limits.z<.5 && !SHADOW_NONE && shadowUV.z>0. && sun>0.) sun*=SHADOW_TEST(shadowUV.xy,shadowUV.z);
    return lerp(environment,distantLight(reflected,normal,sun,look),fade);
}
