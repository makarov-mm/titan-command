// The variable-sized ground-mark buffer ends with packed sight cells.
// The same bilinear footprint softens cell boundaries on the map and terrain.
#ifdef HLSL
Buffer<vec4> mark : register(t2);
#else
layout(set=0,binding=3,std430) readonly buffer GroundGrid { vec4 mark[]; };
#endif
float fogCell(ivec2 p,int n,int start) {
    int cell=min(max(p.y,0),n-1)*n+min(max(p.x,0),n-1);
    return mark[start+(cell>>2)][cell&3];
}
float fogAt(vec2 uv) {
    int start=int(scene.reconnaissance.x),n=int(scene.reconnaissance.y);
    if(start<4096 || n<=0)return 0.;
    vec2 grid=clamp(uv,V2(0.),V2(1.))*float(n)-V2(.5);
    ivec2 p=ivec2(floor(grid));
    vec2 f=fract(grid);
    return mix(mix(fogCell(p,n,start),fogCell(p+ivec2(1,0),n,start),f.x),
               mix(fogCell(p+ivec2(0,1),n,start),fogCell(p+ivec2(1,1),n,start),f.x),f.y);
}
