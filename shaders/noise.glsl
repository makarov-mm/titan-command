// Position of the shaded pixel, set once per invocation. Derivatives are
// taken before any branch and reused by the analytic height fields below.
GLOBAL vec3 spot, spotX, spotY;        // world space and its screen derivatives
GLOBAL vec3 local, localX, localY;     // the same in the space of the model part
GLOBAL vec3 facing;                    // absolute model-space normal
GLOBAL vec3 toEye;                     // unit vector to the viewer
GLOBAL float footing;                  // metres per pixel

CONST vec3 lumaWeights=vec3(.2126,.7152,.0722);
float luma(vec3 c) { return dot(c,lumaWeights); }

float hash(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.103,.0973));
    q+=V3(dot(q,q.yzx+V3(33.33)));
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p) {
    vec2 g=floor(p),f=fract(p);
    f=f*f*(V2(3.)-2.*f);
    return mix(mix(hash(g),hash(g+vec2(1,0)),f.x),mix(hash(g+vec2(0,1)),hash(g+vec2(1,1)),f.x),f.y);
}
// A noise sample carries both its value and analytic slope.
vec3 relief(vec2 p) {
    vec2 g=floor(p),f=fract(p);
    vec2 u=f*f*(V2(3.)-2.*f),du=6.*f*(V2(1.)-f);
    float a=hash(g),b=hash(g+vec2(1,0)),c=hash(g+vec2(0,1)),d=hash(g+vec2(1,1));
    float k=a-b-c+d;
    return vec3(a+(b-a)*u.x+(c-a)*u.y+k*u.x*u.y,
                du*(vec2(b-a,c-a)+k*u.yx));
}
// Antialiased line of the given half-width around r=0.
float band(float r,float width) {
    return 1.-smoothstep(width,width+footing,abs(r));
}
// Fade a detail whose wavelength approaches the size of a pixel.
float resolved(float metres) {
    return 1.-smoothstep(.22,.55,footing/metres);
}
// Fixed axis of the prevailing wind, 37 degrees off the map grid.
vec2 toWind(vec2 p) { return vec2(.8*p.x+.6*p.y,-.6*p.x+.8*p.y); }
vec2 fromWind(vec2 p) { return vec2(.8*p.x-.6*p.y,.6*p.x+.8*p.y); }

// Tilt a normal by the slope of a height field on the ground plane.
vec3 tilted(vec3 normal,vec2 slope) {
    return normalize(normal-vec3(slope.x,0.,slope.y));
}
// The same for a height field in model coordinates. The two derivative
// pairs follow rotating and scaled machinery without a tangent basis.
vec3 embossed(vec3 normal,vec3 gradient) {
    vec3 a=cross(spotY,normal),b=cross(normal,spotX);
    float det=dot(spotX,a);
    vec3 tilt=dot(gradient,localX)*a+dot(gradient,localY)*b;
    return normalize(normal-tilt*(sign(det)/max(abs(det),.00001)));
}
// Texture plane of the nearest face, and a slope on it back in 3D.
vec2 faceUV(vec3 p,vec3 face) {
    return face.y>.65?p.xz:face.z>face.x?p.xy:p.zy;
}
vec3 faceSlope(vec2 slope,vec3 face) {
    return face.y>.65?vec3(slope.x,0.,slope.y):face.z>face.x?vec3(slope.x,slope.y,0.):vec3(0.,slope.y,slope.x);
}
