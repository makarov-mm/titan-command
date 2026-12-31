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
layout(location=1) out vec2 groundXZ;

void main() {
    vec4 pos=windPose(instanceModel*vec4(p,1.),normal.w);
    vec3 n=surfaceNormal(instanceModel[0].xyz,instanceModel[1].xyz,instanceModel[2].xyz,normal.xyz);
    vec4 material=livery(color,instanceParams);
    int m=int(material.a+.5);
    setDaylight(int(scene.sun.w+.5));
    vec4 reflected=reflectionMaterial(material,ambientWeight(normal.w),instanceParams);
    vec3 lit=distantLight(reflected,n,max(0.,dot(n,scene.sun.xyz)),instanceParams);
    // Keep reflected geometry above the simulated water line. The fragment
    // stage clips crossing faces so the submerged keel cannot occlude the bow.
    // Relief of the terrain mirrored below itself would show through every
    // puddle on a slope, so only objects on the ground are reflected.
    groundXZ=pos.xz;
    radiance=vec4(lit,m==16 && instanceParams.x!=1.?-1.:pos.y);
    gl_Position=scene.view*vec4(pos.x,.08-pos.y,pos.z,1.);
}
