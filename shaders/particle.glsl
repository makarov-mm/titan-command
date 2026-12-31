vec3 projectPoint(vec3 position) {
    vec4 p=XFORM(scene.view,vec4(position,1.));
    return p.xyz/max(p.w,.25);
}
vec3 arc(vec3 velocity,float t) {
    return velocity*t-vec3(0.,1.02*t*t,0.);
}
// One four-vertex triangle strip per particle. Match ParticleShape in renderer.hpp.
// Project here, then let each API use its own clip-space convention.
void particleVertex(int vertex,vec4 origin,vec4 tip,vec4 extra,vec4 ink,vec2 info,uint shape,
                    out vec4 projected,out vec2 uv,out vec4 tintOut,out vec2 look) {
    vec3 eye=scene.eye.xyz;
    vec3 right=normalize(cross(vec3(0.,1.,0.),eye));
    vec3 down=-cross(eye,right);
    // Strip order 1,2,0,3 keeps the CPU path's 0-2 diagonal.
    vec2 corner=vec2(vertex<2?1.:-1.,(vertex&1)==0?-1.:1.);
    vec3 p=origin.xyz;
    float radius=origin.w;
    vec3 pos,depthPoint;
    uv=corner;
    if(shape==1u || shape==3u) {
        vec3 head=tip.xyz;
        float taper=tip.w;
        vec4 coords=extra;
        if(shape==3u) {
            head=p+radius*arc(tip.xyz,tip.w);
            p+=radius*arc(tip.xyz,max(0.,tip.w-.13));
            radius=.15;
            taper=.15;
            coords=vec4(0.,1.,1.,1.);
        }
        bool tail=corner.x<0.;
        vec3 axis=cross(head-p,eye);
        vec3 side=dot(axis,axis)>1.e-12?normalize(axis):right;
        float width=.5*max(radius,1.3*scene.viewport.z);
        pos=(tail?p:head)+side*(corner.y*width*(tail?taper:1.));
        depthPoint=pos+eye*(.3+width);
        uv=vec2(tail?coords.x:coords.z,corner.y*(tail?coords.y:coords.w));
    } else if(shape==2u) {
        pos=p+radius*vec3(corner.x,0.,corner.y);
        depthPoint=pos+eye*1.2;
    } else {
        float spin=tip.x;
        if(shape==4u) {
            float u=extra.y,wave=extra.z;
            p+=extra.x*(vec3(0.,u*tip.w*(1.-.25*u),0.)+tip.xyz*(5.6*u*u)
                          +vec3(cos(wave),0.,sin(wave))*(.10+u*1.05));
            spin=0.;
        }
        vec2 q=corner*cos(spin)+vec2(-corner.y,corner.x)*sin(spin);
        pos=p+radius*(q.x*right+q.y*down);
        depthPoint=p+eye*(info.y>=5.?0.0f:radius*.8);
    }
    projected=vec4(projectPoint(pos).xy,projectPoint(depthPoint).z,1.);
    tintOut=ink;
    look=info;
}
