// Aliases that let Direct3D compile the GLSL library unchanged. The matching
// GLSL definitions, and the rules for shared code, are in dialect.glsl.
#define HLSL 1
#define vec2 float2
#define vec3 float3
#define vec4 float4
#define ivec2 int2
#define mat4 float4x4
#define mix lerp
#define fract frac
#define inversesqrt rsqrt
#define dFdx ddx
#define dFdy ddy
#define V2(x) ((float2)(x))
#define V3(x) ((float3)(x))
#define V4(x) ((float4)(x))
#define XFORM(m,v) mul(m,v)
#define ATAN2(y,x) atan2(y,x)
#define GLOBAL static
#define CONST static const
#define LOOP [loop]
#define BRANCH [branch]
