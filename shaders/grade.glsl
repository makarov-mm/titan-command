// The last step from scene light to the display, shared by the finishing
// pass and the reduced pipeline that writes display colors directly.
vec3 filmic(vec3 x) {
    return clamp((x*(2.51*x+V3(.03)))/(x*(2.43*x+V3(.59))+V3(.14)),V3(0.),V3(1.));
}
vec3 develop(vec3 c,int arena) {
    // Exposure and split toning of each arena. Snow and sand would clip
    // at the settings that suit asphalt.
    float exposure=.40, saturation=1.02;
    vec3 cool=vec3(-.010,.004,.022), warm=vec3(.018,.007,-.016);
    if(arena==1) {exposure=.40; saturation=.98; cool=vec3(.002,-.002,.016); warm=vec3(.020,.004,-.020);}
    if(arena==2) {exposure=.30; saturation=.97; cool=vec3(-.012,.002,.030); warm=vec3(.012,.006,-.006);}
    if(arena==3) {exposure=.60; saturation=.96; cool=vec3(-.010,.008,.012); warm=vec3(.020,.011,-.022);}
    if(arena==4) {exposure=.46; saturation=.95;}
    if(arena==5) {exposure=.31; saturation=.96; cool=vec3(.004,-.001,.012); warm=vec3(.016,.006,-.018);}
    if(arena==6) {exposure=.48; saturation=.94; cool=vec3(-.007,.006,.014); warm=vec3(.029,.009,-.016);}
    if(arena==7) {exposure=.44; saturation=.97; cool=vec3(-.008,.001,.012); warm=vec3(.022,.007,-.018);}
    if(arena==8) {exposure=.50; saturation=.94; cool=vec3(-.016,.005,.012); warm=vec3(.011,.005,-.011);}
    if(arena==9) {exposure=.44; saturation=.93;}
    if(arena==10) {exposure=.39; saturation=.97;}
    if(arena==11) {exposure=.37; saturation=1.03;}
    if(arena==12) {exposure=.42; saturation=1.01;}
    if(arena==13) {exposure=.27; saturation=.94;}
    if(arena==14) {exposure=.52; saturation=.98;}
    if(arena==15) {exposure=.27; saturation=.95; cool=vec3(-.009,.013,.028);}
    if(arena==16) {exposure=.39; saturation=.86; cool=vec3(.005,.013,-.009);}
    // Roll the hottest channels towards neutral before the display curve.
    // Preserve the hue of team paint and keep detail in wet specular peaks.
    c*=exposure;
    float peak=max(c.r,max(c.g,c.b));
    c=mix(c,V3(dot(c,vec3(.2126,.7152,.0722))),.23*smoothstep(.72,3.8,peak));
    c=filmic(c);
    c=pow(c,V3(1./2.2));
    float l=dot(c,vec3(.2126,.7152,.0722));
    // Gentle print contrast with a lifted toe. Applied before the HUD.
    float printLuma=l+.072*(2.*l-1.)*l*(1.-l)+.009*(1.-l)*(1.-l);
    c=V3(printLuma)+(c-V3(l))*(saturation*.965);
    cool+=vec3(-.004,.003,.006);
    warm+=vec3(.009,.002,-.006);
    float dark=1.-l;
    return clamp(c+cool*(dark*dark*smoothstep(0.,.18,l)*2.)+warm*(l*l),V3(0.),V3(1.));
}
