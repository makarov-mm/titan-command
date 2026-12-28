// Surface, lighting and finishing code is shared with the Direct3D shaders
// in command.hlsl. It avoids constructs that differ between the languages:
// single-argument vector constructors, matrix operators, array literals and
// implicit derivatives inside branches.
#define V2(x) vec2(x)
#define V3(x) vec3(x)
#define V4(x) vec4(x)
#define XFORM(m,v) ((m)*(v))
#define ATAN2(y,x) atan(y,x)
#define GLOBAL
#define CONST const
#define LOOP
#define BRANCH
