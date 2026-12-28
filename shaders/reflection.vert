#version 450
#define OBJECT
#include "dialect.glsl"
#include "common.glsl"
#include "daylight.glsl"
layout(location=0) in vec3 p;
layout(location=1) in vec4 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 color;
layout(location=0) out vec4 radiance;

void main() {
    vec4 pos=obj.model*vec4(p,1.);
    vec3 n=surfaceNormal(obj.model[0].xyz,obj.model[1].xyz,obj.model[2].xyz,normal.xyz);
    vec4 material=livery(color,obj.params);
    int m=int(material.a+.5);
    bool mech=obj.params.x==1.;
    bool signal=mech?(m==13 || m==17 || m==21):((m>=5 && m<=9) || m==15);
    if(mech && (m==1 || m==2 || m==3 || m==16)) material.rgb=vec3(.034,.036,.040);
    if(m==40 || m==42) material.rgb*=.6;
    setDaylight(int(scene.sun.w+.5));
    vec3 lit=distantLight(material.rgb*normal.w,n,max(0.,dot(n,scene.sun.xyz)),signal?1.:0.);
    if(obj.params.x==3. && obj.params.w<0.) lit*=.34;
    // Keep reflected geometry above the simulated water line. The fragment
    // stage clips crossing faces so the submerged keel cannot occlude the bow.
    // Relief of the terrain mirrored below itself would show through every
    // puddle on a slope, so only objects on the ground are reflected.
    radiance=vec4(lit,m==16 && !mech?-1.:pos.y);
    gl_Position=scene.view*vec4(pos.x,.08-pos.y,pos.z,1.);
}
