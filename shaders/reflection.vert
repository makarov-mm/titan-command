#version 450
#define OBJECT
#include "common.glsl"
layout(location=0) in vec3 p;
layout(location=1) in vec4 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 color;
layout(location=0) out vec4 radiance;

void main() {
    vec4 pos=obj.model*vec4(p,1.);
    vec3 n=surfaceNormal(mat3(obj.model),normal.xyz);
    vec4 material=livery(color,obj.params);
    int m=int(material.a+.5);
    bool mech=obj.params.x==1.;
    bool signal=mech?(m==13 || m==17 || m==21):((m>=5 && m<=9) || m==15);
    float diffuse=.28+.64*max(0.,dot(n,scene.sun.xyz));
    vec3 lit=material.rgb*diffuse*normal.w;
    if(mech && (m==1 || m==2 || m==3 || m==16)) lit=vec3(.014,.019,.023);
    if(signal) lit=material.rgb*1.6;
    if(obj.params.x==3. && obj.params.w<0.) lit*=.34;
    // Keep reflected geometry above the simulated water line. The fragment
    // stage clips crossing faces so the submerged keel cannot occlude the bow.
    radiance=vec4(lit,pos.y);
    gl_Position=scene.view*vec4(pos.x,.08-pos.y,pos.z,1.);
}
