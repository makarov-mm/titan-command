// Additional pixel shader bindings for Shader Model 6.5. Instance indices
// are transient. A material record follows the current TLAS order.
RaytracingAccelerationStructure casters : register(t4);
ByteAddressBuffer indexData : register(t5);
ByteAddressBuffer vertexData : register(t6);
StructuredBuffer<uint4> surfaces : register(t7);

bool dxrBlocked(float3 origin,float3 direction,float reach) {
    RayDesc ray={origin,.009,direction,reach};
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
    query.TraceRayInline(casters,RAY_FLAG_NONE,255,ray);
    // Geometry is opaque triangles only. No candidate processing needed.
    query.Proceed();
    return query.CommittedStatus()==COMMITTED_TRIANGLE_HIT;
}

float dxrSun(float3 p,float3 normal,float3 L,inout float ao) {
    float bias=clamp(.19*viewport.z,.018,.065);
    float3 start=p+normal*bias;
    float visibility=1.;
    if(dot(normal,L)>0.) {
        bool occluded=dxrBlocked(start,L,192.);
        visibility=occluded?0.:1.;
        // Average over the solar disc where the depth map detects an
        // edge. Exact silhouette and penumbra width follow the caster.
        float edgeTest=shadowAt(p,normal);
        if(abs(edgeTest-visibility)>.055) {
            float3 tangent=normalize(float3(L.z,0.,-L.x))*.006;
            float3 across=cross(L,tangent);
            visibility+=dxrBlocked(start,L+tangent,192.)?0.:1.;
            visibility+=dxrBlocked(start,L-.5*tangent+.866*across,192.)?0.:1.;
            visibility+=dxrBlocked(start,L-.5*tangent-.866*across,192.)?0.:1.;
            visibility*=.25;
        }
    }
    // A close secondary ray catches recesses under hulls, eaves, machinery
    // and roofs. Distance falloff keeps this separate from sun visibility.
    RayDesc probe={start,.01,normalize(normal+float3(-.14,.28,.19)),4.8};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> ambient;
    ambient.TraceRayInline(casters,RAY_FLAG_NONE,255,probe);
    ambient.Proceed();
    if(ambient.CommittedStatus()==COMMITTED_TRIANGLE_HIT)
        ao*=.65+.35*smoothstep(0.,probe.TMax,ambient.CommittedRayT());
    return visibility;
}

// A single specular bounce. Interpolate the actual indexed triangle and
// apply the same livery as the raster pass, including team lamps.
float3 dxrReflection(float3 start,float3 direction,float3 fallback) {
    RayDesc ray={start,.023,direction,115.};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> hit;
    hit.TraceRayInline(casters,RAY_FLAG_NONE,255,ray);
    hit.Proceed();
    if(hit.CommittedStatus()!=COMMITTED_TRIANGLE_HIT) return fallback;
    float t=hit.CommittedRayT();
    float3 hitPos=ray.Origin+direction*t;
    float fade=(1.-smoothstep(68.,115.,t))*(1.-smoothstep(.0,.62,fogAt(.5+hitPos.xz/(2.*grid.x))));
    if(fade<=.0) return fallback;
    uint4 meta=surfaces[hit.CommittedInstanceIndex()];
    uint3 idx=indexData.Load3(4*(meta.x+3*hit.CommittedPrimitiveIndex()));
    float2 uv=hit.CommittedTriangleBarycentrics();
    float3 weights=float3(1.-uv.x-uv.y,uv.x,uv.y);
    float3 localNormal=0.,albedo=0.;
    float lamps=0.;
    [unroll] for(int i=0;i<3;i++) {
        uint off=idx[i]*32;
        uint2 n=vertexData.Load2(off+12);
        localNormal+=float3(int3(int(n.x<<16),int(n.x),int(n.y<<16))>>16)*weights[i];
        uint rgba=vertexData.Load(off+28);
        float4 color=float4(rgba&255,(rgba>>8)&255,(rgba>>16)&255,rgba>>24)/255.;
        float4 tinted=livery(color,float4(asfloat(meta.y),0.,asfloat(meta.z),0.));
        albedo+=tinted.rgb*weights[i];
        if(tinted.a==17. || tinted.a==15. || tinted.a==21.) lamps+=weights[i];
    }
    if(asfloat(meta.y)==3. && asfloat(meta.w)<0.) lamps=0.;
    float3 face=mul(localNormal,(float3x3)hit.CommittedWorldToObject3x4());
    face*=rsqrt(max(dot(face,face),1.e-18));
    float diffuse=saturate(dot(face,sun.xyz));
    float3 reflected=albedo*(float3(.28,.34,.43)+1.7*lamps+diffuse*float3(1.16,.94,.75)*shadowAt(hitPos,face));
    return lerp(fallback,reflected,fade);
}

float3 dxrWater(float3 p,float3 N,float3 V,float3 base,float wet) {
    float3 direction=reflect(-V,N);
    if(direction.y<.03) return base;
    float3 reflected=dxrReflection(p+float3(0.,.04,0.),direction,base);
    float fresnel=pow(1.-saturate(dot(N,V)),3.);
    float amount=wet>.0?wet*(.21+.53*fresnel):.37+.39*fresnel;
    return lerp(base,reflected,amount);
}
