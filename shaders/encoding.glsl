// Scene colors are linear and unbounded. A sunlit white wall is close to 3.
// The render target stores c/(1+max(c)), so resolving four samples keeps
// the edges of bright objects clean. The finishing pass inverts the curve.
vec3 encodeRadiance(vec3 c) {
    c=max(c,V3(0.));
    return c/(1.+max(c.r,max(c.g,c.b)));
}
vec3 decodeRadiance(vec3 c) {
    return c/max(.004,1.-max(c.r,max(c.g,c.b)));
}
