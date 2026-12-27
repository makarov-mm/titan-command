// The variable-sized ground-mark buffer ends with packed sight cells.
// The same bilinear footprint softens cell boundaries on the map and terrain.
layout(set=0,binding=3,std430) readonly buffer GroundGrid { vec4 mark[]; };
float fogCell(ivec2 p,int n,int start) {
    p=clamp(p,ivec2(0),ivec2(n-1));
    int cell=p.y*n+p.x;
    return mark[start+(cell>>2)][cell&3];
}
float fogAt(vec2 uv) {
    int start=int(scene.reconnaissance.x),n=int(scene.reconnaissance.y);
    if(start<4096 || n<=0)return 0.;
    vec2 grid=clamp(uv,vec2(0),vec2(1))*n-.5;
    ivec2 p=ivec2(floor(grid));
    vec2 f=fract(grid);
    return mix(mix(fogCell(p,n,start),fogCell(p+ivec2(1,0),n,start),f.x),
               mix(fogCell(p+ivec2(0,1),n,start),fogCell(p+1,n,start),f.x),f.y);
}
