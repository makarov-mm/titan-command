// Direct sunlight, the two ends of the sky gradient and the light returned
// by the open ground of each arena.
GLOBAL vec3 sunBeam, skyZenith, skyHorizon, skyBounce;
void setDaylight(int arena) {
    if(scene.weather.y<0.) {
        sunBeam=vec3(.32,.54,1.02);
        skyZenith=vec3(.055,.105,.24);
        skyHorizon=vec3(.17,.24,.35);
        skyBounce=vec3(.065,.083,.118);
        return;
    }
    sunBeam=vec3(3.42,2.86,2.18);
    skyZenith=vec3(.30,.47,.78);
    skyHorizon=vec3(.60,.70,.80);
    skyBounce=vec3(.25,.235,.215);
    if(arena==1) {
        sunBeam=vec3(3.62,2.90,2.05);
        skyZenith=vec3(.31,.45,.72);
        skyHorizon=vec3(.74,.66,.58);
        skyBounce=vec3(.45,.25,.14);
    }
    if(arena==2) {
        sunBeam=vec3(2.72,2.40,2.02);
        skyZenith=vec3(.27,.45,.80);
        skyHorizon=vec3(.58,.71,.90);
        skyBounce=vec3(.38,.47,.60);
    }
    if(arena==3) {
        sunBeam=vec3(3.30,2.88,2.02);
        skyZenith=vec3(.25,.42,.56);
        skyHorizon=vec3(.50,.62,.62);
        skyBounce=vec3(.13,.17,.075);
    }
    if(arena==4) {
        sunBeam=vec3(2.98,2.62,2.14);
        skyZenith=vec3(.31,.46,.70);
        skyHorizon=vec3(.58,.68,.77);
        skyBounce=vec3(.19,.20,.17);
    }
    if(arena==5) {
        sunBeam=vec3(3.70,2.98,2.06);
        skyZenith=vec3(.33,.46,.72);
        skyHorizon=vec3(.80,.70,.56);
        skyBounce=vec3(.50,.35,.19);
    }
    if(arena==6) {
        sunBeam=vec3(3.28,2.50,1.86);
        skyZenith=vec3(.31,.43,.57);
        skyHorizon=vec3(.72,.65,.56);
        skyBounce=vec3(.22,.192,.161);
    }
    if(arena==7) {
        sunBeam=vec3(3.70,2.71,1.76);
        skyZenith=vec3(.28,.44,.69);
        skyHorizon=vec3(.76,.71,.61);
        skyBounce=vec3(.26,.17,.085);
    }
    if(arena==8) {
        sunBeam=vec3(2.81,2.64,2.25);
        skyZenith=vec3(.30,.43,.54);
        skyHorizon=vec3(.59,.71,.73);
        skyBounce=vec3(.13,.185,.16);
    }
    if(arena==9) {
        sunBeam=vec3(3.21,2.80,2.36);
        skyZenith=vec3(.31,.49,.79);
        skyBounce=vec3(.24,.25,.27);
    }
    if(arena==10) {
        sunBeam=vec3(3.48,2.85,2.02);
        skyZenith=vec3(.28,.47,.77);
        skyHorizon=vec3(.76,.74,.66);
        skyBounce=vec3(.36,.27,.12);
    }
    if(arena==11) {
        sunBeam=vec3(3.64,3.21,2.58);
        skyZenith=vec3(.21,.46,.78);
        skyHorizon=vec3(.54,.77,.84);
        skyBounce=vec3(.25,.33,.31);
    }
    if(arena==12) {
        sunBeam=vec3(3.43,2.95,2.62);
        skyZenith=vec3(.36,.52,.78);
        skyHorizon=vec3(.85,.76,.73);
        skyBounce=vec3(.23,.248,.17);
    }
    if(arena==13) {
        sunBeam=vec3(3.87,3.21,2.24);
        skyZenith=vec3(.27,.44,.69);
        skyHorizon=vec3(.89,.76,.53);
        skyBounce=vec3(.55,.40,.239);
    }
    if(arena==14) {
        sunBeam=vec3(3.39,2.79,1.98);
        skyZenith=vec3(.23,.42,.67);
        skyHorizon=vec3(.58,.68,.72);
        skyBounce=vec3(.13,.185,.092);
    }
    if(arena==15) {
        sunBeam=vec3(2.94,3.06,3.19);
        skyZenith=vec3(.21,.39,.66);
        skyHorizon=vec3(.65,.78,.85);
        skyBounce=vec3(.35,.52,.65);
    }
    if(arena==16) {
        sunBeam=vec3(2.65,2.47,2.07);
        skyZenith=vec3(.34,.42,.49);
        skyHorizon=vec3(.69,.72,.68);
        skyBounce=vec3(.21,.218,.14);
    }
}
vec3 skyRadiance(vec3 direction,float rough) {
    vec3 above=mix(skyHorizon,skyZenith,smoothstep(.02,.70,direction.y));
    return mix(skyBounce*.75,above,smoothstep(-.10-.45*rough,.14+.40*rough,direction.y));
}
// Resolve material IDs per vertex, before interpolating the RGB and lamp mask.
// The planar and traced passes use the same object-specific material tables.
vec4 reflectionMaterial(vec4 tint,float ao,vec4 params) {
    int m=int(tint.a+.5);
    bool mech=params.x==1.;
    bool signal=mech?(m==13 || m==17 || m==21):((m>=5 && m<=9) || m==15);
    if(mech && (m==1 || m==2 || m==3 || m==16)) tint.rgb=vec3(.034,.036,.040);
    if(m==40 || m==42) tint.rgb*=.6;
    // Rays can also hit the terrain excluded by the planar pass.
    if(m==16 && params.x==0.) tint.rgb=skyBounce*.65;
    // Ray hits sample packed mesh attributes before the vertex shader.
    return vec4(tint.rgb*ambientWeight(ao),signal?1.0f:0.0f);
}
// One reversed-depth comparison at the ray hit with the main pass's bias.
vec3 reflectionShadowUV(vec3 p,vec3 normal) {
    vec3 coord=XFORM(scene.light,vec4(p+normal*(.052*scene.grid.w),1.)).xyz;
    if(max(abs(coord.x),abs(coord.y))>.998 || coord.z<=0. || coord.z>=1.) return V3(-1.);
    return vec3(coord.xy*.5+V2(.5),coord.z+.000075*scene.grid.w);
}
// Diffuse shading for geometry that is only seen in a reflection.
vec3 distantLight(vec4 surface,vec3 normal,float sun,vec4 params) {
    vec3 sky=mix(skyBounce,mix(skyHorizon,skyZenith,.5+.5*normal.y),smoothstep(-.7,.7,normal.y));
    vec3 lit=surface.rgb*(sky+sunBeam*sun+V3(3.7*surface.a));
    if(params.x==3. && params.w<0.) lit*=.34;
    return lit;
}
